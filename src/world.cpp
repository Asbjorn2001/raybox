#include "world.h"

Chunk* World::get_chunk(const glm::ivec3& chunkCoord) {
    return chunks.get(chunkCoord);
}

Brickmap& World::get_brickmap(const glm::ivec3& brickCoord) {
    auto chunk = get_chunk(Chunk::BrickGrid::upper(brickCoord));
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

World::World(const glm::ivec3& worldCenter) : 
    brickRequestCh(256),
    brickResponseCh(256),
    gpuStream(brickRequestCh, brickResponseCh)
{
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);
    chunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    brickBaseCoord = chunkBaseCoord * BRICK2CHUNK;
    voxelBaseCoord = brickBaseCoord * VOXEL2BRICK;

    // Generate chunks
    for (auto [localBrickCoord, brickPointer] : enumerate3d(gpuStream.brickGrid.slice())) {
        brickPointer = generate_pointer_at(localBrickCoord + brickBaseCoord);
    }

    // Load unloaded brickmaps to GPU
    for (auto [localBrickCoord, brickPointer] : enumerate3d(gpuStream.brickGrid.slice())) {
        if (brickPointer.has_gemoetry() && !brickPointer.is_loaded() ) {
            auto& brickmap = get_brickmap(localBrickCoord + brickBaseCoord);
            gpuStream.upload_brickmap(brickmap, localBrickCoord);
        }
    }

    // Upload brickgrid to GPU
    gpuStream.upload_brickgrid();

    /* std::jthread producer([this] {
        while (true) {
            if (brickRequestCh.is_closed() || brickResponseCh.is_closed())
                break;

            if (auto request = brickRequestCh.try_receive()) {
                const auto& brickmap = get_brickmap(request->brickCoord);
                BrickmapResponse respone(request->brickCoord, preprocess(brickmap));
                while (!brickResponseCh.try_send(respone) && !brickResponseCh.is_closed()) {
                    std::this_thread::yield();
                }
            } else {
                std::this_thread::yield();
            }
        }
    }); */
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

void World::set_world_center(const glm::ivec3& worldCenter) {
    auto centerChunkCoord = Chunk::VoxelGrid::upper(worldCenter + VOXEL2CHUNK / 2);
    auto newChunkBaseCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    if (newChunkBaseCoord != chunkBaseCoord) {
        auto diff = newChunkBaseCoord - chunkBaseCoord;
        chunkBaseCoord = newChunkBaseCoord;
        brickBaseCoord = chunkBaseCoord * BRICK2CHUNK;
        voxelBaseCoord = brickBaseCoord * VOXEL2BRICK;
        auto newBrickGrid = gpuStream.brickGrid;
        for (auto [brickCoord, brickPointer] : enumerate3d(newBrickGrid.slice())) {
            auto translatedCoord = brickCoord - diff;
            if (in_bounds(translatedCoord, glm::ivec3(0), glm::ivec3(BRICK2WORLD - 1))) {
                brickPointer = gpuStream.brickGrid[translatedCoord];
            } else {
                brickPointer = generate_pointer_at(brickCoord + brickBaseCoord);
            }
        }

        gpuStream.brickGrid = newBrickGrid;
    }
}

void World::update() {

}
