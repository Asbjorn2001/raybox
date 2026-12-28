#pragma once

#include <common.h>
#include <brickmap.h>
#include <allocator.h>
#include <glad/glad.h>

constexpr int MAX_BRICKMAPS = BRICK2WORLD * BRICK2WORLD * BRICK2WORLD / 8;
constexpr size_t MAX_SETS = MAX_BRICKMAPS / 8;
constexpr size_t MIN_BLOCK_SIZE = VOXEL2BRICK;
constexpr size_t MAX_BLOCK_SIZE = VOXEL2BRICK * VOXEL2BRICK * VOXEL2BRICK;
constexpr size_t MAX_FEEDBACK = BRICK2WORLD * BRICK2WORLD / 8;

// Memory stream procedure
// Check for chunks that must be loaded from disk, and start loading.
// Check for brickmap requests from GPU and forward these.
// Check for brickmaps that have been generated, and ready to be (re)uploaded to GPU.
// Keep BrickGrid (pointers) up to date.
class GPUStream {
    using BrickGrid = Grid3D<BrickPointer, BRICK2WORLD>;
    struct RawBrickmap {
        uint32_t solidMask[Brickmap::Bitset::WORD_COUNT];
        uint32_t voxelPointer;
        uint32_t lodColor;
    };
    struct FeedbackBuffer {
        uint32_t count;
        uint32_t brickIndices[MAX_FEEDBACK];
    };

    private:
    GLuint brickGridBuffer;
    GLuint brickmapBuffer;
    GLuint voxelBuffer;
    GLuint feedbackBuffer;
    GLuint requestFlagsBuffer;
    GLuint materialBuffer;

    // GPU allocators
    FixedBlockAllocator<RawBrickmap, MAX_BRICKMAPS> brickmapAllocator;
    SetAllocator<MAX_SETS, MIN_BLOCK_SIZE, MAX_BLOCK_SIZE> voxelAllocator;

    // Maps brickmaps to their respective voxel pointers for deletion;
    std::unique_ptr<size_t[]> voxelPointers;

    public:
    GPUStream(); 

    GLuint upload_brickmap(const Brickmap& brickmap);
    void delete_brickmap(GLuint pointer);

    void upload_brickgrid(const BrickGrid& brickGrid);
    void upload_brick_pointer(BrickPointer pointer, size_t index);
    void upload_request_flags(const Bitset<BrickGrid::VOLUME>& flags);

    std::vector<glm::ivec3> fetch_feedback();

};
