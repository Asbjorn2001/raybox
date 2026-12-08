#include "common.h"
#include "grid.h"
#include <bitset>

using BrickmapGrid = Grid<Voxel, BRICKMAP_DIM>;

struct Brickmap {
    const static size_t N = BRICKMAP_DIM * BRICKMAP_DIM * BRICKMAP_DIM;

    std::bitset<N> solidMask;
    std::vector<Voxel> voxels;
    glm::vec3 lodColor; // Level of Detail color
    bool isDirty;

    Brickmap() = default;
    Brickmap(const BrickmapGrid& grid); 
    
    bool add(glm::ivec3 localCoord, Voxel voxel);

    bool remove(glm::ivec3 localCoord);

    Voxel get(glm::ivec3 localCoord);

    size_t pos2idx(size_t bitPos);
};

struct BrickPointer {
    uint32_t index;
    bool loaded; 
};
