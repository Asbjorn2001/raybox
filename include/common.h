#pragma once

#include <glm/common.hpp>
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

constexpr Material air{
    .color = 0,
    .reflectivity = 0.0,
    .shininess = 0.0,
};

constexpr Material grass{
    .color = 0x00FF00FF,
    .reflectivity = 0.0,
    .shininess = 0.0,
};

constexpr Material dirt{
    .color = 0xA52A2AFF,
    .reflectivity = 0.0,
    .shininess = 0.0,
};

constexpr Material stone{
    .color = 0x888888FF,
    .reflectivity = 0.0,
    .shininess = 0.0,
};

constexpr Material materials[256] = {
    air,
    grass, 
    dirt,
    stone,
};
