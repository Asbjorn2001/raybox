#include "brickmap.h"
#include "utils.h"

Brickmap::Brickmap(const BrickmapGrid& grid) {
    // TODO
}

bool Brickmap::add(glm::ivec3 localCoord, Voxel voxel) {
    assert(localCoord.x >= 0 && localCoord.y >= 0 && localCoord.z >= 0);
    assert(localCoord.x < VOXEL2BRICK && localCoord.y < VOXEL2BRICK && localCoord.z < VOXEL2BRICK);

    int position = localCoord.x + localCoord.y * VOXEL2BRICK + localCoord.z * VOXEL2BRICK * VOXEL2BRICK;

    if (solidMask.test(position))
        return false;

    auto idx = pos2idx(position);
    voxels.insert(voxels.begin() + idx, voxel);
    solidMask.set(position);
    isDirty = true;

    return true;
}

bool Brickmap::remove(glm::ivec3 localCoord) {
    assert(localCoord.x >= 0 && localCoord.y >= 0 && localCoord.z >= 0);
    assert(localCoord.x < VOXEL2BRICK && localCoord.y < VOXEL2BRICK && localCoord.z < VOXEL2BRICK);

    int position = localCoord.x + localCoord.y * VOXEL2BRICK + localCoord.z * VOXEL2BRICK * VOXEL2BRICK;

    if (!solidMask.test(position))
        return false;

    auto idx = pos2idx(position);
    voxels.erase(voxels.begin() + idx);
    solidMask.reset(position);
    isDirty = true;

    return true;
}

Voxel Brickmap::get(glm::ivec3 localCoord) {
    assert(localCoord.x >= 0 && localCoord.y >= 0 && localCoord.z >= 0);
    assert(localCoord.x < VOXEL2BRICK && localCoord.y < VOXEL2BRICK && localCoord.z < VOXEL2BRICK);

    int position = localCoord.x + localCoord.y * VOXEL2BRICK + localCoord.z * VOXEL2BRICK * VOXEL2BRICK;

    if (!solidMask.test(position))
        return Voxel(0);

    return voxels[pos2idx(position)];
}

size_t Brickmap::pos2idx(size_t bitPos) {
    return (solidMask << (N - bitPos)).count();
}
