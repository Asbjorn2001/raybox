#pragma once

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

enum MaterialType : uint8_t {
    AIR         = 0,
    GRASS       = 1,
    DIRT        = 2,
    STONE       = 3,
};

struct Voxel {
    Voxel(MaterialType m = AIR) : value(m) {}
    uint8_t value = AIR;
};

struct Material {
    uint32_t color;
    float reflectivity;
    float shininess;
};

constexpr uint32_t from_rgba(uint8_t r, uint8_t g, uint8_t b, uint32_t a = 255) {
    return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
}

constexpr Material air{
    .color = from_rgba(0, 0, 0),
    .reflectivity = 0.0,
    .shininess = 0.0,
};

constexpr Material grass{
    .color = from_rgba(0, 255, 0),
    .reflectivity = 0.0,
    .shininess = 0.0,
};

constexpr Material dirt{
    .color = from_rgba(64, 30, 8),
    .reflectivity = 0.0,
    .shininess = 0.0,
};

constexpr Material stone{
    .color = from_rgba(130, 130, 130),
    .reflectivity = 0.0,
    .shininess = 0.0,
};

constexpr Material materials[256] = {
    air,
    grass, 
    dirt,
    stone,
};
