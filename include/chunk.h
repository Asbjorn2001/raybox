#pragma once

#include "common.h"
#include "brickmap.h"
#include "channel.h"
#include <functional>

struct Chunk {
    using VoxelGrid = Grid<Voxel, VOXEL2CHUNK>;
    using BrickGrid = Grid<Brickmap, BRICK2CHUNK>;

    BrickGrid brickGrid;
    glm::ivec3 coord;

    Chunk(const glm::ivec3& chunkCoord, VoxelGrid& voxels );

    Brickmap& brickmap(const glm::ivec3& brickCoord);

    Voxel get(const glm::ivec3& localCoord);
    void set(const glm::ivec3& localCoord, Voxel voxel);
    Voxel remove(const glm::ivec3& localCoord);
    bool has_gemoetry();
};

constexpr int MAX_CHUNKS = 1024;

struct ChunkRequest {
    glm::ivec3 chunkCoord;
};

struct ChunkResponse {
    glm::ivec3 chunkCoord;
    Chunk chunk;
};

struct ChunkGenerator {
    Chunk generate(glm::ivec3 chunkCoord);
};

struct ChunkPool {
    std::list<Chunk> cache;
    ChunkGenerator generator;
    std::unordered_map<glm::ivec3, std::queue<std::function<void()>>, IVec3Hash> loadCallbacks;
    
    Channel<ChunkRequest> chunkRequestCh;
    Channel<ChunkResponse> chunkResponseCh;

    ChunkPool();

    Chunk* get(const glm::ivec3& chunkCoord);
    void update();

    private:
    Chunk load(const glm::ivec3& chunkCoord);
};
