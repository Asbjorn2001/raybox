#include "brickmap.h"

Voxel Brickmap::get(const glm::ivec3& localCoord) const {
    assert(in_bounds(localCoord, glm::ivec3{0}, glm::ivec3{VOXEL2BRICK - 1}));

    int position = VoxelGrid::coord2index(localCoord);

    if (!solidMask.test(position))
        return Voxel(AIR);

    return voxels[solidMask.count2pos(position)];
}

void Brickmap::set(const glm::ivec3& localCoord, Voxel voxel) {
    assert(in_bounds(localCoord, glm::ivec3{0}, glm::ivec3{VOXEL2BRICK - 1}));

    int position = VoxelGrid::coord2index(localCoord);

    auto idx = solidMask.count2pos(position);
    voxels.insert(voxels.begin() + idx, voxel);
    solidMask.set(position);
}

Voxel Brickmap::remove(const glm::ivec3& localCoord) {
    assert(in_bounds(localCoord, glm::ivec3{0}, glm::ivec3{VOXEL2BRICK - 1}));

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

    constexpr glm::ivec3 faces[6] = {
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
                auto coord = glm::ivec3(x, y, z);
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
    newBrickmap.lodColor = material_of(maxIdx).color;

    return newBrickmap;
}

void print(const Brickmap& brickmap) {
    int count = 0;
    for (auto word : brickmap.solidMask.bits) {
        for (int i = 0; i < 32; i++) {
            size_t index = count * 32 + i;
            auto coord = Brickmap::VoxelGrid::index2coord(index);

            if (coord.z == 0) std::cout << "\n";

            if (brickmap.solidMask.test(index))
                std::cout << "1";
            else 
                std::cout << "0";

        }
        count++;
    }
}
