#pragma once

#include <common.h>
#include <voxel.h>
#include <grid.h>

struct Brickmap {
    using VoxelGrid = VoxelGrid3D<Voxel, VOXEL2BRICK>;

    static constexpr size_t volume = VoxelGrid::volume;

    using Bitset = utils::Bitset<volume>;

    Bitset solidMask;
    std::vector<Voxel> voxels;
    uint32_t lodColor{0}; // Level of Detail color

    Brickmap() = default;

    template<typename G>
        requires std::same_as<typename G::value_type, Voxel> &&
                 std::same_as<typename G::Coord, VoxelCoord3D>
    Brickmap(const BoxSlice<G>& voxels) {
        for (const auto& [local, voxel] : enumerate3d(voxels)) {
            if (voxel) {
                set(local, voxel);
            }
        }
    }
    
    Voxel get(const VoxelCoord3D& localCoord) const;
    void set(const VoxelCoord3D& localCoord, Voxel voxel);
    Voxel remove(const VoxelCoord3D& localCoord);
    bool has_geometry() const;

    friend void preprocess(Brickmap& brickmap);
};


