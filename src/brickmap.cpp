#include "brickmap.h"

Voxel Brickmap::get(const glm::ivec3& localCoord) {
    assert(in_bounds(localCoord, glm::ivec3{0}, glm::ivec3{VOXEL2BRICK}));

    int position = coord2index<VOXEL2BRICK>(localCoord);

    if (!solidMask.test(position))
        return Voxel(0);

    return voxels[pos2idx(position)];
}

void Brickmap::set(const glm::ivec3& localCoord, Voxel voxel) {
    assert(in_bounds(localCoord, glm::ivec3{0}, glm::ivec3{VOXEL2BRICK}));

    int position = coord2index<VOXEL2BRICK>(localCoord);

    auto idx = pos2idx(position);
    voxels.insert(voxels.begin() + idx, voxel);
    solidMask.set(position);
}

Voxel Brickmap::remove(const glm::ivec3& localCoord) {
    assert(in_bounds(localCoord, glm::ivec3{0}, glm::ivec3{VOXEL2BRICK}));

    int position = coord2index<VOXEL2BRICK>(localCoord);

    if (!solidMask.test(position))
        return Voxel(0);

    auto idx = pos2idx(position);
    Voxel voxel = voxels[idx];
    voxels.erase(voxels.begin() + idx);
    solidMask.reset(position);

    return voxel;
}

bool Brickmap::has_gemoetry() {
    return solidMask.any();
}

size_t Brickmap::pos2idx(size_t bitPos) const {
    return (solidMask << (N - bitPos)).count();
}

Brickmap preprocess(const Brickmap& brickmap) {
    constexpr glm::ivec3 faces[6] = {
        { 1, 0, 0 },
        { -1, 0, 0 },
        { 0, 1, 0 },
        { 0, -1, 0 },
        { 0, 0, 1 },
        { 0, 0, -1 },
    };

    Brickmap processedBrick = brickmap;
    for (int x = 1; x < VOXEL2BRICK - 1; x++) {
        for (int y = 1; y < VOXEL2BRICK - 1; y++) {
            for (int z = 1; z < VOXEL2BRICK - 1; z++) {
                auto coord = glm::ivec3(x, y, z);
                int bitPos = coord2index<VOXEL2BRICK>(coord);
                if (!brickmap.solidMask.test(bitPos)) continue;

                bool shouldRemove = true;
                for (auto& face : faces) {
                    if (!brickmap.solidMask.test(coord2index<VOXEL2BRICK>(coord + face))) {
                        shouldRemove = false;
                        break;
                    }
                }

                if (shouldRemove)
                    processedBrick.remove(coord);
            }
        }
    }

    return processedBrick;
}
