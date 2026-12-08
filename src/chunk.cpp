#include "chunk.h"


Brickmaps Chunk::brickmaps() {
    Brickmaps bricks; 
    for (auto [pos, v] : enumerate3d(bricks.slice())) {
        bricks[pos] = Brickmap(subgrid<Voxel, VOXELS_PER_CHUNK_DIM, BRICKMAP_DIM>(voxels, pos * BRICKMAP_DIM));
    }

    return bricks;
}

Chunk ChunkGenerator::generate(glm::ivec3 chunkCoord) {
    VoxelGrid voxels{};
    GridSlice<Voxel, VOXELS_PER_CHUNK_DIM> slice{voxels, {2, 2, 2}, {4, 4, 4}};
    for (int x = 0; x < VOXELS_PER_CHUNK_DIM; x++) {
        for (int z = 0; z < VOXELS_PER_CHUNK_DIM; z++) {
            voxels[{x, 0, z}] = Voxel(1);
        }
    }

    return Chunk {
        .coord = chunkCoord,
            .voxels = voxels,
    };  
}

std::unique_ptr<Chunk>& ChunkPool::get(const glm::ivec3& chunkCoord) {
    auto it = std::find_if(
        cache.begin(),
        cache.end(),
        [&chunkCoord](const std::unique_ptr<Chunk>& c) { return c->coord == chunkCoord; }
    );

    // Cache hit, move to front
    if (it != cache.end()) {
        cache.splice(cache.begin(), cache, it);
        return cache.front();
    };

    // Cahce miss, check size
    if (cache.size() >= MAX_CHUNKS) {
        cache.pop_back();
    }

    cache.emplace_front(load(chunkCoord));
    return cache.front();
}

std::unique_ptr<Chunk> ChunkPool::load(glm::ivec3 chunkCoord) {
    return std::make_unique<Chunk>(generator.generate(chunkCoord));
}
