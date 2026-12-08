#include "common.h"
#include "chunk.h"


// World generation procedure:
// Check player position. Did it move into a new quadrant?
// If yes, update the chunk grid accordingly (consider cache optimization?)
// Update and upload brickGrid indices according to new world center position, potentially loading in new chunks.
// Generate and upload brickMaps according to GPU requests.
// Execute rendering concurrently.
struct World {
    ChunkPool chunks;
    // The world coord that defines the bottom, left, near point in the grid
    glm::ivec3 zeroCoord; 
    glm::ivec3 chunkGridOffset;
    glm::ivec3 brickGridOffset;

    // The chunk that this brick coordinate resides in
    glm::ivec3 brick2chunk(glm::ivec3 brickCoord) {
        return brickCoord / CHUNK_DIM;
    }

    // From chunk space to brick space
    glm::ivec3 chunk2brick(glm::ivec3 chunkCoord) {
        return chunkCoord * CHUNK_DIM;
    }

    // The brick that this voxel coordinate resides in
    glm::ivec3 voxel2brick(glm::ivec3 voxelCoord) {
        return brickGridOffset + voxelCoord / BRICKMAP_DIM;
    }

    // From brick space to voxel space
    glm::ivec3 brick2voxel(glm::ivec3 brickCoord) {
        return (brickCoord - brickGridOffset) * BRICKMAP_DIM;
    }

    // The chunk that this voxel coordinate resides in
    glm::ivec3 voxel2chunk(glm::ivec3 voxelCoord) {
        return chunkGridOffset + voxelCoord / VOXELS_PER_CHUNK_DIM;
    }

    // From chunk space to voxel space
    glm::ivec3 chunk2voxel(glm::ivec3 chunkCoord) {
        return (chunkCoord - chunkGridOffset) * VOXELS_PER_CHUNK_DIM;
    }

    // From local voxel coordinate to world voxel coordinate
    glm::ivec3 voxel2world(glm::ivec3 voxelCoord) {
        return zeroCoord + voxelCoord;
    }

    // From world voxel coordinate to local voxel coordinate. 
    glm::ivec3 world2voxel(glm::ivec3 worldCoord) {
        return worldCoord - zeroCoord;
    }

    // Updates the grid center by updating the local zero coord
    // using the formula: z = D * (floor((w + D/2) / D) - WD / 2)
    // where D is the number of voxel on a chunk axis, and WD is the number of chunks on the world axis.
    void set_grid_center(glm::ivec3 worldCenter) {
        auto zeroChunkCoord = voxel2chunk(
            worldCenter + VOXELS_PER_CHUNK_DIM / 2
        ) - glm::ivec3(CHUNK_GRID_DIM / 2);

        auto newZeroCoord = chunk2voxel(zeroChunkCoord);
        if (newZeroCoord != zeroCoord) {
            auto diff = newZeroCoord - zeroCoord;
            auto axisToRemove = 
            zeroCoord = newZeroCoord;
        }

        chunkGridOffset = zeroChunkCoord % CHUNK_GRID_DIM;
        brickGridOffset = chunkGridOffset * CHUNK_DIM;
    }

    bool add_voxel(glm::ivec3 worldCoord, Voxel voxel) {
        auto voxelCoord = world2voxel(worldCoord); 
        auto chunkCoord = voxel2chunk(voxelCoord);
        auto localCoord = voxelCoord - chunkCoord * VOXELS_PER_CHUNK_DIM;

        auto& chunk = chunks.get(chunkCoord);
        chunk->voxels[localCoord] = voxel;

        return true;
    }

    bool remove_voxel(glm::ivec3 worldCoord) {
        auto voxelCoord = world2voxel(worldCoord); 
        auto chunkCoord = voxel2chunk(voxelCoord);
        auto localCoord = voxelCoord - chunkCoord * VOXELS_PER_CHUNK_DIM;

        auto& chunk = chunks.get(chunkCoord);
        chunk->voxels[localCoord] = Voxel(0);
        
        return true;
    }

    Voxel get_voxel(glm::ivec3 worldCoord) {
        auto voxelCoord = world2voxel(worldCoord); 
        auto chunkCoord = voxel2chunk(voxelCoord);
        auto localCoord = voxelCoord - chunkCoord * VOXELS_PER_CHUNK_DIM;

        auto& chunk = chunks.get(chunkCoord);
        return chunk->voxels[localCoord];
    }

    void fetch_chunk(glm::ivec3 chunkCoord) {}
    void updateChunkGrid();
};
