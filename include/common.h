#pragma once

#include <glm/common.hpp>
#include <glm/vec4.hpp>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <memory>
#include <sys/types.h>
#include <unordered_map>
#include <algorithm>
#include <ranges>
#include <string>
#include <vector>
#include <list>
#include <iostream>
#include <cassert>
#include "glad/glad.h"
#include "utils.h"

struct Voxel {
    Voxel(uint8_t v = 0) : value(v) {}
    uint8_t value;
};

// Number of brick maps per chunk per axis
constexpr int CHUNK_DIM = 4; 

// Number of chunks per axis
constexpr int CHUNK_GRID_DIM = 8; 

// Number of voxels per brick map per axis
constexpr int BRICKMAP_DIM = 8;

// Number of brick map per axis
constexpr int BRICK_GRID_DIM = CHUNK_GRID_DIM * CHUNK_DIM;

// Number of voxels per chunk per axis
constexpr int VOXELS_PER_CHUNK_DIM = CHUNK_DIM * BRICKMAP_DIM;
