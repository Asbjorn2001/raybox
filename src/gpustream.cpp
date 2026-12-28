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
        flags.SIZE,
        flags.data(),
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, requestFlagsBuffer);

    // Create material buffer
    glCreateBuffers(1, &materialBuffer);
    glNamedBufferStorage(
        materialBuffer,
        sizeof(materials),
        &materials,
        0
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, materialBuffer);
} 

std::vector<glm::ivec3> GPUStream::fetch_feedback() {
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
        std::ranges::views::transform([](const uint32_t& i) { return BrickGrid::index2coord(i); }) | 
        std::ranges::to<std::vector>();
}

void GPUStream::upload_request_flags(const Bitset<BrickGrid::VOLUME>& flags) {
    glNamedBufferSubData(
        requestFlagsBuffer,
        0,
        flags.SIZE,
        flags.data()
    );
}

// TODO: Make a function that constructs the raw brickmap without copying solidmask
GLuint GPUStream::upload_brickmap(const Brickmap& brickmap) {
    auto voxelResult = voxelAllocator.malloc(brickmap.voxels.size());
    if (!voxelResult) {
        // TODO: Handle full voxel pool
        throw std::runtime_error("Voxel pool full");
    }

    size_t voxelOffset = *voxelResult;

    auto brickmapResult = brickmapAllocator.malloc();
    if (!brickmapResult) {
        // TODO: Handle full brickmap pool (free voxel pointer)
        throw std::runtime_error("Brickmap pool full");
    }

    size_t brickmapOffset = *brickmapResult;

    // RawBrickmap rawBrickmap = {
    //     .solidMask = brickmap.solidMask,
    //     .voxelPointer = static_cast<uint32_t>(voxelOffset),
    //     .lodColor = brickmap.lodColor,
    // };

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
        Brickmap::Bitset::SIZE,
        brickmap.solidMask.data()
    );

    uint32_t metaData[2] = {static_cast<uint32_t>(voxelOffset), brickmap.lodColor};
    glNamedBufferSubData(
        brickmapBuffer,
        brickmapOffset * sizeof(RawBrickmap) + Brickmap::Bitset::SIZE,
        2 * sizeof(uint32_t),
        (void*)&metaData
    );

    return brickmapOffset;
}

void GPUStream::delete_brickmap(GLuint pointer) {
    size_t voxelPointer = voxelPointers[pointer];
    voxelAllocator.free(voxelPointer);
    brickmapAllocator.free(pointer);
}

void GPUStream::upload_brickgrid(const BrickGrid& brickGrid) {
    glNamedBufferSubData(
        brickGridBuffer,
        0,
        BrickGrid::SIZE,
        brickGrid.data()
    );
}

void GPUStream::upload_brick_pointer(BrickPointer pointer, size_t index) {
     glNamedBufferSubData(
         brickGridBuffer,
         index * sizeof(BrickPointer),
         sizeof(BrickPointer),
         &pointer
     );
}
