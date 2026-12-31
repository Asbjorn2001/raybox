#pragma once

#include <common.h>
#include <chunk.h>
#include <gpustream.h>
#include <brickmap.h>
#include <tasks.h>

// TODO: Turn brickgrid into ring buffer to avoid heavy shift operation, use multiple grid levels for different detail levels
// to support close and long distance rendering. Maybe set allocator should be heap-allocated.
//
// World generation procedure:
// Check player position. Did it move into a new quadrant?
// If yes, update the chunk grid accordingly
// Update and upload brickGrid indices according to new world center position, potentially loading in new chunks.
// Generate and upload brickmaps according to GPU requests.
class World {
    using ChunkGrid = ChunkGrid3D<ChunkPointer, CHUNK2WORLD>;

    struct RequestEntry {
        ChunkCoord3D chunkCoord;
        std::future<Chunk> future;

        RequestEntry(ChunkCoord3D coord, std::future<Chunk> fut) : 
            chunkCoord(coord), future(std::move(fut)) {}
    };

    private:
    // The world coord that defines the bottom, left, near point in the chunkgrid
    ChunkCoord3D baseChunkCoord; 
    BrickCoord3D baseBrickCoord;
    VoxelCoord3D baseVoxelCoord;

    GPUStream gpuStream;
    ChunkPool chunks;

    // Grid of pointers
    ChunkGrid chunkGrid;

    // Background workers
    // TODO: Move work entirely into chunkpool
    WorkerPool workers{8};

    std::list<RequestEntry> chunkRequests;

    public:
    World(const VoxelCoord3D& worldCenter);

    /// Updates the grid center by updating the local zero coord
    void update(const VoxelCoord3D& worldCenter);

    /// Returns the world base voxel coord
    VoxelCoord3D base_coord() const;

    Voxel get(const VoxelCoord3D& worldCoord);
    void set(const VoxelCoord3D& worldCoord, Voxel voxel);
    Voxel remove(const VoxelCoord3D& worldCoord);
};
