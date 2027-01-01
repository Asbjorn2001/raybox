#include "coord.h"
#include <world.h>

World::World(const VoxelCoord3D& worldCenter) {
    auto centerChunkCoord = (worldCenter + VOXEL2CHUNK / 2).parent<ChunkCoord3D>();

    // Update world base
    baseChunkCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    baseBrickCoord = centerChunkCoord.as<BrickCoord3D>();
    baseVoxelCoord = centerChunkCoord.as<VoxelCoord3D>();

    // Upload brickgrid to GPU (default is empty + unloaded)
    gpuStream.upload_chunkgrid(chunkGrid);
}

VoxelCoord3D World::base_coord() const { return baseVoxelCoord; }

Voxel World::get(const VoxelCoord3D& worldCoord) {
    auto chunk = chunks.get(worldCoord.parent<ChunkCoord3D>()).get();
    auto brickCoord = worldCoord.parent<BrickCoord3D>();
    auto& brickmap = chunk->brickGrid[brickCoord.offset_in<ChunkCoord3D>()];
    return brickmap.get(worldCoord.offset_in<BrickCoord3D>());
}

void World::set(const VoxelCoord3D& worldCoord, Voxel voxel) {
    auto chunk = chunks.get(worldCoord.parent<ChunkCoord3D>()).get();
    auto brickCoord = worldCoord.parent<BrickCoord3D>();
    auto& brickmap = chunk->brickGrid[brickCoord.offset_in<ChunkCoord3D>()];
    return brickmap.set(worldCoord.offset_in<BrickCoord3D>(), voxel);
}

Voxel World::remove(const VoxelCoord3D& worldCoord) {
    auto chunk = chunks.get(worldCoord.parent<ChunkCoord3D>()).get();
    auto brickCoord = worldCoord.parent<BrickCoord3D>();
    auto& brickmap = chunk->brickGrid[brickCoord.offset_in<ChunkCoord3D>()];
    return brickmap.remove(worldCoord.offset_in<BrickCoord3D>());
}

// terrain server.
void World::update(const VoxelCoord3D& worldCenter) {
    // Pointers to brickmaps to delete after brickgrid update
    std::vector<ChunkPointer> chunksToDelete;
    std::vector<ChunkCoord3D> dirtyCoords;

    // 1. Check all ready futures, and upload brickmaps
    size_t processed = 0;
    for (auto it = chunkRequests.begin(); it != chunkRequests.end() && processed < MAX_FEEDBACK * 4;) {
        auto& entry = *it;

        // Compute new local from world brick coord
        auto newLocal = entry.chunkCoord - baseChunkCoord;

        if (entry.future.wait_for(std::chrono::seconds(0))
                != std::future_status::ready) {
            ++it;
            continue;
        }

        // Fetch the ready brickmap
        Chunk chunk = entry.future.get();

        // If entry is still valid, upload chunk
        if (ChunkGrid::in_bounds(newLocal)) {
            // Safety check if pointer is already loaded, and add to deletion
            auto oldPointer = chunkGrid[newLocal];
            if (oldPointer.is_loaded() && oldPointer.has_geometry())
                chunksToDelete.push_back(oldPointer);

            if (chunk.has_geometry()) {
                chunkGrid[newLocal] = ChunkPointer::loaded(gpuStream.upload_chunk(chunk));
            } else {
                chunkGrid[newLocal] = ChunkPointer::empty();
            }
            dirtyCoords.push_back(newLocal);
        }

        // Future is done, and can be deleted from request buffer
        it = chunkRequests.erase(it);

        ++processed;
    }

    // 2. Process feedback and enqueue chunk generation tasks
    auto gpuRequests = gpuStream.fetch_feedback();
    for (auto localChunkCoord : gpuRequests) {
        auto chunkCoord = localChunkCoord + baseChunkCoord;

        // Add request to buffer
        auto promise = std::make_shared<std::promise<Chunk>>();

        // Recent request are prioritized (push to front)
        chunkRequests.emplace_front(chunkCoord, promise->get_future());

        // Start brickmap task
        workers.enqueue([this, promise, chunkCoord] {
            // Waits on chunk if needed, then process it and set the value
            const auto chunk = chunks.get(chunkCoord).get();

            // Make copy, and preprocess it
            auto chunkCopy = *chunk;
            preprocess(chunkCopy);

            // Set value
            promise->set_value(std::move(chunkCopy));
        });
    }

    // 3. Update center and brickgrid based on world center
    bool gridMoved = false;
    auto centerChunkCoord = (worldCenter + VOXEL2CHUNK / 2).parent<ChunkCoord3D>();
    auto newChunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    if (newChunkBaseCoord != baseChunkCoord) {
        // From old base -> new base
        auto delta = newChunkBaseCoord - baseChunkCoord;

        // Update world base
        baseChunkCoord = newChunkBaseCoord;
        baseBrickCoord = baseChunkCoord.as<BrickCoord3D>();
        baseVoxelCoord = baseChunkCoord.as<VoxelCoord3D>();

        // Shift grid in the opposite direction of the base shift, and free out-of-bounds brickmaps
        for (ChunkPointer deletedPointer : chunkGrid.shift(-delta.ivec3())) {
            if (deletedPointer.is_loaded() && deletedPointer.has_geometry())
                chunksToDelete.push_back(deletedPointer);
        }

        gridMoved = true;
    }

    std::cout << std::format("Processed: {}, Requested: {}, Remaining: {}\n", 
            processed, gpuRequests.size(), chunkRequests.size());
    // print(chunkGrid);

    // 4. Update GPU data
    // Rebuild request flags if grid moved, to avoid duplicate requests
    if (gridMoved) {
        GPUStream::RequestFlags flags;
        for (auto& req : chunkRequests) {
            auto newLocal = req.chunkCoord - baseChunkCoord;
            if (ChunkGrid::in_bounds(newLocal)) {
                flags.set(ChunkGrid::coord2index(newLocal));    
            }         
        }

        // Upload the entire shifted brickgrid, and the updated request flags
        gpuStream.upload_chunkgrid(chunkGrid);
        gpuStream.upload_request_flags(flags);
    } else { // Otherwise only upload the dirty pointers
        for (auto coord : dirtyCoords) {
            gpuStream.upload_chunk_pointer(chunkGrid[coord], ChunkGrid::coord2index(coord));
        } 
    }

    // Delete brickmaps at last
    for (ChunkPointer ptr : chunksToDelete) 
        gpuStream.delete_chunk(ptr);
}
