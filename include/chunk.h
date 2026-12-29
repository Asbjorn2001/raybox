#pragma once

#include <common.h>
#include <brickmap.h>
#include <tasks.h>
#include <terrain.h>
#include <future>

constexpr int MAX_CHUNKS = CHUNK2WORLD * CHUNK2WORLD * CHUNK2WORLD / 8;

struct Chunk {
    using VoxelGrid = Grid3D<Voxel, VOXEL2CHUNK>;
    using BrickGrid = Grid3D<Brickmap, BRICK2CHUNK>;

    BrickGrid brickGrid;
    glm::ivec3 chunkCoord;

    // Empty chunk
    Chunk(const glm::ivec3& chunkCoord) : chunkCoord(chunkCoord) {}

    // Chunk generated from a voxel grid
    Chunk(const glm::ivec3& chunkCoord, VoxelGrid& voxels) : chunkCoord(chunkCoord) {
        auto slice = brickGrid.flat_slice();
        for (auto [index, brickmap] : std::views::enumerate(slice)) {
            auto brickCoord = BrickGrid::index2coord(index);
            auto base = brickCoord * VOXEL2BRICK;
            brickmap = Brickmap(voxels.box_slice(base, base + VOXEL2BRICK));
        }
    }

    Voxel get(const glm::ivec3& localCoord) const;
    void set(const glm::ivec3& localCoord, Voxel voxel);
    Voxel remove(const glm::ivec3& localCoord);
    bool has_geometry();
};

class ChunkPool {
    struct CacheEntry {
        std::shared_future<std::shared_ptr<Chunk>> future;
        std::list<glm::ivec3>::iterator lruIt;
    };

    private:
    // Cache objects
    std::unordered_map<glm::ivec3, CacheEntry, IVec3Hash> chunks;
    std::list<glm::ivec3> lru;

    // Terrain map for procedural generation
    Terrain terrain;

    // Chunk generating workers
    WorkerPool workers{8};

    // Generate a chunk
    Chunk generate(const glm::ivec3& chunkCoord);
    Chunk load(const glm::ivec3& chunkCoord);
    void evict();

    std::mutex cacheMutex;

    public:
    ChunkPool();

    // Returns true if terrain at this chunk coord is currently loading
    bool terrain_loading_at(const glm::ivec2& chunkCoord);

    /// get a future to the chunk at this chunk coordinate
    std::shared_future<std::shared_ptr<Chunk>> get(const glm::ivec3& chunkCoord);
};
