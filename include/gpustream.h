#pragma once

#include <common.h>
#include <brickmap.h>
#include "allocator.h"
#include "channel.h"

struct BrickmapRequest {
    glm::ivec3 brickCoord;
};

struct BrickmapResponse {
    glm::ivec3 brickCoord;
    Brickmap brickmap;
};

constexpr int MAX_BRICKMAPS = 1024;
constexpr size_t MAX_SETS = MAX_BRICKMAPS / 2;
constexpr size_t MIN_BLOCK_SIZE = VOXEL2BRICK;
constexpr size_t MAX_BLOCK_SIZE = VOXEL2BRICK * VOXEL2BRICK * VOXEL2BRICK;

// Memory stream procedure
// Check for chunks that must be loaded from disk, and start loading.
// Check for brickmap requests from GPU and forward these.
// Check for brickmaps that have been generated, and ready to be (re)uploaded to GPU.
// Keep BrickGrid (pointers) up to date.
struct GPUStream {
    GLuint brickGridBuffer;
    GLuint brickmapBuffer;
    GLuint voxelBuffer;

    Channel<BrickmapRequest>& brickRequestCh;
    Channel<BrickmapResponse>& brickResponseCh;

    std::vector<GLuint> freeSlots;
    Brickmap brickmaps[MAX_BRICKMAPS];

    SetAllocator<MAX_SETS, MIN_BLOCK_SIZE, MAX_BLOCK_SIZE> voxelAllocator;

    GPUStream(
        Channel<BrickmapRequest>& brickmapRequests,
        Channel<BrickmapResponse>& brickmapResponses
    ); 

    GLuint allocate();
    void deallocate(GLuint index);
    void upload_brickmap(Brickmap* brickmap, GLuint index);
    // void upload_brickgrid(const World::BrickGrid& brickGrid);
};
