#include <cstring>
#include <gpustream.h>
#include <ranges>

GPUStream::GPUStream() : voxelPointers(std::make_unique<size_t[]>(MAX_BRICKMAPS)) {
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
        BrickGrid::SIZE,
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
    
    // Create request flags buffer
    glCreateBuffers(1, &requestFlagsBuffer);
    Bitset<BrickGrid::VOLUME> flags{};
    glNamedBufferStorage(
        requestFlagsBuffer,
        sizeof(flags),
        flags.data(),
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, requestFlagsBuffer);
} 

std::vector<glm::ivec3> GPUStream::fetch_feedback() {
    // Wait for GPU to finish writing
    // glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT | GL_SHADER_STORAGE_BUFFER);
    
    // Read feedback 
    uint32_t count;
    glGetNamedBufferSubData(
        feedbackBuffer,
        0,
        sizeof(uint32_t),
        &count
    );

    count = std::min<uint32_t>(count, MAX_FEEDBACK);

    std::vector<uint32_t> brickIndices(count);
    if (count > 0) {
        glGetNamedBufferSubData(
            feedbackBuffer,
            sizeof(uint32_t),
            count * sizeof(uint32_t),
            brickIndices.data()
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

    return brickIndices | 
        std::ranges::views::transform([](const uint32_t& i) { return index2coord<BRICK2WORLD>(i); }) | 
        std::ranges::to<std::vector>();
}

void GPUStream::reset_request_flags() {
    // Wait for GPU to be in sync
    // glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT | GL_SHADER_STORAGE_BUFFER);

    Bitset<BrickGrid::VOLUME> flags{};
    glNamedBufferSubData(
        requestFlagsBuffer,
        0,
        sizeof(flags),
        flags.data()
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
    // glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT | GL_SHADER_STORAGE_BUFFER);

    glNamedBufferSubData(
        brickGridBuffer,
        0,
        BrickGrid::SIZE,
        brickGrid.data()
    );
}
