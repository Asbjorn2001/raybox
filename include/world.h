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

    // Updates the grid center by updating the local zero coord
    // using the formula: z = D * (floor((w + D/2) / D) - WD / 2)
    // where D is the number of voxel on a chunk axis, and WD is the number of chunks on the world axis.
    void set_grid_center(glm::ivec3 worldCenter);

    Voxel& get(glm::ivec3 worldCoord);
    void set(glm::ivec3 worldCoord, Voxel voxel);
    bool remove(glm::ivec3 worldCoord);

    void fetch_chunk(glm::ivec3 chunkCoord);
    void updateChunkGrid();
};
