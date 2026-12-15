#include "world.h"

Voxel& World::get(glm::ivec3 worldCoord) {
    auto chunkCoord = Chunk::ChunkGrid::coord_upper(worldCoord);
    auto voxelCoord = Chunk::ChunkGrid::coord_inner(worldCoord);
    auto& chunk = chunks.get(chunkCoord);
    return chunk->grid[voxelCoord];
}

void World::set(glm::ivec3 worldCoord, Voxel voxel) {
    get(worldCoord) = voxel;
}

bool World::remove(glm::ivec3 worldCoord) {
    Voxel& v = get(worldCoord);
    if (v.value == 0) return false;
    v = Voxel(0);
    return true;
}

// void fetch_chunk(glm::ivec3 chunkCoord) {}
// void updateChunkGrid();
