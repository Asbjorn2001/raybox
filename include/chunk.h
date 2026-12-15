#pragma once

#include "common.h"
#include "brickmap.h"

// using BrickGrid = Grid<Brickmap*, BRICK2WORLD>;
// using Brickmaps = Grid<Brickmap, BRICK2CHUNK>;
struct Chunk {
    using ChunkGrid = Grid<Voxel, VOXEL2CHUNK>;
    Grid<Voxel, VOXEL2CHUNK> grid;
    glm::ivec3 coord;

    Brickmap brickmap(const glm::ivec3& coord);
    Grid<Brickmap, 4> brickmaps();
};

constexpr int MAX_CHUNKS = 1024;

struct ChunkGenerator {
    Chunk generate(glm::ivec3 chunkCoord);
};

struct ChunkPool {
    std::list<std::unique_ptr<Chunk>> cache;
    ChunkGenerator generator;

    std::unique_ptr<Chunk>& get(const glm::ivec3& chunkCoord);

    private:
    std::unique_ptr<Chunk> load(const glm::ivec3& chunkCoord);
};
