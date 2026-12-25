#include "world.h"

World::World(const glm::ivec3& worldCenter) {
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);

    // Update world base
    baseChunkCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    baseBrickCoord = baseChunkCoord * BRICK2CHUNK;
    baseVoxelCoord = baseBrickCoord * VOXEL2BRICK;

    // Upload brickgrid to GPU (default is unloaded)
    gpuStream.upload_brickgrid(brickGrid);
}

glm::ivec3 World::base_coord() const {
    return baseVoxelCoord;
}

Voxel World::get(const glm::ivec3& worldCoord) {
    auto brickCoord = Brickmap::VoxelGrid::upper(worldCoord);
    auto chunk = chunks.get(Chunk::BrickGrid::upper(brickCoord)).get();
    auto& brickmap = chunk->brickGrid[Chunk::BrickGrid::inner(brickCoord)];
    return brickmap.get(Brickmap::VoxelGrid::inner(worldCoord));
}

void World::set(const glm::ivec3& worldCoord, Voxel voxel) {
    auto brickCoord = Brickmap::VoxelGrid::upper(worldCoord);
    auto chunk = chunks.get(Chunk::BrickGrid::upper(brickCoord)).get();
    auto& brickmap = chunk->brickGrid[Chunk::BrickGrid::inner(brickCoord)];
    return brickmap.set(Brickmap::VoxelGrid::inner(worldCoord), voxel);
}

Voxel World::remove(const glm::ivec3& worldCoord) {
    auto brickCoord = Brickmap::VoxelGrid::upper(worldCoord);
    auto chunk = chunks.get(Chunk::BrickGrid::upper(brickCoord)).get();
    auto& brickmap = chunk->brickGrid[Chunk::BrickGrid::inner(brickCoord)];
    return brickmap.remove(Brickmap::VoxelGrid::inner(worldCoord));
}

void World::update(const glm::ivec3& worldCenter) {
    // Pointers to brickmaps to delete after brickgrid update
    std::vector<uint32_t> brickmapsToDelete;
    std::vector<glm::ivec3> dirtyGridCoords;

    // 1. Check all ready futures, and upload brickmaps
    size_t processed = 0;
    for (auto it = brickmapRequests.begin(); it != brickmapRequests.end() && processed < MAX_FEEDBACK * 8;) {
        auto& entry = *it;

        // Compute new local from world brick coord
        auto newLocal = entry.brickCoord - baseBrickCoord;

        // Test if entry is still valid
        bool valid = in_bounds(newLocal, glm::ivec3{ 0 }, glm::ivec3{ BRICK2WORLD - 1 });

        if (entry.future.wait_for(std::chrono::seconds(0))
                != std::future_status::ready) {
            // If this entry has been loaded with a generated LOD color, set it in the brickgrid
            uint32_t c = entry.lodColor.load(std::memory_order_acquire);
            if (c != 0 && valid) {
                brickGrid[newLocal] = BrickPointer::unloaded(c);
                entry.lodColor.store(0, std::memory_order_relaxed); // Avoid repeating work
                dirtyGridCoords.push_back(newLocal);
            }
            ++it;
            continue;
        }

        // Fetch the ready brickmap
        Brickmap brickmap = entry.future.get();

        // If entry is still valid, upload the brickmap
        if (valid) {
            // Safety check if pointer is already loaded, and add to deletion
            auto oldPointer = brickGrid[newLocal];
            if (oldPointer.is_loaded())
                brickmapsToDelete.push_back(oldPointer.pointer());

            if (brickmap.has_geometry()) {
                brickGrid[newLocal] =
                    BrickPointer::loaded(gpuStream.upload_brickmap(brickmap));
            } else {
                brickGrid[newLocal] = BrickPointer::empty();
            }
            dirtyGridCoords.push_back(newLocal);
        }

        // Future is done, and can be deleted from request buffer
        it = brickmapRequests.erase(it);

        ++processed;
    }

    // 2. Process feedback and enqueue brickmap generation tasks
    auto gpuRequests = gpuStream.fetch_feedback();
    for (auto localBrickCoord : gpuRequests) {
        auto brickCoord = localBrickCoord + baseBrickCoord;

        // Add request to buffer
        auto promise = std::make_shared<std::promise<Brickmap>>();

        brickmapRequests.emplace_back(brickCoord, promise->get_future());

        auto entry = &brickmapRequests.back();

        // Start brickmap task
        workers.enqueue([this, promise, entry] {
            // Waits on chunk if needed, then process it and set the value
            const auto chunk = chunks.get(Chunk::BrickGrid::upper(entry->brickCoord)).get();
            const auto& brickmap = chunk->brickGrid[Chunk::BrickGrid::inner(entry->brickCoord)];
            
            // After load, set LOD color if brickmap has geometry
            if (brickmap.has_geometry())
                entry->lodColor.store(brickmap.lodColor ? brickmap.lodColor : 1, std::memory_order_release);

            // Process brickmap and set promise
            promise->set_value(preprocess(brickmap));
        });
    }

    // TODO: Default pointers to unloaded with no geometry, and check for geometry and LOD color after a chunk load.
    // 3. Update center and brickgrid based on world center
    bool gridMoved = false;
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);
    auto newChunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    if (newChunkBaseCoord != baseChunkCoord) {
        // From old base -> new base
        auto delta = (newChunkBaseCoord - baseChunkCoord) * BRICK2CHUNK;

        // Update world base
        baseChunkCoord = newChunkBaseCoord;
        baseBrickCoord = baseChunkCoord * BRICK2CHUNK;
        baseVoxelCoord = baseBrickCoord * VOXEL2BRICK;

        // Shift grid in the opposite direction of the base shift, and free out-of-bounds brickmaps
        for (BrickPointer deletedPointer : brickGrid.shift(-delta)) {
            if (deletedPointer.is_loaded())
                brickmapsToDelete.push_back(deletedPointer.pointer());
        }

        gridMoved = true;
    }

    // 4. Update GPU data
    // Rebuild request flags if grid moved, to avoid duplicate requests
    if (gridMoved) {
        Bitset<BrickGrid::VOLUME> flags;
        for (auto& e : brickmapRequests) {
            auto newLocal = e.brickCoord - baseBrickCoord;
            if (in_bounds(newLocal, glm::ivec3{0}, glm::ivec3{BRICK2WORLD - 1})) {
                flags.set(coord2index<BRICK2WORLD>(newLocal));    
            }         
        }

        // Upload the entire shifted brickgrid, and the updated request flags
        gpuStream.upload_brickgrid(brickGrid);
        gpuStream.upload_request_flags(flags);
    } else { // Otherwise only upload the dirty brick pointers
        for (auto coord : dirtyGridCoords) {
            gpuStream.upload_brick_pointer(brickGrid[coord], coord2index<BrickGrid::AXIS>(coord));
        } 
    }

    // Delete brickmaps at last
    for (uint32_t pointer : brickmapsToDelete) 
        gpuStream.delete_brickmap(pointer);
}
