#pragma once

#include <common.h>
#include <brickmap.h>
#include <tasks.h>
#include <terrain.h>
#include <future>

constexpr int MAX_CHUNKS = CHUNK2WORLD * CHUNK2WORLD * CHUNK2WORLD / 8;

struct Chunk {
    using VoxelGrid = VoxelGrid3D<Voxel, VOXEL2CHUNK>;
    using BrickGrid = BrickGrid3D<Brickmap, BRICK2CHUNK>;

    BrickGrid brickGrid;

    // Empty chunk
    Chunk() = default;

    // Chunk generated from a voxel grid
    Chunk(const VoxelGrid& voxels) {
        auto slice = brickGrid.flat_slice();
        for (auto [index, brickmap] : std::views::enumerate(slice)) {
            auto brickCoord = BrickGrid::index2coord(index);
            auto base = brickCoord.as<VoxelCoord3D>();
            brickmap = Brickmap(voxels.box_slice(base, base + VOXEL2BRICK));
        }
    }

    Voxel get(const VoxelCoord3D& localCoord) const;
    void set(const VoxelCoord3D& localCoord, Voxel voxel);
    Voxel remove(const VoxelCoord3D& localCoord);
    bool has_geometry();
};

class ChunkPool {
    struct CacheEntry {
        std::shared_future<std::shared_ptr<Chunk>> future;
        std::list<ChunkCoord3D>::iterator lruIt;
    };

    private:
    // Cache objects
    std::unordered_map<ChunkCoord3D, CacheEntry, utils::IVec3Hash> chunks;
    std::list<ChunkCoord3D> lru;

    // Terrain map for procedural generation
    Terrain terrain;

    // Chunk generating workers
    WorkerPool workers{8};

    // Generate a chunk
    Chunk generate(const ChunkCoord3D& worldCoord);
    Chunk load(const ChunkCoord3D& worldCoord);
    void evict();

    std::mutex cacheMutex;

    public:
    ChunkPool();

    // Returns true if terrain at this chunk coord is currently loading
    bool terrain_loading_at(const ChunkCoord2D& worldCoord);

    /// get a future to the chunk at this chunk coordinate
    std::shared_future<std::shared_ptr<Chunk>> get(const ChunkCoord3D& worldCoord);
};
