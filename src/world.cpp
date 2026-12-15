#include "world.h"

Brickmap& World::get_brickmap(const glm::ivec3& brickCoord) {
    auto chunk = chunks.get(Chunk::BrickGrid::coord_upper(brickCoord));
    return chunk->brickGrid[Chunk::BrickGrid::coord_inner(brickCoord)];
}
    
BrickmapPointer World::generate_pointer_at(const glm::ivec3& brickCoord) {
    auto& brickmap = get_brickmap(brickCoord);

    if (brickmap.has_gemoetry()) {
        return BrickmapPointer::unloaded(0);
    } else {
        return BrickmapPointer::empty();
    }
}

World::World(const glm::ivec3& worldCenter) : 
    brickRequestCh(Channel<BrickmapRequest>(256)),
    brickResponseCh(Channel<BrickmapResponse>(256)),
    gpuStream(GPUStream(brickRequestCh, brickResponseCh))
{
    for (auto [brickCoord, brickPointer] : enumerate3d(brickGrid.slice())) {
        brickPointer = generate_pointer_at(brickCoord);
    }

    std::jthread producer([this] {
        while (true) {
            if (brickRequestCh.is_closed() || brickResponseCh.is_closed())
                break;

            if (auto request = brickRequestCh.try_receive()) {
                // Generate occlusion brickmap
                const auto& brickmap = get_brickmap(request->brickCoord);
                BrickmapResponse respone(request->brickCoord, preprocess(brickmap));
                while (!brickResponseCh.try_send(respone) && !brickResponseCh.is_closed()) {
                    std::this_thread::yield();
                }
            } else {
                std::this_thread::yield();
            }
        }
    });
}

Voxel World::get(const glm::ivec3& worldCoord) {
    auto chunkCoord = Chunk::VoxelGrid::coord_upper(worldCoord);
    auto voxelCoord = Chunk::VoxelGrid::coord_inner(worldCoord);
    auto chunk = chunks.get(chunkCoord);
    return chunk->get(voxelCoord);
}

void World::set(const glm::ivec3& worldCoord, Voxel voxel) {
    auto chunkCoord = Chunk::VoxelGrid::coord_upper(worldCoord);
    auto voxelCoord = Chunk::VoxelGrid::coord_inner(worldCoord);
    auto chunk = chunks.get(chunkCoord);
    chunk->set(voxelCoord, voxel);
}

Voxel World::remove(const glm::ivec3& worldCoord) {
    auto chunkCoord = Chunk::VoxelGrid::coord_upper(worldCoord);
    auto voxelCoord = Chunk::VoxelGrid::coord_inner(worldCoord);
    auto chunk = chunks.get(chunkCoord);
    return chunk->remove(voxelCoord);
}

void World::set_world_center(const glm::ivec3& worldCenter) {
    auto centerChunkCoord = Chunk::VoxelGrid::coord_upper(worldCenter + VOXEL2CHUNK / 2);
    auto newZeroCoord = centerChunkCoord - CHUNK2WORLD / 2; 
    if (newZeroCoord != zeroCoord) {
        auto diff = newZeroCoord - zeroCoord;
        auto newBrickGrid = brickGrid;
        for (auto [brickCoord, brickPointer] : enumerate3d(newBrickGrid.slice())) {
            auto translatedCoord = brickCoord - diff;
            if (in_bounds(translatedCoord, glm::ivec3(0), glm::ivec3(BRICK2WORLD))) {
                brickPointer = brickGrid[translatedCoord];
            } else {
                brickPointer = generate_pointer_at(brickCoord);
            }
        }

        brickGrid = newBrickGrid;
        zeroCoord = newZeroCoord;
    }
}

// void fetch_chunk(glm::ivec3 chunkCoord) {}
// void updateChunkGrid();
