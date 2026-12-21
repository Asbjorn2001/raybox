#pragma once

#include "common.h"
#include "chunk.h"
#include "gpustream.h"


// World generation procedure:
// Check player position. Did it move into a new quadrant?
// If yes, update the chunk grid accordingly (consider cache optimization?)
// Update and upload brickGrid indices according to new world center position, potentially loading in new chunks.
// Generate and upload brickMaps according to GPU requests.
// Execute rendering concurrently.
struct World {
    using ChunkGrid = Grid<Chunk, CHUNK2WORLD>;

    Channel<BrickmapRequest> brickRequestCh;
    Channel<BrickmapResponse> brickResponseCh;

    GPUStream gpuStream;
    ChunkPool chunks;

    World(const glm::ivec3& worldCenter);

    // The world coord that defines the bottom, left, near point in the chunkgrid
    glm::ivec3 chunkBaseCoord; 
    glm::ivec3 brickBaseCoord;
    glm::ivec3 voxelBaseCoord;

    // Updates the grid center by updating the local zero coord
    void set_world_center(const glm::ivec3& worldCenter);
    void update();

    Voxel get(const glm::ivec3& worldCoord);
    void set(const glm::ivec3& worldCoord, Voxel voxel);
    Voxel remove(const glm::ivec3& worldCoord);

    private:
    BrickPointer generate_pointer_at(const glm::ivec3& brickCoord);
    Brickmap& get_brickmap(const glm::ivec3& brickCoord);
    Chunk* get_chunk(const glm::ivec3& chunkCoord);
};
