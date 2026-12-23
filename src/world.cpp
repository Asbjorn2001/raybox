#include "world.h"
#include "brickmap.h"

Brickmap& World::get_brickmap(const glm::ivec3& brickCoord) {
    auto chunk = chunks.get(Chunk::BrickGrid::upper(brickCoord)).get();
    return chunk->brickGrid[Chunk::BrickGrid::inner(brickCoord)];
}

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
    auto& brickmap = get_brickmap(Brickmap::VoxelGrid::upper(worldCoord));
    return brickmap.get(Brickmap::VoxelGrid::inner(worldCoord));
}

void World::set(const glm::ivec3& worldCoord, Voxel voxel) {
    auto& brickmap = get_brickmap(Brickmap::VoxelGrid::upper(worldCoord));
    return brickmap.set(Brickmap::VoxelGrid::inner(worldCoord), voxel);
}

Voxel World::remove(const glm::ivec3& worldCoord) {
    auto& brickmap = get_brickmap(Brickmap::VoxelGrid::upper(worldCoord));
    return brickmap.remove(Brickmap::VoxelGrid::inner(worldCoord));
}

void World::update(const glm::ivec3& worldCenter) {
    // Pointers to brickmaps to delete after bricgrid update
    std::vector<uint32_t> brickmapsToDelete;
    bool gridIsDirty = false;
    bool gridMoved = false;

    // 1. Update center and brickgrid based on world center
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);
    auto newChunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    if (newChunkBaseCoord != baseChunkCoord) {
        auto diff = baseChunkCoord - newChunkBaseCoord;

        // Update world base
        baseChunkCoord = newChunkBaseCoord;
        baseBrickCoord = baseChunkCoord * BRICK2CHUNK;
        baseVoxelCoord = baseBrickCoord * VOXEL2BRICK;

        // Create a new brickgrid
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

        // Update brickgrid
        brickGrid = newBrickGrid;

        gridIsDirty = true;
        gridMoved = true;
    }

    // 2. Check all ready futures, and upload brickmaps
    size_t processed = 0;
    for (auto it = brickmapFutures.begin(); it != brickmapFutures.end() && processed < MAX_FEEDBACK;) {
        if (it->future.wait_for(std::chrono::seconds(0))
                != std::future_status::ready) {
            ++it;
            continue;
        }

        auto& entry = *it;

        Brickmap brickmap = entry.future.get();

        auto diff = baseBrickCoord - entry.baseBrickCoord;
        auto newLocalBrickCoord = entry.localBrickCoord + diff;

        // auto brickCoord = entry.baseBrickCoord + entry.localBrickCoord;
        // std::cout << std::format("Processing: {}, {}, {}\n", brickCoord.x, brickCoord.y, brickCoord.z);

        if (in_bounds(
                    newLocalBrickCoord,
                    glm::ivec3{0},
                    glm::ivec3{BRICK2WORLD - 1}))
        {
            auto oldPointer = brickGrid[newLocalBrickCoord];
            if (oldPointer.is_loaded())
                brickmapsToDelete.push_back(oldPointer.pointer());

            if (brickmap.has_geometry()) {
                brickGrid[newLocalBrickCoord] =
                    BrickPointer::loaded(gpuStream.upload_brickmap(brickmap));
            } else {
                brickGrid[newLocalBrickCoord] = BrickPointer::empty();
            }
            gridIsDirty = true;
        }

        // Delete from request buffer
        requestedBrickmaps.erase(entry.baseBrickCoord + entry.localBrickCoord);
        it = brickmapFutures.erase(it);

        ++processed;
    }

    // 3. Process feedback and enqueue brickmap generation tasks
    auto brickCoords = gpuStream.fetch_feedback();
    for (auto localBrickCoord : brickCoords) {
        auto brickCoord = localBrickCoord + baseBrickCoord;

        // Check if already in buffer
        if (!requestedBrickmaps.insert(brickCoord).second)
            continue;

        // std::cout << std::format("Added: {}, {}, {}\n", brickCoord.x, brickCoord.y, brickCoord.z);

        // Add request to buffer
        auto promise = std::make_shared<std::promise<Brickmap>>();

        brickmapFutures.push_front(BrickmapEntry{
            localBrickCoord,
            baseBrickCoord,
            promise->get_future()
        });

        workers.enqueue([this, promise, brickCoord] {
            // Waits on chunk if needed, then process it and set the value
            promise->set_value(preprocess(get_brickmap(brickCoord)));
        });
    }

    // 4. Update gpu data
    // Upload brickgrid if dirty
    if (gridIsDirty) 
        gpuStream.upload_brickgrid(brickGrid);

    // Reset flags if grid moved
    if (gridMoved)
        gpuStream.reset_request_flags();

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

        gpuStream.reset_request_flags();
    }
}
