#include "world.h"
#include <cstddef>

Brickmap& World::get_brickmap(const glm::ivec3& brickCoord) {
    auto chunk = chunks.get(Chunk::BrickGrid::upper(brickCoord));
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
    chunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    brickBaseCoord = chunkBaseCoord * BRICK2CHUNK;
    voxelBaseCoord = brickBaseCoord * VOXEL2BRICK;

    // Generate chunks
    for (auto [localBrickCoord, brickPointer] : enumerate3d(brickGrid.slice())) {
        brickPointer = generate_pointer_at(localBrickCoord + brickBaseCoord);
    }

    // Load unloaded brickmaps to GPU
    for (auto [localBrickCoord, brickPointer] : enumerate3d(brickGrid.slice())) {
        if (brickPointer.has_geometry() && !brickPointer.is_loaded() ) {
            auto& brickmap = get_brickmap(localBrickCoord + brickBaseCoord);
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

// TODO: Implement task queue for multithreading.
void World::update_world_center(const glm::ivec3& worldCenter) {
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);
    auto newChunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    if (newChunkBaseCoord != chunkBaseCoord) {
        auto diff = newChunkBaseCoord - chunkBaseCoord;

        // Update world base
        chunkBaseCoord = newChunkBaseCoord;
        brickBaseCoord = chunkBaseCoord * BRICK2CHUNK;
        voxelBaseCoord = brickBaseCoord * VOXEL2BRICK;

        // Create a new brickgrid
        std::vector<size_t> brickmapsToDelete;
        BrickGrid newBrickGrid = brickGrid;
        for (auto [localBrickCoord, brickPointer] : enumerate3d(newBrickGrid.slice())) {
            auto translatedCoord = localBrickCoord + diff * BRICK2CHUNK;
            if (in_bounds(translatedCoord, glm::ivec3(0), glm::ivec3(BRICK2WORLD - 1))) {
                brickPointer = brickGrid[translatedCoord];
            } else {
                if (brickPointer.is_loaded()) {
                    brickmapsToDelete.push_back(brickPointer.pointer());
                }
                auto& brickmap = get_brickmap(localBrickCoord + brickBaseCoord);
                if (brickmap.has_geometry()) {
                    brickPointer = BrickPointer::loaded(gpuStream.upload_brickmap(brickmap));
                } else {
                    brickPointer = BrickPointer::empty();
                }
            }
        }

        // Upload brickgrid, then delete out-of-range brickmaps
        brickGrid = newBrickGrid;
        gpuStream.upload_brickgrid(brickGrid);
        for (size_t pointer : brickmapsToDelete) {
            gpuStream.delete_brickmap(pointer);
        }
    }
}
