#pragma once

#include <common.h>
#include <brickmap.h>
#include "allocator.h"

constexpr int MAX_BRICKMAPS = 2048;
constexpr size_t MAX_SETS = MAX_BRICKMAPS / 2;
constexpr size_t MIN_BLOCK_SIZE = VOXEL2BRICK;
constexpr size_t MAX_BLOCK_SIZE = VOXEL2BRICK * VOXEL2BRICK * VOXEL2BRICK;
constexpr size_t MAX_FEEDBACK = 256;

struct FeedbackBuffer {
    uint32_t count;
    uint32_t brickmapIndices[MAX_FEEDBACK];
};

// Memory stream procedure
// Check for chunks that must be loaded from disk, and start loading.
// Check for brickmap requests from GPU and forward these.
// Check for brickmaps that have been generated, and ready to be (re)uploaded to GPU.
// Keep BrickGrid (pointers) up to date.
struct GPUStream {
    using BrickGrid = Grid<BrickPointer, BRICK2WORLD>;

    GLuint brickGridBuffer;
    GLuint brickmapBuffer;
    GLuint voxelBuffer;
    GLuint feedbackBuffer;
    
    // GPU allocators
    FixedBlockAllocator<RawBrickmap, MAX_BRICKMAPS> brickmapAllocator;
    SetAllocator<MAX_SETS, MIN_BLOCK_SIZE, MAX_BLOCK_SIZE> voxelAllocator;

    // Maps brickmaps to their respective voxel pointers for deletion;
    size_t voxelPointers[MAX_BRICKMAPS];

    GPUStream(); 

    GLuint upload_brickmap(Brickmap& brickmap);
    void delete_brickmap(GLuint brickmapPointer);

    void upload_brickgrid(BrickGrid& brickGrid);

    void process_feedback();
};
