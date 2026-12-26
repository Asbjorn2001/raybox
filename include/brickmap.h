#pragma once

#include "common.h"
#include "grid.h"
#include "utils.h"

struct RawBrickmap;

struct Brickmap {
    using VoxelGrid = Grid<Voxel, VOXEL2BRICK>;

    const static size_t VOLUME = VOXEL2BRICK * VOXEL2BRICK * VOXEL2BRICK;
    const static size_t BITSET_SIZE = Bitset<VOLUME>::BITSET_SIZE;

    Bitset<VOLUME> solidMask;
    std::vector<Voxel> voxels;
    uint32_t lodColor; // Level of Detail color

    Brickmap() = default;

    template<size_t N>
    Brickmap(BoxSlice<Voxel, N> voxels) {
        glm::ivec3 color;
        int numVoxels = 0;
        for (const auto& [coord, voxel] : enumerate3d(voxels)) {
            if (voxel.value != 0) {
                set(coord, voxel);
                // uint32_t c = materials[voxel.value].color;
                // color.r += c >> 24 & 0xFF;
                // color.g += c >> 16 & 0xFF;
                // color.b += c >> 8 & 0xFF;
                ++numVoxels;
            }
        }
        // TODO: Impl LOD color here
        // color /= numVoxels;
        // lodColor = (color.r << 24) | (color.g << 16) | (color.b << 8) | 0xFF; 
        lodColor = 0xFF0000FF;
    }
    
    Voxel get(const glm::ivec3& localCoord) const;
    void set(const glm::ivec3& localCoord, Voxel voxel);
    Voxel remove(const glm::ivec3& localCoord);
    bool has_geometry() const;
};

Brickmap preprocess(const Brickmap& brickmap);
void print(const Brickmap& brickmap);

struct RawBrickmap {
    Bitset<Brickmap::VOLUME> solidMask;
    uint32_t voxelPointer;
    uint32_t lodColor;
};

struct BrickPointer {
    uint32_t bits = 0; // Defaults to unloaded with no geometry

    // Makes a brickpointer with no geometry, but with the loaded bit set
    static BrickPointer empty() {
        return BrickPointer(0x2);
    }

    // Makes an unloaded brickpointer with an LOD color and geometry bit set
    static BrickPointer unloaded(uint32_t lod_color) {
        return BrickPointer((lod_color << 8) | 0x1); 
    }

    // Makes an loaded brickpointer with a pointer to a brickmap and geometry bit set
    static BrickPointer loaded(uint32_t pointer) {
        return BrickPointer((pointer << 8) | 0x3);
    }

    uint32_t pointer() {
        return bits >> 8;
    }

    uint32_t lod_color() {
        return bits >> 8;
    }

    uint8_t flags() {
        return uint8_t(bits & 0xFF);
    }

    bool has_geometry() {
        return bits & 0x1;
    }

    bool is_loaded() {
        return bits & 0x2;
    }

    friend std::ostream& operator<<(std::ostream& os, BrickPointer brickPointer) {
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


