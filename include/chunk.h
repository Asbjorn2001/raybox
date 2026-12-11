#include "common.h"
#include "brickmap.h"

using BrickGrid = Grid<Brickmap*, BRICK2WORLD>;
using VoxelGrid = Grid<Voxel, VOXEL2CHUNK>;
using Brickmaps = Grid<Brickmap, BRICK2CHUNK>;

constexpr int MAX_CHUNKS = 1024;

struct Chunk {

    glm::ivec3 coord;
    VoxelGrid voxels;
    Grid<bool, BRICK2CHUNK> dirtyBricks;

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
