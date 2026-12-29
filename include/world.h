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
    using ChunkGrid = Grid3D<Chunk, CHUNK2WORLD>;
    using BrickGrid = Grid3D<BrickPointer, BRICK2WORLD>;

    struct BrickmapEntry {
        glm::ivec3 brickCoord;
        std::future<Brickmap> future;

        BrickmapEntry(glm::ivec3 coord, std::future<Brickmap> fut) : 
            brickCoord(coord), future(std::move(fut)) {}
    };

    private:
    // The world coord that defines the bottom, left, near point in the chunkgrid
    glm::ivec3 baseChunkCoord; 
    glm::ivec3 baseBrickCoord;
    glm::ivec3 baseVoxelCoord;

    GPUStream gpuStream;
    ChunkPool chunks;

    // Grid of pointers
    BrickGrid brickGrid;

    // Brickmap workers
    WorkerPool workers{4};

    std::list<BrickmapEntry> brickmapRequests;

    public:
    World(const glm::ivec3& worldCenter);

    /// Updates the grid center by updating the local zero coord
    void update(const glm::ivec3& worldCenter);

    /// Returns the world base voxel coord
    glm::ivec3 base_coord() const;

    Voxel get(const glm::ivec3& worldCoord);
    void set(const glm::ivec3& worldCoord, Voxel voxel);
    Voxel remove(const glm::ivec3& worldCoord);
};
