#include <cstring>
#include <gpustream.h>
#include <ranges>

GPUStream::GPUStream() : voxelPointers(std::make_unique<size_t[]>(MAX_BRICKMAPS)) {
    // Create voxel buffer
    glCreateBuffers(1, &voxelBuffer);
    glNamedBufferStorage(
        voxelBuffer,
        voxelAllocator.capacity,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, voxelBuffer);

    // Create brickmap buffer
    glCreateBuffers(1, &brickmapBuffer);
    glNamedBufferStorage(
        brickmapBuffer,
        brickmapAllocator.capacity,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, brickmapBuffer);

    // Create brickgrid buffer
    glCreateBuffers(1, &brickGridBuffer);
    glNamedBufferStorage(
        brickGridBuffer,
        BrickGrid::size * chunkAllocator.numSlots,
        nullptr,
        GL_DYNAMIC_STORAGE_BIT
    );
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, brickGridBuffer);

    // Create chunk grid buffer
    glCreateBuffers(1, &chunkGridBuffer);
    glNamedBufferStorage(
        chunkGridBuffer,
        ChunkGrid::size,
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
    auto chunkResult = chunkAllocator.malloc();
    if (!chunkResult) {
        // TODO: Handle full chunk pool
        throw std::runtime_error("Chunk pool full");
    }

    size_t chunkIndex = *chunkResult;

    BrickGrid brickGrid{};
    auto slice = chunk.brickGrid.flat_slice();
    for (const auto [i, brickmap] : std::views::enumerate(slice)) {
        if (brickmap.has_geometry())
            brickGrid[i] = BrickPointer::loaded(upload_brickmap(preprocess(brickmap)));
        else
            brickGrid[i] = BrickPointer::empty();
    }

    // Upload brick grid of brick pointers
    glNamedBufferSubData(
        brickGridBuffer,
         BrickGrid::size * chunkIndex,
        BrickGrid::size,
        brickGrid.data()
    );

    return chunkIndex;
}

void GPUStream::delete_chunk(ChunkPointer ptr) {
    auto chunkIndex = ptr.index();

    std::vector<BrickPointer> brickPtrs(BrickGrid::volume);
    glGetNamedBufferSubData(
        brickGridBuffer,
        BrickGrid::size * chunkIndex,
        BrickGrid::size,
        brickPtrs.data()
    );

    chunkAllocator.free(chunkIndex);
    for (auto ptr : brickPtrs) { 
        if (ptr.is_loaded() && ptr.has_geometry())
            delete_brickmap(ptr); 
    }
}

GLuint GPUStream::upload_brickmap(const Brickmap& brickmap) {
    auto voxelResult = voxelAllocator.malloc(brickmap.voxels.size());
    if (!voxelResult) {
        // TODO: Handle full voxel pool
        throw std::runtime_error("Voxel pool full");
    }

    size_t voxelIndex = *voxelResult;

    auto brickmapResult = brickmapAllocator.malloc();
    if (!brickmapResult) {
        // TODO: Handle full brickmap pool (free voxel pointer)
        throw std::runtime_error("Brickmap pool full");
    }

    size_t brickmapIndex = *brickmapResult;

    // Save the voxel offset for deletion
    voxelPointers[brickmapIndex] = voxelIndex;

    glNamedBufferSubData(
        voxelBuffer,
        voxelIndex * sizeof(Voxel),
        brickmap.voxels.size(),
        brickmap.voxels.data()
    );

    glNamedBufferSubData(
        brickmapBuffer,
        brickmapIndex * sizeof(RawBrickmap),
        Brickmap::Bitset::size,
        brickmap.solidMask.data()
    );

    uint32_t metaData[2] = {static_cast<uint32_t>(voxelIndex), brickmap.lodColor};
    glNamedBufferSubData(
        brickmapBuffer,
        brickmapIndex * sizeof(RawBrickmap) + sizeof(RawBrickmap::solidMask),
        2 * sizeof(uint32_t),
        (void*)&metaData
    );

    return brickmapIndex;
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
        ChunkGrid::size,
        chunkGrid.data()
    );
}

void GPUStream::upload_chunk_pointer(ChunkPointer ptr, size_t index) {
     glNamedBufferSubData(
         chunkGridBuffer,
         sizeof(ChunkPointer) * index,
         sizeof(ChunkPointer),
         &ptr
     );
}
