#pragma once

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/common.hpp>
#include <glm/vec4.hpp>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/hash.hpp>
#include <sys/types.h>
#include <memory>
#include <unordered_map>
#include <algorithm>
#include <ranges>
#include <string>
#include <vector>
#include <list>
#include <iostream>
#include <queue>
#include <cassert>
#include "glad/glad.h"

struct Voxel {
    Voxel(uint8_t v = 0) : value(v) {}
    uint8_t value;
};

// Number of brick maps per chunk per axis
constexpr int BRICK2CHUNK = 4; 

// Number of chunks per axis
constexpr int CHUNK2WORLD = 8; 

// Number of voxels per brick map per axis
constexpr int VOXEL2BRICK = 8;

// Number of brick map per axis
constexpr int BRICK2WORLD = CHUNK2WORLD * BRICK2CHUNK;

// Number of voxels per chunk per axis
constexpr int VOXEL2CHUNK = BRICK2CHUNK * VOXEL2BRICK;

template<size_t N>
inline size_t coord2index(const glm::ivec3& coord) {
    return coord.x * N * N + coord.y * N + coord.z;
}
