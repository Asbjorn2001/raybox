#pragma once

#include <common.h>
#include <coord.h>

#define VOXEL_TYPES(X) \
    /* name                 r   g   b   a   reflect  shine  texture*/ \
    X(AIR,                  0,  0,  0, 255, 0.0f,    0.0f,  0.0f) \
    X(GRASS,               23,105, 30, 255, 0.0f,    0.0f,  0.2f) \
    X(DIRT,                64, 30,  8, 255, 0.0f,    0.0f,  0.25f) \
    X(STONE,              130,130,130, 255, 0.0f,    0.0f,  0.15f) \
    X(SNOW,               240,240,240, 255, 0.0f,    0.0f,  0.1f) \
    X(OAK_WOOD,           120, 81, 49, 255, 0.0f,    0.0f,  0.15f) \
    X(OAK_LEAVES,          42,173, 59, 255, 0.0f,    0.0f,  0.2f) \
    X(SPRUCE_WOOD,         59, 43, 30, 255, 0.0f,    0.0f,  0.15f) \
    X(SPRUCE_LEAVES,      20,  64, 26, 255, 0.0f,    0.0f,  0.2f) \
    X(WATER,              14, 139,235, 255, 0.3f,    0.0f,  0.05f) \
    X(ICE,                171,234,237, 255, 0.7f,    0.0f,  0.1f) \

enum Voxel : uint8_t {
#define X(name, ...) name,
    VOXEL_TYPES(X)
#undef X
    VOXEL_COUNT
};

constexpr uint32_t from_rgba(uint8_t r, uint8_t g, uint8_t b, uint32_t a = 255) {
    return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
}

struct Material {
    uint32_t color;
    float reflectivity;
    float shininess;
    float textureVariance;
};

inline constexpr std::array<Material, 256> materials = [] {
    std::array<Material, 256> m{}; // unknown IDs default to AIR/zero
#define X(name, r,g,b,a,refl,shine,texture) \
    m[static_cast<uint8_t>(name)] = Material{from_rgba(r,g,b,a), refl, shine, texture};
    VOXEL_TYPES(X)
#undef X
    return m;
}();

inline constexpr const Material& material_of(uint8_t v) {
    return materials[v]; // v is always < 256
}

constexpr glm::vec3 cubeNormals[6]   = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
constexpr glm::uvec3 uCubeNormals[6] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
constexpr glm::ivec3 iCubeNormals[6] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
