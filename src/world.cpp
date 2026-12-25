#include "world.h"
#include "brickmap.h"

// Brickmap& World::get_brickmap(const glm::ivec3& brickCoord) {
//     auto chunk = chunks.get(Chunk::BrickGrid::upper(brickCoord)).get();
//     return chunk->brickGrid[Chunk::BrickGrid::inner(brickCoord)];
// }
//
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
    // Pointers to brickmaps to delete after bricgrid update
    std::vector<uint32_t> brickmapsToDelete;
    bool gridIsDirty = false;
    bool gridMoved = false;

    // 1. Check all ready futures, and upload brickmaps
    size_t processed = 0;
    for (auto it = brickmapRequests.begin(); it != brickmapRequests.end() && processed < MAX_FEEDBACK * 2;) {
        if (it->future.wait_for(std::chrono::seconds(0))
                != std::future_status::ready) {
            ++it;
            continue;
        }

        auto& entry = *it;

        Brickmap brickmap = entry.future.get();

        // From old base -> new base
        auto delta = baseBrickCoord - entry.baseBrickCoord;

        // Move in opposite direction of the base
        auto newLocal = entry.localBrickCoord + delta;

        if (in_bounds(
                    newLocal,
                    glm::ivec3{0},
                    glm::ivec3{BRICK2WORLD - 1}))
        {
            auto oldPointer = brickGrid[newLocal];
            if (oldPointer.is_loaded())
                brickmapsToDelete.push_back(oldPointer.pointer());

            if (brickmap.has_geometry()) {
                brickGrid[newLocal] =
                    BrickPointer::loaded(gpuStream.upload_brickmap(brickmap));
            } else {
                brickGrid[newLocal] = BrickPointer::empty();
            }
            gridIsDirty = true;
        }

        // Delete from request buffer
        it = brickmapRequests.erase(it);

        ++processed;
    }

    // 2. Process feedback and enqueue brickmap generation tasks
    auto brickRequests = gpuStream.fetch_feedback();
    for (auto localBrickCoord : brickRequests) {
        auto brickCoord = localBrickCoord + baseBrickCoord;

        // Add request to buffer
        auto promise = std::make_shared<std::promise<Brickmap>>();

        brickmapRequests.push_front(BrickmapEntry{
            localBrickCoord,
            baseBrickCoord,
            promise->get_future()
        });

        workers.enqueue([this, promise, brickCoord] {
            // Waits on chunk if needed, then process it and set the value
            auto chunk = chunks.get(Chunk::BrickGrid::upper(brickCoord)).get();

            // Process brickmap and set promise
            promise->set_value(preprocess(chunk->brickGrid[Chunk::BrickGrid::inner(brickCoord)]));
        });
    }

    // TODO: Optmize by shifting the grid in memory, instead of iterating it all
    // 3. Update center and brickgrid based on world center
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);
    auto newChunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    if (newChunkBaseCoord != baseChunkCoord) {
        auto start = std::chrono::steady_clock::now();

        // From old base -> new base
        auto delta = (newChunkBaseCoord - baseChunkCoord) * BRICK2CHUNK;

        // Update world base
        baseChunkCoord = newChunkBaseCoord;
        baseBrickCoord = baseChunkCoord * BRICK2CHUNK;
        baseVoxelCoord = baseBrickCoord * VOXEL2BRICK;

        // Shift grid in the opposite direction of the base shift, and free out-of-bounds brickmaps
        auto deleted = brickGrid.shift(-delta);
        for (BrickPointer p : deleted) {
            if (p.is_loaded())
                brickmapsToDelete.push_back(p.pointer());
        }

        // Create a new brickgrid
        // BrickGrid newBrickGrid;
        // for (auto [oldLocal, oldPointer] : enumerate3d(brickGrid.slice())) {
        //     // Move pointers in opposite direction of the grid
        //     auto newLocal = oldLocal - delta;
        //     if (in_bounds(newLocal, glm::ivec3(0), glm::ivec3(BRICK2WORLD - 1))) {
        //         newBrickGrid[newLocal] = oldPointer;
        //     } else {
        //         if (oldPointer.is_loaded()) {
        //             brickmapsToDelete.push_back(oldPointer.pointer());
        //         }
        //     }
        // }
        //
        // // Update brickgrid
        // brickGrid = newBrickGrid;

        gridIsDirty = true;
        gridMoved = true;

        auto end = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        std::cout << std::format("Brickgrid update time: {}us\n", duration.count());
    }

    // 4. Update GPU data
    // Upload brickgrid if dirty
    // // TODO: Optimize by only uploading dirty pointers
    if (gridIsDirty) 
        gpuStream.upload_brickgrid(brickGrid);

    // Rebuild request flags if grid moved, to avoid duplicate requests
    if (gridMoved) {
        auto start = std::chrono::steady_clock::now();

        Bitset<BrickGrid::VOLUME> flags;
        for (const auto& e : brickmapRequests) {
            auto world = e.baseBrickCoord + e.localBrickCoord;
            auto local = world - baseBrickCoord;
            if (in_bounds(local, glm::ivec3{0}, glm::ivec3{BRICK2WORLD - 1})) {
                flags.set(coord2index<BRICK2WORLD>(local));    
            }
        }
        gpuStream.upload_request_flags(flags);

        auto end = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        std::cout << std::format("Request flags update time: {}us\n", duration.count());
    }

    // Delete brickmaps at last
    for (uint32_t pointer : brickmapsToDelete) 
        gpuStream.delete_brickmap(pointer);
}

void World::update_world_center(const glm::ivec3& worldCenter) {
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);
    auto newChunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    if (newChunkBaseCoord != baseChunkCoord) {
        auto diff = baseChunkCoord - newChunkBaseCoord;

        // Update world base
        baseChunkCoord = newChunkBaseCoord;
        baseBrickCoord = baseChunkCoord * BRICK2CHUNK;
        baseVoxelCoord = baseBrickCoord * VOXEL2BRICK;

        // Create a new brickgrid
        std::vector<uint32_t> brickmapsToDelete;
        BrickGrid newBrickGrid;
        for (auto [oldLocal, oldPointer] : enumerate3d(brickGrid.slice())) {
            auto newLocal = oldLocal + diff * BRICK2CHUNK;
            if (in_bounds(newLocal, glm::ivec3(0), glm::ivec3(BRICK2WORLD - 1))) {
                newBrickGrid[newLocal] = oldPointer;
            } else {
                if (oldPointer.is_loaded()) {
                    brickmapsToDelete.push_back(oldPointer.pointer());
                }
            }
        }

        // Update brickgrid, then delete out-of-range brickmaps
        brickGrid = newBrickGrid;
        for (uint32_t pointer : brickmapsToDelete) {
            gpuStream.delete_brickmap(pointer);
        }
    }
}
