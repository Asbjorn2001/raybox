#include <cstring>
#include <gpustream.h>

GPUStream::GPUStream() {
    // Create brickmap buffer
    glCreateBuffers(1, &brickmapBuffer);
    glNamedBufferStorage(
        brickmapBuffer,
        brickmapAllocator.TOTAL_SIZE,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, brickmapBuffer);

    // Create brickgrid buffer
    glCreateBuffers(1, &brickGridBuffer);
    glNamedBufferStorage(
        brickGridBuffer,
        sizeof(BrickGrid),
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, brickGridBuffer);

    // Create voxel buffer
    glCreateBuffers(1, &voxelBuffer);
    glNamedBufferStorage(
        voxelBuffer,
        voxelAllocator.TOTAL_SIZE,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, voxelBuffer);

    // Create feedback buffer
    glCreateBuffers(1, &feedbackBuffer);
    glNamedBufferStorage(
        feedbackBuffer,
        sizeof(FeedbackBuffer),
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, feedbackBuffer);
} 

void GPUStream::process_feedback() {
    // Wait for GPU to finish writing
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    
    // Read feedback 
    uint32_t count;
    glGetNamedBufferSubData(
            feedbackBuffer,
            0,
            sizeof(uint32_t),
            &count
            );

    count = std::min<uint32_t>(count, MAX_FEEDBACK);

    std::vector<uint32_t> indices(count);
    if (count > 0) {
        glGetNamedBufferSubData(
            feedbackBuffer,
            sizeof(uint32_t),
            count * sizeof(uint32_t),
            indices.data()
        );
    } 

    // Reset count
    uint32_t zero = 0;
    glNamedBufferSubData(
        feedbackBuffer,
        0,
        sizeof(uint32_t),
        &zero
    );

    // Erase duplicates
    std::sort(indices.begin(), indices.end());

    indices.erase(
        std::unique(indices.begin(), indices.end()),
        indices.end()
    );
}

GLuint GPUStream::upload_brickmap(Brickmap& brickmap) {
    auto voxelResult = voxelAllocator.malloc(brickmap.voxels.size());
    if (!voxelResult) {
        // TODO: Handle full voxel pool
        throw std::runtime_error("Voxel pool full");
    }

    size_t voxelOffset = *voxelResult;

    auto brickmapResult = brickmapAllocator.malloc();
    if (!brickmapResult) {
        // TODO: Handle full brickmap pool
        throw std::runtime_error("Brickmap pool full");
    }

    size_t brickmapOffset = *brickmapResult;

    RawBrickmap rawBrickmap = {
        .solidMask = brickmap.solidMask,
        .voxelPointer = static_cast<uint32_t>(voxelOffset),
        .lodColor = brickmap.lodColor,
    };

    voxelPointers[brickmapOffset] = voxelOffset;

    glNamedBufferSubData(
        voxelBuffer,
        voxelOffset * sizeof(Voxel),
        brickmap.voxels.size(),
        brickmap.voxels.data()
    );

    glNamedBufferSubData(
        brickmapBuffer,
        brickmapOffset * sizeof(RawBrickmap),
        sizeof(RawBrickmap),
        (void*)&rawBrickmap
    );

    return brickmapOffset;
}

void GPUStream::delete_brickmap(GLuint brickmapPointer) {
    size_t voxelPointer = voxelPointers[brickmapPointer];
    voxelAllocator.free(voxelPointer);
    brickmapAllocator.free(brickmapPointer);
}

void GPUStream::upload_brickgrid(BrickGrid& brickGrid) {
    glNamedBufferSubData(
        brickGridBuffer,
        0,
        sizeof(BrickGrid),
        brickGrid.data()
    );
}
