#include <brickmap.h>

Voxel Brickmap::get(const VoxelCoord3D& localCoord) const {
    assert(VoxelGrid::in_bounds(localCoord));

    int position = VoxelGrid::coord2index(localCoord);

    if (!solidMask.test(position))
        return Voxel(AIR);

    return voxels[solidMask.count2pos(position)];
}

void Brickmap::set(const VoxelCoord3D& localCoord, Voxel voxel) {
    assert(VoxelGrid::in_bounds(localCoord));

    int position = VoxelGrid::coord2index(localCoord);

    auto idx = solidMask.count2pos(position);
    voxels.insert(voxels.begin() + idx, voxel);
    solidMask.set(position);
}

Voxel Brickmap::remove(const VoxelCoord3D& localCoord) {
    assert(VoxelGrid::in_bounds(localCoord));

    int position = VoxelGrid::coord2index(localCoord);

    if (!solidMask.test(position))
        return Voxel(AIR);

    auto idx = solidMask.count2pos(position);
    Voxel voxel = voxels[idx];
    voxels.erase(voxels.begin() + idx);
    solidMask.reset(position);

    return voxel;
}

bool Brickmap::has_geometry() const {
    return solidMask.any();
}

Brickmap preprocess(const Brickmap& brickmap) {
    if (brickmap.solidMask.count() < 7) // 6 or less voxels cant have occlusions
        return brickmap;

    constexpr VoxelCoord3D faces[6] = {
        { 1, 0, 0 },
        { -1, 0, 0 },
        { 0, 1, 0 },
        { 0, -1, 0 },
        { 0, 0, 1 },
        { 0, 0, -1 },
    };

    // Remove fully occluded voxels
    Brickmap newBrickmap = brickmap;
    for (int x = 1; x < VOXEL2BRICK - 1; x++) {
        for (int y = 1; y < VOXEL2BRICK - 1; y++) {
            for (int z = 1; z < VOXEL2BRICK - 1; z++) {
                auto coord = VoxelCoord3D(x, y, z);
                int bitPos = Brickmap::VoxelGrid::coord2index(coord);
                if (!brickmap.solidMask.test(bitPos)) continue;

                bool shouldRemove = true;
                for (auto& face : faces) {
                    if (!brickmap.solidMask.test(Brickmap::VoxelGrid::coord2index(coord + face))) {
                        shouldRemove = false;
                        break;
                    }
                }

                if (shouldRemove)
                    newBrickmap.remove(coord);
            }
        }
    }

    // Compute LOD color by picking the color of the voxel type with the
    // most instances in the brickmap.
    int counter[Voxel::VOXEL_COUNT]{};
    for (auto voxel : newBrickmap.voxels) {
        ++counter[voxel];
    }
    auto maxIt = std::max_element(std::begin(counter), std::end(counter));
    auto maxIdx = std::distance(std::begin(counter), maxIt);
    newBrickmap.lodColor = maxIdx; // TODO: Replace name "lodColor" with "lodVoxel"

    return newBrickmap;
}
