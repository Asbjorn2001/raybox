#pragma once

#include <chunk.h>
#include <common.h>
#include <allocator.h>
#include <glad/glad.h>

constexpr int MAX_BRICKMAPS = MAX_CHUNKS * BRICK2CHUNK * BRICK2CHUNK * BRICK2CHUNK / 2;
constexpr size_t MAX_SETS = MAX_BRICKMAPS / 4;
constexpr size_t MIN_BLOCK_SIZE = VOXEL2BRICK;
constexpr size_t MAX_BLOCK_SIZE = VOXEL2BRICK * VOXEL2BRICK * VOXEL2BRICK;
constexpr size_t MAX_FEEDBACK = 128;

template<typename Derived>
struct Pointer {
    uint32_t bits = 0; // Defaults to unloaded with no geometry

    static Derived from_bits(uint32_t bits) {
        Derived d;
        d.bits = bits;
        return d;
    }

    // Makes a pointer with no geometry, but with the loaded bit set
    static Derived empty() { return from_bits(0x2); }

    // Makes an unloaded pointer with an LOD color and geometry bit set
    static Derived unloaded(uint32_t lod_color) { return from_bits((lod_color << 8) | 0x1); }

    // Makes a pointer loaded and and geometry bit set
    static Derived loaded(uint32_t pointer) { return from_bits((pointer << 8) | 0x3); }

    uint32_t index() const { return bits >> 8; }
    uint32_t lod_color() const { return bits >> 8; }
    uint8_t flags() const { return uint8_t(bits & 0xFF); }
    bool has_geometry() const { return bits & 0x1; }
    bool is_loaded() const { return bits & 0x2; }

    friend std::ostream& operator<<(std::ostream& os, Pointer brickPointer) {
        bool hasGeometry = brickPointer.has_geometry();
        bool isLoaded = brickPointer.is_loaded();
        if (isLoaded && hasGeometry) {
            return os << "L"; // Loaded and geometry
        } else if (hasGeometry) {
            return os << "U"; // Unloaded with geometry
        } else {
            return os << "E"; // Empty
        }
    }
};

struct BrickPointer : Pointer<BrickPointer> {};
struct ChunkPointer : Pointer<ChunkPointer> {};

// Memory stream procedure
// Check for chunks that must be loaded from disk, and start loading.
// Check for brickmap requests from GPU and forward these.
// Check for brickmaps that have been generated, and ready to be (re)uploaded to GPU.
// Keep BrickGrid (pointers) up to date.
class GPUStream {
    public:
    using ChunkGrid = ChunkGrid3D<ChunkPointer, CHUNK2WORLD>;
    using BrickGrid = BrickGrid3D<BrickPointer, BRICK2CHUNK>;
    using RequestFlags = utils::Bitset<ChunkGrid::volume>;

    struct RawBrickmap {
        uint32_t solidMask[Brickmap::Bitset::wordCount];
        uint32_t voxelPointer;
        uint32_t lodColor;
    };

    struct FeedbackBuffer {
        uint32_t count;
        uint32_t indices[MAX_FEEDBACK];
    };

    private:
    GLuint voxelBuffer;
    GLuint brickmapBuffer;
    GLuint brickGridBuffer;
    GLuint chunkGridBuffer;
    GLuint feedbackBuffer;
    GLuint requestFlagsBuffer;
    GLuint materialBuffer;

    // GPU allocators
    FixedBlockAllocator<sizeof(RawBrickmap), MAX_BRICKMAPS> brickmapAllocator;
    FixedBlockAllocator<BrickGrid::size, MAX_CHUNKS> chunkAllocator;
    SetAllocator<MAX_SETS, MIN_BLOCK_SIZE, MAX_BLOCK_SIZE> voxelAllocator;

    // Maps brickmaps to their respective voxel pointers for deletion;
    std::unique_ptr<size_t[]> voxelPointers;

    public:
    GPUStream(); 

    GLuint upload_chunk(const Chunk& chunk);
    void delete_chunk(ChunkPointer ptr);
    // void update_chunk(Pointer ptr, const Chunk& newChunk);

    GLuint upload_brickmap(const Brickmap& brickmap);
    void delete_brickmap(BrickPointer ptr);

    void upload_chunkgrid(const ChunkGrid& brickGrid);
    void upload_chunk_pointer(ChunkPointer ptr, size_t index);
    void upload_request_flags(const RequestFlags& flags);

    std::vector<ChunkCoord3D> fetch_feedback();

};
