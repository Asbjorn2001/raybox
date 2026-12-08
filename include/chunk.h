#include "common.h"
#include "brickmap.h"

using BrickGrid = Grid<Brickmap*, BRICK_GRID_DIM>;
using VoxelGrid = Grid<Voxel, VOXELS_PER_CHUNK_DIM>;
using Brickmaps = Grid<Brickmap, CHUNK_DIM>;

constexpr int MAX_CHUNKS = 1024;

struct Chunk {

    glm::ivec3 coord;
    VoxelGrid voxels;
    Grid<bool, CHUNK_DIM> dirtyBricks;

    Brickmaps brickmaps();

    bool add(Voxel voxel, glm::ivec3 localCoord);
    bool remove(glm::ivec3 localCoord);
    Voxel get(glm::ivec3 localCoord);
};

struct ChunkGenerator {
    Chunk generate(glm::ivec3 chunkCoord);
};

struct ChunkPool {
    std::list<std::unique_ptr<Chunk>> cache;
    ChunkGenerator generator;

    std::unique_ptr<Chunk>& get(const glm::ivec3& chunkCoord);
    std::unique_ptr<Chunk> load(glm::ivec3 chunkCoord);
};
