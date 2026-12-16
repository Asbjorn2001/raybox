#pragma once

#include "common.h"

bool in_bounds(glm::ivec3 v, glm::ivec3 l, glm::ivec3 h);

template<size_t N>
inline size_t coord2index(const glm::ivec3& coord) {
    return coord.x * N * N + coord.y * N + coord.z;
}

struct IVec3Hash {
    size_t operator()(const glm::ivec3& v) const noexcept {
        return static_cast<size_t>(v.x * 73856093) ^ static_cast<size_t>(v.y * 19349663) ^ static_cast<size_t>(v.z * 83492791);
    }
};
