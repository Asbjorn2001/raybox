#pragma once

#include <utils.h>

template<size_t Units>
class Coord3D {
private:
    glm::ivec3 coord;

public:
    using value_type = int;
    static constexpr size_t units = Units;

    constexpr Coord3D() = default;

    constexpr explicit Coord3D(glm::ivec3 v) : coord(std::move(v)) {}

    constexpr Coord3D(int x, int y, int z) : coord(x, y, z) {}
    constexpr Coord3D(int scalar) : coord(scalar) {}

    // Access
    constexpr inline int& x() { return coord.x; }
    constexpr inline int& y() { return coord.y; }
    constexpr inline int& z() { return coord.z; }

    constexpr inline int x() const { return coord.x; }
    constexpr inline int y() const { return coord.y; }
    constexpr inline int z() const { return coord.z; }

    int& operator[](size_t i) { return coord[i]; }
    int operator[](size_t i) const { return coord[i]; }

    const glm::ivec3& ivec3() const { return coord; }
    glm::ivec3& ivec3() { return coord; }

    // Same-unit arithmetic
    Coord3D operator+(const Coord3D& rhs) const {
        return Coord3D(coord + rhs.coord);
    }

    Coord3D operator-(const Coord3D& rhs) const {
        return Coord3D(coord - rhs.coord);
    }

    Coord3D operator*(int scalar) const {
        return Coord3D(coord * scalar);
    }

    Coord3D operator/(int scalar) const {
        return Coord3D(coord / scalar);
    }

    Coord3D& operator+=(const Coord3D& rhs) {
        coord += rhs.coord;
        return *this;
    }

    Coord3D& operator-=(const Coord3D& rhs) {
        coord -= rhs.coord;
        return *this;
    }

    bool operator==(const Coord3D&) const = default;

    // Local coordinate within the containing cell
    template<typename OtherCoord>
        requires (OtherCoord::units % units == 0)
    inline Coord3D offset_in() const noexcept {
        constexpr int Scale = OtherCoord::units / units;
        glm::ivec3 inner = coord % Scale;
        return OtherCoord(
            inner.x < 0 ? Scale + inner.x : inner.x,
            inner.y < 0 ? Scale + inner.y : inner.y,
            inner.z < 0 ? Scale + inner.z : inner.z
        );
    }

    // Coordinate of the containing cell in another grid
    template<typename OtherCoord>
        requires (OtherCoord::units % units == 0)
    inline OtherCoord parent() const noexcept {
        constexpr int Scale = OtherCoord::units / units;
        return OtherCoord(utils::floor_div(coord, Scale));
    }

    // Convert coordinate to another grid's coordinate space
    template<typename OtherCoord>
        requires (units % OtherCoord::units == 0)
    inline OtherCoord as() const noexcept {
        constexpr int Scale = units / OtherCoord::units;
        return OtherCoord(coord * Scale);
    }
};

using VoxelCoord3D = Coord3D<1>;
using BrickCoord3D = Coord3D<VOXEL2BRICK>;
using ChunkCoord3D = Coord3D<VOXEL2CHUNK>;


template<size_t Units>
class Coord2D {
private:
    glm::ivec2 coord;

public:
    using value_type = int;
    static constexpr size_t units = Units;

    Coord2D() = default;

    explicit Coord2D(glm::ivec2 v) : coord(std::move(v)) {}

    Coord2D(int x, int y) : coord(x, y) {}
    Coord2D(int scalar) : coord(scalar) {}

    // Access
    constexpr int& x() { return coord.x; }
    constexpr int& y() { return coord.y; }

    constexpr int x() const { return coord.x; }
    constexpr int y() const { return coord.y; }

    int& operator[](size_t i) { return coord[i]; }
    int operator[](size_t i) const { return coord[i]; }

    const glm::ivec2& ivec2() const { return coord; }
    glm::ivec2& ivec2() { return coord; }

    // Same-unit arithmetic
    Coord2D operator+(const Coord2D& rhs) const {
        return Coord2D(coord + rhs.coord);
    }

    Coord2D operator-(const Coord2D& rhs) const {
        return Coord2D(coord - rhs.coord);
    }

    Coord2D operator*(int scalar) const {
        return Coord2D(coord * scalar);
    }

    Coord2D operator/(int scalar) const {
        return Coord2D(coord / scalar);
    }

    Coord2D& operator+=(const Coord2D& rhs) {
        coord += rhs.coord;
        return *this;
    }

    Coord2D& operator-=(const Coord2D& rhs) {
        coord -= rhs.coord;
        return *this;
    }

    bool operator==(const Coord2D&) const = default;

    // Local coordinate within the containing cell
    template<typename OtherCoord>
        requires (OtherCoord::units % units == 0)
    inline Coord2D offset_in() const {
        constexpr int Scale = OtherCoord::units / units;
        glm::ivec2 inner = coord % Scale;
        return Coord2D(
            inner.x < 0 ? Scale + inner.x : inner.x,
            inner.y < 0 ? Scale + inner.y : inner.y
        );
    }

    // Coordinate of the containing cell in another grid
    template<typename OtherCoord>
        requires (OtherCoord::units % units == 0)
    inline OtherCoord parent() const {
        constexpr int Scale = OtherCoord::units / units;
        return OtherCoord(utils::floor_div(coord, Scale));
    }

    // Convert coordinate to another grid's coordinate space
    template<typename OtherCoord>
        requires (units % OtherCoord::units == 0)
    inline OtherCoord as() const {
        constexpr int Scale = units / OtherCoord::units;
        return OtherCoord(coord * Scale);
    }
};


using VoxelCoord2D = Coord2D<1>;
using BrickCoord2D = Coord2D<VOXEL2BRICK>;
using ChunkCoord2D = Coord2D<VOXEL2CHUNK>;
