#pragma once

#include <common.h>

namespace utils {

std::string file2string(const std::string filePath); 

inline constexpr glm::ivec4 unpack32(uint32_t n) {
    return {
        (n >> 24) & 0xFF,
        (n >> 16) & 0xFF,
        (n >> 8)  & 0xFF,
         n        & 0xFF,
    };
}

/// Inclusive bounds check
inline constexpr bool in_bounds(glm::ivec2 v, glm::ivec2 l, glm::ivec2 h) {
    return glm::all(glm::greaterThanEqual(v, l)) &&
           glm::all(glm::lessThanEqual(v, h));
}

/// Inclusive bounds check
inline constexpr bool in_bounds(glm::ivec3 v, glm::ivec3 l, glm::ivec3 h) {
    return glm::all(glm::greaterThanEqual(v, l)) &&
           glm::all(glm::lessThanEqual(v, h));
}

inline constexpr int floor_div(int a, int b) {
    return (a >= 0) ? (a / b) : -(( -a + b - 1) / b); // floor(a/b)
}

// inline constexpr size_t coord2index2d(const glm::ivec2& coord, unsigned int dim) {
//     return coord.y + coord.x * dim;
// }
//
// template<size_t N>
// inline constexpr size_t coord2index2d(const glm::ivec2& coord) {
//     return coord2index2d(coord, N);
// }
//
// // Coord to index in 2 and 3 dimensions
// inline constexpr size_t coord2index3d(const glm::ivec3& coord, unsigned int dim) {
//     return coord.z + dim * (coord.y + dim * coord.x);
// }
//
// template<size_t N>
// inline constexpr size_t coord2index3d(const glm::ivec3& coord) {
//     return coord2index3d(coord, N);
// }
//
// Index to coord in 2 and 3 dimensions
inline constexpr glm::ivec2 index2coord2d(size_t index, unsigned int dim) {
    return {
        index / dim,
        index % dim,
    };
}

template<size_t N>
inline constexpr glm::ivec2 index2coord2d(size_t index) {
    return index2coord2d(index, N);
}

inline constexpr glm::ivec3 index2coord3d(size_t index, unsigned int dim) {
    return {
        index / (dim * dim),
        (index / dim) % dim,
        index % dim,
    };
}

template<size_t N>
inline constexpr glm::ivec3 index2coord3d(size_t index) {
    return index2coord3d(index, N);
}

// Coordinate conversions in 2d
// template<int N>
// constexpr glm::ivec2 inner_coord(const glm::ivec2& coord) {
//     auto inner = coord % N;
//     inner.x = inner.x < 0 ? N + inner.x : inner.x;
//     inner.y = inner.y < 0 ? N + inner.y : inner.y;
//     return inner;
// }

inline constexpr glm::ivec2 floor_div(const glm::ivec2& coord, int scalar) {
    return {
        floor_div(coord.x, scalar),
        floor_div(coord.y, scalar),
    };
}

inline constexpr glm::ivec3 floor_div(const glm::ivec3& coord, int scalar) {
    return {
        floor_div(coord.x, scalar),
        floor_div(coord.y, scalar),
        floor_div(coord.z, scalar)
    };
}

// template<int N>
// constexpr glm::ivec2 lower_coord(const glm::ivec2& coord) {
//     return N * coord;
// }
//
// // Coordinate conversions in 3d
// template<int N>
// constexpr glm::ivec3 inner_coord(const glm::ivec3& coord) {
//     auto inner = coord % N;
//     inner.x = inner.x < 0 ? N + inner.x : inner.x;
//     inner.y = inner.y < 0 ? N + inner.y : inner.y;
//     inner.z = inner.z < 0 ? N + inner.z : inner.z;
//     return inner;
// }
//
// template<int N>
// constexpr glm::ivec3 upper_coord(const glm::ivec3& coord) {
//     return {
//         floor_div(coord.x, N),
//         floor_div(coord.y, N),
//         floor_div(coord.z, N),
//     };
// }
//
// template<int N>
// constexpr glm::ivec3 lower_coord(const glm::ivec3& coord) {
//     return coord * N;
// }

// Hash functions for ivec2 and ivec3
struct IVec2Hash {
    size_t operator()(const glm::ivec2& v) const noexcept {
        return static_cast<size_t>(v.x * 73856093) ^ static_cast<size_t>(v.y * 19349663);
    }
};

struct IVec3Hash {
    size_t operator()(const glm::ivec3& v) const noexcept {
        return static_cast<size_t>(v.x * 73856093) ^ static_cast<size_t>(v.y * 19349663) ^ static_cast<size_t>(v.z * 83492791);
    }
};

// Useful concepts
template<typename T>
concept Streamable = requires(std::ostream& os, const T& value) {
    { os << value } -> std::same_as<std::ostream&>;
};

// Heap allocated bitset for compact bit packing
template<size_t N>
struct Bitset {
    const static size_t WORD_COUNT = (N + 31) / 32;
    const static size_t SIZE = WORD_COUNT * sizeof(uint32_t);

    std::unique_ptr<uint32_t[]> words;

    Bitset() : words(std::make_unique<uint32_t[]>(WORD_COUNT)) {}
    
    // Deep copy constructor
    Bitset(const Bitset& other) : words(std::make_unique<uint32_t[]>(WORD_COUNT)) {
        std::copy_n(other.words.get(), WORD_COUNT, words.get());
    }

    // Deep copy assignment
    Bitset& operator=(const Bitset& other) {
        if (this == &other)
            return *this;

        std::copy_n(other.words.get(), WORD_COUNT, words.get());

        return *this;
    }

    bool test(size_t bitPos) const {
        assert(bitPos < N);
        return (words[bitPos / 32] & (1u << (bitPos % 32))) != 0;
    }

    void set(size_t bitPos) {
        assert(bitPos < N);
        words[bitPos / 32] |= (1u << (bitPos % 32));
    }

    void reset(size_t bitPos) {
        assert(bitPos < N);
        words[bitPos / 32] &= ~(1u << (bitPos % 32)); 
    }

    bool any() const {
        for (int i = 0; i < WORD_COUNT; ++i) {
            uint32_t word = words[i];
            if (word != 0) return true;
        }
        return false;
    }

    size_t count() const {
        size_t count = 0;
        for (int i = 0; i < WORD_COUNT; ++i) {
            uint32_t word = words[i];
            count += std::popcount(word);
        }
        return count;
    }

    // Returns the number of bits set to 1 that comes before the given bit position
    size_t count2pos(size_t bitPos) const {
        assert(bitPos < N);
        size_t count = 0;

        const size_t fullWords = bitPos / 32;
        const size_t remainingBits = bitPos % 32;

        // Count complete words.
        for (size_t i = 0; i < fullWords; ++i) {
            count += std::popcount(words[i]);
        }

        // Count remaining bits in the partial word.
        if (remainingBits > 0 && fullWords < WORD_COUNT) {
            uint32_t mask = (1u << remainingBits) - 1u;
            count += std::popcount(words[fullWords] & mask);
        }

        return count;
    }

    uint32_t* data() const noexcept {
        return words.get();
    }
};

};
