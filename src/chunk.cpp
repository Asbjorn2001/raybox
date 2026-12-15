#include "chunk.h"

Brickmap Chunk::brickmap(const glm::ivec3& brickCoord) {
    return Brickmap(grid.slice(brickCoord * VOXEL2BRICK, brickCoord * VOXEL2BRICK + VOXEL2BRICK)); 
}

Grid<Brickmap, BRICK2CHUNK> Chunk::brickmaps() {
    Grid<Brickmap, BRICK2CHUNK> brickmaps;
    for (const auto& [coord, bm] : enumerate3d(brickmaps.slice())) {
        bm = brickmap(coord);
    }
    return brickmaps;
}

Chunk ChunkGenerator::generate(glm::ivec3 chunkCoord) {
    Chunk chunk{.coord =  chunkCoord};
    for (int x = 0; x < VOXEL2CHUNK; x++) {
        for (int z = 0; z < VOXEL2CHUNK; z++) {
            chunk.grid[{x, 0, z}] = Voxel(1);
        }
    }

    return chunk;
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

std::unique_ptr<Chunk> ChunkPool::load(const glm::ivec3& chunkCoord) {
    return std::make_unique<Chunk>(generator.generate(chunkCoord));
}
