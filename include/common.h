#pragma once

#include <glm/common.hpp>
#include <glm/matrix.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <sys/types.h>
#include <cassert>
#include <cmath>
#include <vector>
#include <queue>
#include <list>
#include <unordered_map>
#include <string>
#include <iostream>
#include <fstream>
#include <sstream>
#include <memory>
#include <algorithm>
#include <ranges>

// Number of brick maps per chunk per axis
constexpr int BRICK2CHUNK = 8; 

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
