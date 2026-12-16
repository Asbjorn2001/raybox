#include <cstring>
#include <gpustream.h>

GPUStream::GPUStream(
        Channel<BrickmapRequest>& brickRequestCh,
        Channel<BrickmapResponse>& brickResponseCh
        ) : brickRequestCh(brickRequestCh), brickResponseCh(brickResponseCh) {
    // TODO: make feedback buffer
    // int size = 256;
    // GLuint feedbackBuffer;
    // GLbitfield readFlags = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
    // glCreateBuffers(1, &feedbackBuffer);
    // glNamedBufferStorage(feedbackBuffer, size, nullptr, readFlags);
    // void* feedbackPtr = glMapNamedBufferRange(feedbackBuffer, 0, size, readFlags);

    // Initialize brickmap memory
    for (GLuint i = 0; i < MAX_BRICKMAPS; i++)
        freeSlots.push_back(i);

    // Create brickmap buffer
    glCreateBuffers(1, &brickmapBuffer);
    glNamedBufferStorage(
        brickmapBuffer,
        MAX_BRICKMAPS * sizeof(RawBrickmap),
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(
            GL_SHADER_STORAGE_BUFFER,
            0,
            brickmapBuffer
            );

    // Create brick grid buffer
    glCreateBuffers(1, &brickGridBuffer);
    glNamedBufferStorage(
        brickGridBuffer,
        sizeof(brickGrid),
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        1,
        brickGridBuffer
    );

    // Create voxel buffer
    glCreateBuffers(1, &voxelBuffer);
    glNamedBufferStorage(
        voxelBuffer,
        voxels.TOTAL_SIZE,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(
        GL_SHADER_STORAGE_BUFFER,
        2,
        voxelBuffer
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

// TODO: change voxel buffer to simply spit out offsets with no internal memory management
void GPUStream::upload_brickmap(Brickmap& brickmap, glm::ivec3 gridCoord) {
    auto result = voxels.malloc(brickmap.voxels.size());
    if (!result) return;

    size_t offset = *result;

    auto index = allocate();
    RawBrickmap rawBrickmap = {
        .solidMask = brickmap.solidMask,
        .voxelPointer = static_cast<uint32_t>(offset),
        .lodColor = brickmap.lodColor,
    };

    glNamedBufferSubData(
        voxelBuffer,
        offset,
        brickmap.voxels.size(),
        brickmap.voxels.data()
    );

    glNamedBufferSubData(
        brickmapBuffer,
        index * sizeof(RawBrickmap),
        sizeof(RawBrickmap),
        (void*)&rawBrickmap
    );

    brickmaps[index] = rawBrickmap;
    gridReference[index] = gridCoord;
    brickGrid[gridCoord] = BrickmapPointer::loaded(index * sizeof(RawBrickmap));
}

void GPUStream::update_brickmap(GLuint index, Brickmap& brickmap) {
    auto result = voxels.malloc(brickmap.voxels.size());
    if (!result) return;

    size_t offset = *result;

    auto prev = brickmaps[index];
    voxels.free(prev.voxelPointer);

    RawBrickmap rawBrickmap = {
        .solidMask = brickmap.solidMask,
        .voxelPointer = static_cast<uint32_t>(offset),
        .lodColor = brickmap.lodColor,
    };

    glNamedBufferSubData(
        voxelBuffer,
        offset,
        brickmap.voxels.size(),
        brickmap.voxels.data()
    );

    glNamedBufferSubData(
        brickmapBuffer,
        index * sizeof(RawBrickmap),
        sizeof(RawBrickmap),
        (void*)&rawBrickmap
    );
}

// TODO: Account for grid coord offsets
void GPUStream::delete_brickmap(GLuint index) {
    auto brickmap = brickmaps[index];
    voxels.free(brickmap.voxelPointer);
    deallocate(index); 
    brickGrid[gridReference[index]] = BrickmapPointer::unloaded(0);
}

void GPUStream::upload_brickgrid() {
    glNamedBufferSubData(
        brickGridBuffer,
        0,
        sizeof(BrickGrid),
        brickGrid.data()
    );
}

void GPUStream::update_grid(const glm::ivec3 &newZeroCoord) {
    // TODO: Move implementation from World class
}

void GPUStream::update() {
    // TODO: Check feedback buffer and issue requests
    upload_brickgrid();
}
