#include <cstring>
#include <gpustream.h>
#include <ranges>

GPUStream::GPUStream() : voxelPointers(std::make_unique<size_t[]>(MAX_BRICKMAPS)) {
    // Create voxel buffer
    glCreateBuffers(1, &voxelBuffer);
    glNamedBufferStorage(
        voxelBuffer,
        voxelAllocator.TOTAL_SIZE,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, voxelBuffer);

    // Create brickmap buffer
    glCreateBuffers(1, &brickmapBuffer);
    glNamedBufferStorage(
        brickmapBuffer,
        brickmapAllocator.TOTAL_SIZE,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, brickmapBuffer);

    // Create brickgrid buffer
    glCreateBuffers(1, &brickGridBuffer);
    glNamedBufferStorage(
        brickGridBuffer,
        BrickGrid::size,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, brickGridBuffer);

    glCreateBuffers(1, &chunkGridBuffer);
    glNamedBufferStorage(
        chunkGridBuffer,
        BrickGrid::size,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, chunkGridBuffer);


    // Create feedback buffer
    glCreateBuffers(1, &feedbackBuffer);
    glNamedBufferStorage(
        feedbackBuffer,
        sizeof(FeedbackBuffer),
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, feedbackBuffer);
    
    // Create request flags buffer
    glCreateBuffers(1, &requestFlagsBuffer);
    RequestFlags flags{};
    glNamedBufferStorage(
        requestFlagsBuffer,
        flags.size,
        flags.data(),
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, requestFlagsBuffer);

    // Create material buffer
    glCreateBuffers(1, &materialBuffer);
    glNamedBufferStorage(
        materialBuffer,
        sizeof(materials),
        &materials,
        0
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, materialBuffer);
} 

std::vector<ChunkCoord3D> GPUStream::fetch_feedback() {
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

    return indices | 
        std::ranges::views::transform([](const uint32_t& i) { return ChunkGrid::index2coord(i); }) | 
        std::ranges::to<std::vector>();
}

void GPUStream::upload_request_flags(const RequestFlags& flags) {
    glNamedBufferSubData(
        requestFlagsBuffer,
        0,
        flags.size,
        flags.data()
    );
}

GLuint GPUStream::upload_chunk(const Chunk& chunk) {
    BrickGrid brickPtrGrid{};
    auto slice = chunk.brickGrid.flat_slice();
    for (const auto [i, brickmap] : std::views::enumerate(slice)) {
        if (brickmap.has_geometry())
            brickPtrGrid[i] = BrickPointer::loaded(upload_brickmap(preprocess(brickmap)));
        else
            brickPtrGrid[i] = BrickPointer::empty();
    }

    auto chunkResult = chunkAllocator.malloc();
    if (!chunkResult) {
        throw std::runtime_error("Chunk pool full");
    }

    size_t chunkOffset = *chunkResult;

    glNamedBufferSubData(
        chunkGridBuffer,
        chunkOffset * BrickGrid::size,
        BrickGrid::size,
        &brickPtrGrid
    );

    return chunkOffset;
}

void GPUStream::delete_chunk(ChunkPointer ptr) {
    chunkAllocator.free(ptr.index());
}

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

    // Save the voxel offset for deletion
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
        Brickmap::Bitset::size,
        brickmap.solidMask.data()
    );

    uint32_t metaData[2] = {static_cast<uint32_t>(voxelOffset), brickmap.lodColor};
    glNamedBufferSubData(
        brickmapBuffer,
        brickmapOffset * sizeof(RawBrickmap) + sizeof(RawBrickmap::solidMask),
        2 * sizeof(uint32_t),
        (void*)&metaData
    );

    return brickmapOffset;
}

void GPUStream::delete_brickmap(BrickPointer ptr) {
    auto index = ptr.index();
    size_t voxelPointer = voxelPointers[index];
    voxelAllocator.free(voxelPointer);
    brickmapAllocator.free(index);
}

void GPUStream::upload_chunkgrid(const ChunkGrid& chunkGrid) {
    glNamedBufferSubData(
        chunkGridBuffer,
        0,
        BrickGrid::size,
        chunkGrid.data()
    );
}

void GPUStream::upload_chunk_pointer(ChunkPointer ptr, size_t index) {
     glNamedBufferSubData(
         chunkGridBuffer,
         index * sizeof(ChunkPointer),
         sizeof(ChunkPointer),
         &ptr
     );
}
