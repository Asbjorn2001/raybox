#include "world.h"
#include "brickmap.h"

Brickmap& World::get_brickmap(const glm::ivec3& brickCoord) {
    auto chunk = chunks.get(Chunk::BrickGrid::upper(brickCoord)).get();
    return chunk->brickGrid[Chunk::BrickGrid::inner(brickCoord)];
}
    
BrickPointer World::generate_pointer_at(const glm::ivec3& brickCoord) {
    auto& brickmap = get_brickmap(brickCoord);

    if (brickmap.has_geometry()) {
        return BrickPointer::unloaded(0);
    } else {
        return BrickPointer::empty();
    }
}

World::World(const glm::ivec3& worldCenter) {
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);

    // Update world base
    baseChunkCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    baseBrickCoord = baseChunkCoord * BRICK2CHUNK;
    baseVoxelCoord = baseBrickCoord * VOXEL2BRICK;

    // Generate chunks
    for (auto [localBrickCoord, brickPointer] : enumerate3d(brickGrid.slice())) {
        brickPointer = generate_pointer_at(localBrickCoord + baseBrickCoord);
    }

    // Load unloaded brickmaps to GPU
    for (auto [localBrickCoord, brickPointer] : enumerate3d(brickGrid.slice())) {
        if (brickPointer.has_geometry() && !brickPointer.is_loaded() ) {
            auto& brickmap = get_brickmap(localBrickCoord + baseBrickCoord);
            brickPointer = BrickPointer::loaded(gpuStream.upload_brickmap(brickmap));
        }
    }

    // Upload brickgrid to GPU
    gpuStream.upload_brickgrid(brickGrid);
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
    // Check all ready futures, and upload brickmaps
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
            if (brickmap.has_geometry()) {
                brickGrid[newLocalBrickCoord] =
                    BrickPointer::loaded(gpuStream.upload_brickmap(brickmap));
            } else {
                brickGrid[newLocalBrickCoord] = BrickPointer::empty();
            }
        }

        // Delete from request buffer
        requestedBrickmaps.erase(entry.baseBrickCoord + entry.localBrickCoord);
        it = brickmapFutures.erase(it);

        ++processed;
    }

    // Process feedback and enqueue brickmap generation tasks
    auto brickCoords = gpuStream.process_feedback();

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

    // Update center and brickgrid
    update_world_center(worldCenter);

    // Upload brickgrid
    gpuStream.upload_brickgrid(brickGrid);
}

// TODO: Implement task queue for multithreading.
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
        std::vector<size_t> brickmapsToDelete;
        BrickGrid newBrickGrid = brickGrid;
        for (auto [localBrickCoord, brickPointer] : enumerate3d(newBrickGrid.slice())) {
            auto translatedCoord = localBrickCoord - diff * BRICK2CHUNK;
            if (in_bounds(translatedCoord, glm::ivec3(0), glm::ivec3(BRICK2WORLD - 1))) {
                brickPointer = brickGrid[translatedCoord];
            } else {
                if (brickPointer.is_loaded()) {
                    brickmapsToDelete.push_back(brickPointer.pointer());
                }
                brickPointer = BrickPointer::unloaded(0);
            }
        }

        // Update brickgrid, then delete out-of-range brickmaps
        brickGrid = newBrickGrid;
        for (size_t pointer : brickmapsToDelete) {
            gpuStream.delete_brickmap(pointer);
        }

        gpuStream.reset_request_flags();
    }
}
