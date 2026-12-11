#include <common.h>
#include <brickmap.h>

struct BrickGenerator {
    std::queue<glm::ivec3> jobQueue;
};

constexpr int MAX_BRICKMAPS = 1024;

// Memory stream procedure
// Check for chunks that must be loaded from disk, and start loading.
// Check for birckmap requests from GPU and forward these.
// Check for brickmaps that have been generated, and ready to be (re)uploaded to GPU.
// Keep BrickGrid (pointers) up to date.
struct GPUStream {
    GLuint brickmapBuffer;

    std::vector<GLuint> freeSlots;
    Brickmap brickmaps[MAX_BRICKMAPS];

    GPUStream(); 

    GLuint allocate();

    void deallocate(GLuint index);

    void upload_brickmap(Brickmap* brickmap, GLuint index);
};
