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

struct Voxel {
    Voxel(uint8_t v = 0) : value(v) {}
    uint8_t value;
};

// Number of brick maps per chunk per axis
constexpr int BRICK2CHUNK = 4; 

// Number of chunks per axis
constexpr int CHUNK2WORLD = 16; 

// Number of voxels per brick map per axis
constexpr int VOXEL2BRICK = 8;

// Number of brick map per axis
constexpr int BRICK2WORLD = CHUNK2WORLD * BRICK2CHUNK;

// Number of voxels per chunk per axis
constexpr int VOXEL2CHUNK = BRICK2CHUNK * VOXEL2BRICK;

// Number of voxels per axis
constexpr int VOXEL2WORLD = BRICK2WORLD * VOXEL2BRICK;
