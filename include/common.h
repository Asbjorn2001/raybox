#pragma once

// TODO: Reorganize/refactor this file
// TODO: Cleanup header files

#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/vec4.hpp>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <sys/types.h>
#include <vector>
#include <unordered_map>
#include <string>
#include <list>
#include <iostream>
#include <queue>
#include <fstream>
#include <sstream>
#include <memory>
#include <algorithm>
#include <ranges>
#include <cmath>
#include <cassert>
#include "glad/glad.h"

// Number of brick maps per chunk per axis
constexpr int BRICK2CHUNK = 4; 

// Number of chunks per axis
constexpr int CHUNK2WORLD = 32; 

// Number of voxels per brick map per axis
constexpr int VOXEL2BRICK = 8;

// Number of brick map per axis
constexpr int BRICK2WORLD = CHUNK2WORLD * BRICK2CHUNK;

// Number of voxels per chunk per axis
constexpr int VOXEL2CHUNK = BRICK2CHUNK * VOXEL2BRICK;

// Number of voxels per axis
constexpr int VOXEL2WORLD = BRICK2WORLD * VOXEL2BRICK;

#define VOXEL_TYPES(X) \
    /* name                 r   g   b   a   reflect  shine */ \
    X(AIR,                  0,  0,  0, 255, 0.0f,    0.0f) \
    X(GRASS,               15, 87, 25, 255, 0.0f,    0.0f) \
    X(DIRT,                64, 30,  8, 255, 0.0f,    0.0f) \
    X(STONE,              130,130,130, 255, 0.0f,    0.0f) \
    X(SNOW,               240,240,240, 255, 0.0f,    0.0f) \
    X(OAK_WOOD,           120, 81, 49, 255, 0.0f,    0.0f) \
    X(OAK_LEAVES,          42,173, 59, 255, 0.0f,    0.0f) \
    X(SPRUCE_WOOD,         59, 43, 30, 255, 0.0f,    0.0f) \
    X(SPRUCE_LEAVES,      20,  64, 26, 255, 0.0f,    0.0f) \
    X(WATER,              14, 139,235, 255, 0.3f,    0.0f) \
    X(ICE,                171,234,237, 255, 0.7f,    0.0f) \

enum Voxel : uint8_t {
#define X(name, ...) name,
    VOXEL_TYPES(X)
#undef X
    VOXEL_COUNT
};


constexpr uint32_t from_rgba(uint8_t r, uint8_t g, uint8_t b, uint32_t a = 255) {
    return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
}

constexpr glm::ivec4 unpack32(uint32_t n) {
    return {
        (n >> 24) & 0xFF,
        (n >> 16) & 0xFF,
        (n >> 8)  & 0xFF,
         n        & 0xFF,
    };
}

struct Material {
    uint32_t color;
    float reflectivity;
    float shininess;
};

inline constexpr std::array<Material, 256> materials = [] {
    std::array<Material, 256> m{}; // unknown IDs default to AIR/zero
#define X(name, r,g,b,a,refl,shine) \
    m[static_cast<uint8_t>(name)] = Material{from_rgba(r,g,b,a), refl, shine};
    VOXEL_TYPES(X)
#undef X
    return m;
}();

inline constexpr const Material& material_of(uint8_t v) {
    return materials[v]; // v is always < 256
}
