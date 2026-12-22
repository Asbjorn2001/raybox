#pragma once

#include "common.h"

std::string file2string(const std::string filePath); 

/// Inclusive bounds check
inline bool in_bounds(glm::ivec3 v, glm::ivec3 l, glm::ivec3 h) {
    return (v.x >= l.x && v.y >= l.y && v.z >= l.z &&
            v.x <= h.x && v.y <= h.y && v.z <= h.z);
}

template<size_t N>
inline size_t coord2index(const glm::ivec3& coord) {
    return coord.z + N * (coord.y + N * coord.x);
}

template<size_t N>
inline glm::ivec3 index2coord(size_t index) {
    return {
        index / (N * N),
        (index / N) % N,
        index % N,
    };
}

template<typename T>
concept Streamable = requires(std::ostream& os, const T& value) {
    { os << value } -> std::same_as<std::ostream&>;
};

struct IVec3Hash {
    size_t operator()(const glm::ivec3& v) const noexcept {
        return static_cast<size_t>(v.x * 73856093) ^ static_cast<size_t>(v.y * 19349663) ^ static_cast<size_t>(v.z * 83492791);
    }
};

template<size_t N>
struct Bitset {
    const static size_t BITSET_SIZE = (N + 31) / 32;

    uint32_t bits[BITSET_SIZE] = {};

    bool test(size_t bitPos) const {
        assert(bitPos < N);
        return (bits[bitPos / 32] & (1u << (bitPos % 32))) != 0;
    }

    void set(size_t bitPos) {
        assert(bitPos < N);
        bits[bitPos / 32] |= (1u << (bitPos % 32));
    }

    void reset(size_t bitPos) {
        assert(bitPos < N);
        bits[bitPos / 32] &= ~(1u << (bitPos % 32)); 
    }

    bool any() const {
        for (uint32_t word : bits) {
            if (word != 0) return true;
        }
        return false;
    }

    size_t count() const {
        size_t count = 0;
        for (uint32_t word : bits) {
            count += std::popcount(word);
        }
        return count;
    }

    size_t pos2idx(size_t bitPos) const {
        assert(bitPos < N);
        size_t count = 0;

        const size_t fullWords = bitPos / 32;
        const size_t remainingBits = bitPos % 32;

        // Count complete words.
        for (size_t i = 0; i < fullWords; ++i) {
            count += std::popcount(bits[i]);
        }

        // Count remaining bits in the partial word.
        if (remainingBits > 0 && fullWords < BITSET_SIZE) {
            uint32_t mask = (1u << remainingBits) - 1u;
            count += std::popcount(bits[fullWords] & mask);
        }

        return count;
    }

    uint32_t* data() {
        return &bits[0];
    }
};
