#include <common.h>
#include <brickmap.h>

struct BrickGenerator {
    std::queue<glm::ivec3> jobQueue;
};

constexpr int MAX_BRICKMAPS = 1024;
constexpr int MAX_VOXELS = 4096;
constexpr int MIN_BLOCKSIZE = 4;

// struct BuddyNode {
//     size_t pointer; // Pointer to the block in memory represented by this node
//     size_t size; // Size of the memory block pointed to by this node
//     size_t largestFreeBlock; // The largest allocatable size in this node
//     BuddyNode* left = nullptr;
//     BuddyNode* right = nullptr;
// };
//
// struct BuddyAllocator {
//     BuddyNode* root;
//     size_t totalSize;
//     uint8_t* memory;
//
//     BuddyAllocator(size_t size, uint8_t* memory);
//
//     void* malloc(size_t size);
//     bool free(size_t pointer);
// };


// Memory stream procedure
// Check for chunks that must be loaded from disk, and start loading.
// Check for birckmap requests from GPU and forward these.
// Check for brickmaps that have been generated, and ready to be (re)uploaded to GPU.
// Keep BrickGrid (pointers) up to date.
struct GPUStream {
    GLuint brickmapBuffer;
    GLuint voxelBuffer;

    std::vector<GLuint> freeSlots;
    Brickmap brickmaps[MAX_BRICKMAPS];

    Voxel voxels[MAX_VOXELS];
    // BuddyNode memoryRoot;

    GPUStream(); 

    GLuint allocate();

    void deallocate(GLuint index);

    void upload_brickmap(Brickmap* brickmap, GLuint index);
};
