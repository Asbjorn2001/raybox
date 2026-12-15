#pragma once

#include "common.h"
#include "grid.h"
#include <bitset>

struct Brickmap {
    using VoxelGrid = Grid<Voxel, VOXEL2BRICK>;
    const static size_t N = VOXEL2BRICK * VOXEL2BRICK * VOXEL2BRICK;

    std::bitset<N> solidMask;
    std::vector<Voxel> voxels;
    glm::vec3 lodColor; // Level of Detail color

    Brickmap() = default;

    template<size_t N>
    Brickmap(GridSlice<Voxel, N> voxels) {
        for (const auto& [pos, voxel] : enumerate3d(voxels)) {
            if (voxel.value != 0) {
                add(pos, voxel);
            }
        }
    }
    
    Voxel get(const glm::ivec3& localCoord);
    void set(const glm::ivec3& localCoord, Voxel voxel);
    Voxel remove(const glm::ivec3& localCoord);
    bool has_gemoetry();

    friend Brickmap preprocess(const Brickmap& brickmap);

    private:
    size_t pos2idx(size_t bitPos) const;
};



struct BrickmapPointer {
    uint32_t bits;

    static BrickmapPointer empty() {
        return BrickmapPointer(0);
    }

    static BrickmapPointer unloaded(uint32_t lod_color) {
        return BrickmapPointer((lod_color << 8) | 0x1); 
    }

    static BrickmapPointer loaded(uint32_t pointer) {
        return BrickmapPointer((pointer << 8) | 0x3);
    }

    uint32_t pointer() {
        return bits >> 8;
    }

    uint32_t lod_color() {
        return pointer(); 
    }

    uint8_t flags() {
        return uint8_t(bits & 0xFF);
    }

    bool has_gemoetry() {
        return bits & 0x1;
    }

    bool is_loaded() {
        return bits & 0x2;
    }

};
