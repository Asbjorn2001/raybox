#include <gpustream.h>

GPUStream::GPUStream() {
        // TODO: make feedback buffer
        // int size = 256;
        // GLuint feedbackBuffer;
        // GLbitfield readFlags = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        // glCreateBuffers(1, &feedbackBuffer);
        // glNamedBufferStorage(feedbackBuffer, size, nullptr, readFlags);
        // void* feedbackPtr = glMapNamedBufferRange(feedbackBuffer, 0, size, readFlags);

        for (GLuint i = 0; i < MAX_BRICKMAPS; i++)
            freeSlots.push_back(i);

        glCreateBuffers(1, &brickmapBuffer);

        glNamedBufferStorage(
            brickmapBuffer,
            MAX_BRICKMAPS * Brickmap::N / 8,
            nullptr,
            GL_DYNAMIC_STORAGE_BIT
        );

        glBindBufferBase(
            GL_SHADER_STORAGE_BUFFER,
            0,
            brickmapBuffer
        );
    } 

GLuint GPUStream::allocate() {
    if (freeSlots.empty())
        throw std::runtime_error("Brickmap pool full");

    auto index = freeSlots.back();
    freeSlots.pop_back();

    return index;
}

void GPUStream::deallocate(GLuint index) {
    freeSlots.push_back(index);
}

void GPUStream::upload_brickmap(Brickmap* brickmap, GLuint index) {
    glNamedBufferSubData(
            brickmapBuffer,
            index,
            sizeof(Brickmap),
            (void*)brickmap
            );
}

