#pragma once

#include "common.h"
#include "brickmap.h"
#include "tasks.h"
#include <future>

struct Chunk {
    using VoxelGrid = Grid<Voxel, VOXEL2CHUNK>;
    using BrickGrid = Grid<Brickmap, BRICK2CHUNK>;

    BrickGrid brickGrid;
    glm::ivec3 chunkCoord;

    Chunk(const glm::ivec3& chunkCoord, VoxelGrid& voxels);

    Voxel get(const glm::ivec3& localCoord);
    void set(const glm::ivec3& localCoord, Voxel voxel);
    Voxel remove(const glm::ivec3& localCoord);
    bool has_geometry();
};

constexpr int MAX_CHUNKS = CHUNK2WORLD * 64;

struct ChunkGenerator {
    Chunk generate(glm::ivec3 chunkCoord);
};

struct ChunkPool {
    using CacheEntry = struct {
        std::shared_future<std::shared_ptr<Chunk>> future;
        std::list<glm::ivec3>::iterator lruIt;
    };

    std::unordered_map<glm::ivec3, CacheEntry, IVec3Hash> chunks;
    std::list<glm::ivec3> lru;

    ChunkGenerator generator;

    // Chunk generating workers
    WorkerPool workers{4};

    ChunkPool();

    std::shared_future<std::shared_ptr<Chunk>> get(const glm::ivec3& chunkCoord);
    void update();

    private:
    Chunk load(const glm::ivec3& chunkCoord);
    void evict();

    std::mutex cacheMutex;
};
