#pragma once

#include "common.h"
#include "chunk.h"
#include "gpustream.h"
#include "brickmap.h"
#include "tasks.h"


// World generation procedure:
// Check player position. Did it move into a new quadrant?
// If yes, update the chunk grid accordingly (consider cache optimization?)
// Update and upload brickGrid indices according to new world center position, potentially loading in new chunks.
// Generate and upload brickMaps according to GPU requests.
// Execute rendering concurrently.
class World {
    using ChunkGrid = Grid<Chunk, CHUNK2WORLD>;
    using BrickGrid = Grid<BrickPointer, BRICK2WORLD>;
    struct BrickmapEntry {
        glm::ivec3 localBrickCoord;
        glm::ivec3 baseBrickCoord;
        std::future<Brickmap> future;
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

    std::list<BrickmapEntry> brickmapFutures;
    std::unordered_set<glm::ivec3, IVec3Hash> requestedBrickmaps;

    void update_world_center(const glm::ivec3& worldCenter);
    Brickmap& get_brickmap(const glm::ivec3& brickCoord);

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
