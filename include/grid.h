#pragma once

#include <utils.h>
#include <cstring>
#include <tuple>
#include <utility>
#include <iomanip>
#include <coord.h>

template<typename G>
class BoxSlice;

template<typename G>
class PlaneSlice;

template<typename G>
class FlatSlice;

/// 3D Grid
template<typename T, size_t N, size_t Units>
class Grid3D {
    public:
    using value_type = T;
    using Coord = Coord3D<Units>;
    using Slice = BoxSlice<Grid3D<T, N, Units>>;

    private:
    std::unique_ptr<T[]> grid;

    public:
    constexpr static int units = Units; // The units of the coordinates used by this grid
    constexpr static int length = N; // Length of an axis
    constexpr static int area = N * N; // Area of a side
    constexpr static int volume = N * N * N; // Total volume of the grid
    constexpr static int size = volume * sizeof(T); // Size of grid in bytes

    Grid3D() : grid(std::make_unique<T[]>(volume)) {}

    // Deep copy constructor
    Grid3D(const Grid3D& other) : grid(std::make_unique<T[]>(volume)) {
        std::copy_n(other.grid.get(), volume, grid.get());
    }

    // Deep copy assignment
    Grid3D& operator=(const Grid3D& other) {
        if (this == &other)
            return *this;

        std::copy_n(other.grid.get(), volume, grid.get());

        return *this;
    }

    constexpr T* data() const {
        return grid.get();
    }

    static constexpr bool in_bounds(const Coord& coord) {
        return utils::in_bounds(coord.ivec3(), glm::ivec3{0}, glm::ivec3{N - 1});
    }

    static constexpr bool in_bounds(size_t index) {
        return index >= 0 && index < volume;
    }

    static constexpr Coord index2coord(size_t index) {
        return Coord{glm::ivec3{
            index / (N * N),
            (index / N) % N,
            index % N,
        }};
    }

    static constexpr size_t coord2index(const Coord& coord) {
        return coord.z() + N * (coord.y() + (N * coord.x()));
    }

    // Index using coord
    constexpr T& operator[](const Coord& coord) noexcept {
        assert(in_bounds(coord) && "Fixed grid coordinate out of bounds");
        return grid[coord2index(coord)];
    }

    constexpr const T& operator[](const Coord& coord) const noexcept {
        assert(in_bounds(coord) && "Fixed grid coordinate out of bounds");
        return grid[coord2index(coord)];
    }

    // Index using flat index
    constexpr T& operator[](const size_t index) noexcept {
        assert(in_bounds(index));
        return grid[index];
    }

    constexpr const T& operator[](const size_t index) const noexcept {
        assert(in_bounds(index));
        return grid[index];
    }

    constexpr auto box_slice(Coord start = Coord{0}, Coord end = Coord{N}) {
        assert((utils::in_bounds(start.ivec3(), glm::ivec3{0}, glm::ivec3{N}) &&
                utils::in_bounds(end.ivec3(), start.ivec3(), glm::ivec3{N})));
        return BoxSlice(*this, start.ivec3(), end.ivec3());
    }

    constexpr auto box_slice(Coord start = Coord{0}, Coord end = Coord{N}) const {
        assert((utils::in_bounds(start.ivec3(), glm::ivec3{0}, glm::ivec3{N}) &&
                utils::in_bounds(end.ivec3(), start.ivec3(), glm::ivec3{N})));
        return BoxSlice(*this, start.ivec3(), end.ivec3());
    }

    constexpr auto flat_slice(size_t start = 0, size_t end = volume) {
        assert(start >= 0 && end <= volume && start <= end);
        return FlatSlice(this, start, end);
    }

    constexpr auto flat_slice(size_t start = 0, size_t end = volume) const {
        assert(start >= 0 && end <= volume && start <= end);
        return FlatSlice(this, start, end);
    }

    /// Shifts the grid in the direction of delta, setting out-of-bounds values to default values,
    /// returning all deleted values.
    std::vector<T> shift(const glm::ivec3& d) {
        if (glm::any(glm::greaterThanEqual(glm::abs(d), glm::ivec3(static_cast<int>(N))))) {
            std::vector<T> deleted(grid.get(), grid.get() + volume);
            grid = std::make_unique<T[]>(volume); // fresh default grid
            return deleted;
        }

        auto dst = std::make_unique<T[]>(volume);
        std::vector<T> deleted;

        int x0 = std::max(0, -d.x), x1 = std::min(N, N - d.x);
        int y0 = std::max(0, -d.y), y1 = std::min(N, N - d.y);
        int z0 = std::max(0, -d.z), z1 = std::min(N, N - d.z);

        T* src = grid.get();

        for (int x = 0; x < N; ++x) {
            bool xKept = (x >= x0 && x < x1);
            for (int y = 0; y < N; ++y) {
                bool rowKept = xKept && (y >= y0 && y < y1);
                size_t row = (static_cast<size_t>(x) * N + y) * N; // src row base (matches operator[] layout)

                if (rowKept) {
                    // dropped z ends
                    for (int z = 0; z < z0; ++z)
                        deleted.push_back(src[row + z]);
                    for (int z = z1; z < N; ++z)
                        deleted.push_back(src[row + z]);

                    // kept z segment (bulk copy)
                    if (z1 > z0) {
                        size_t dstRow = (static_cast<size_t>(x + d.x) * N + (y + d.y)) * N;
                        std::memcpy(dst.get() + dstRow + (z0 + d.z),
                                src + row + z0,
                                static_cast<size_t>(z1 - z0) * sizeof(T));
                    }
                } else {
                    // whole row dropped
                    for (int z = 0; z < N; ++z)
                        deleted.push_back(src[row + z]);
                }
            }
        }

        grid = std::move(dst);
        return deleted;
    }
};

// Predefine common units
template<typename T, size_t N>
using VoxelGrid3D = Grid3D<T, N, 1>;

template<typename T, size_t N>
using BrickGrid3D = Grid3D<T, N, VOXEL2BRICK>;

template<typename T, size_t N>
using ChunkGrid3D = Grid3D<T, N, VOXEL2CHUNK>;


template<typename T, size_t N, size_t Unit>
requires utils::Streamable<T>
void print(const Grid3D<T, N, Unit>& grid) {
    const int indexWidth = std::to_string(N - 1).size();
    constexpr int cellWidth = 3;

    for (int x = 0; x < N; ++x) {
        std::cout << "\nSlice x = " << x << "\n";

        std::cout << std::setw(indexWidth + 6) << "z ->";

        for (int z = 0; z < N; ++z)
            std::cout << std::setw(cellWidth) << z;

        std::cout << "\n";

        for (int y = 0; y < N; ++y) {
            std::cout << "y = " << std::setw(indexWidth) << y << " |";

            for (int z = 0; z < N; ++z)
                std::cout << std::setw(cellWidth) << grid[{x, y, z}];

            std::cout << "\n";
        }
    }
}

template<typename G>
class BoxSlice {
    public:
    using Coord = typename G::Coord;

    using Ref   = decltype(std::declval<G&>()[std::declval<Coord>()]);
    using Ptr   = std::remove_reference_t<Ref>*;
    using T     = std::remove_cv_t<std::remove_reference_t<Ref>>;

    using value_type = T;

    private:
    G& grid;
    const glm::ivec3 s;
    const glm::ivec3 e;

    public:
    BoxSlice(G& grid, glm::ivec3 start, glm::ivec3 end) 
        : grid(grid), s(std::move(start)), e(std::move(end)) {}

    struct Iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = void;
        using value_type        = T;
        using reference         = Ref;  
        using pointer           = Ptr;  

        Iterator(G& grid, glm::ivec3 start, glm::ivec3 end, glm::ivec3 coord) :
            grid(&grid), start(std::move(start)), end(std::move(end)), c(std::move(coord)) {}

        reference operator*() const { return (*grid)[Coord(c)]; }
        pointer operator->() { return &(*grid)[Coord(c)]; }

        // Prefix increment
        Iterator& operator++() { 
            c.z++;
            if (c.z >= end.z) {
                c.z = start.z;
                c.y++;
                if (c.y >= end.y) {
                    c.y = start.y;
                    c.x++;
                }
            }
            return *this; 
        }  

        // Postfix increment
        Iterator operator++(int) { Iterator tmp = *this; ++(*this); return tmp; }

        friend bool operator== (const Iterator& a, const Iterator& b) { return a.c == b.c; };
        friend bool operator!= (const Iterator& a, const Iterator& b) { return a.c != b.c; };

        Coord coord() const { return Coord(c - start); }

        private:
        G* grid = nullptr;
        glm::ivec3 c{};
        glm::ivec3 start{};
        glm::ivec3 end{};
    };

    Iterator begin() { return  Iterator {grid, s, e, s}; }
    Iterator end() { return Iterator{ grid, s, e, { e.x, s.y, s.z } }; }
};

template<typename G>
class BoxEnumerator {
    using Slice = BoxSlice<G>;
    using Coord = typename Slice::Coord;

    Slice slice;

    struct Iterator {
        using Iter = decltype(std::begin(std::declval<Slice&>()));
        Iter iter;

        bool operator!=(const Iterator& other) const {
            return iter != other.iter;
        }

        void operator++() {
            ++iter;
        }

        auto operator*() const {
            return std::tuple<Coord, decltype(*iter)>{iter.coord(), *iter};
        }
    };

    public:
    explicit BoxEnumerator(Slice slice) : slice(std::move(slice)) {}

    Iterator begin() { return Iterator{ std::begin(slice) }; }
    Iterator end() { return Iterator{ std::end(slice) }; }
};

template<typename G>
auto enumerate3d(BoxSlice<G> slice) {
    return BoxEnumerator(std::move(slice));
}


/// 2D Grid
template<typename T, size_t N, size_t Units>
class Grid2D {
    public:
    using value_type = T;
    using Coord = Coord2D<Units>;
    using Slice = PlaneSlice<Grid2D<T, N, Units>>;

    private:
    std::unique_ptr<T[]> grid;

    public:
    constexpr static int units = Units; // The units of the coordinates used by this grid
    constexpr static int length = N; // Length of an axis
    constexpr static int area = N * N; // Area of a side
    constexpr static int size = area * sizeof(T); // Total size of grid in bytes

    Grid2D() : grid(std::make_unique<T[]>(area)) {}

    // Deep copy constructor
    Grid2D(const Grid2D& other) : grid(std::make_unique<T[]>(area)) {
        std::copy_n(other.grid.get(), area, grid.get());
    }

    // Deep copy assignment
    Grid2D& operator=(const Grid2D& other) {
        if (this == &other)
            return *this;

        std::copy_n(other.grid.get(), area, grid.get());

        return *this;
    }

    constexpr T* data() const {
        return grid.get();
    }

    static constexpr bool in_bounds(const Coord& coord) {
        return utils::in_bounds(coord.ivec2(), glm::ivec2{0}, glm::ivec2{N - 1});
    }

    static constexpr bool in_bounds(size_t index) {
        return index >= 0 && index < area;
    }

    static constexpr Coord index2coord(size_t index) {
        return Coord{glm::ivec2{ index / N, index % N }};
    }

    static constexpr size_t coord2index(const Coord& coord) {
        return coord.y() + N * coord.x();
    }
    // Index using coord
    constexpr T& operator[](const Coord& coord) noexcept {
        assert(in_bounds(coord) && "Fixed grid coordinate out of bounds");
        return grid[coord2index(coord)];
    }

    constexpr const T& operator[](const Coord& coord) const noexcept {
        assert(in_bounds(coord) && "Fixed grid coordinate out of bounds");
        return grid[coord2index(coord)];
    }

    // Index using flat index
    constexpr T& operator[](const size_t index) noexcept {
        assert(in_bounds(index));
        return grid[index];
    }

    constexpr const T& operator[](const size_t index) const noexcept {
        assert(in_bounds(index));
        return grid[index];
    }

    constexpr auto plane_slice(Coord start = Coord{0}, Coord end = Coord{N}) {
        assert((utils::in_bounds(start.ivec2(), glm::ivec2{0}, glm::ivec2{N}) &&
                utils::in_bounds(end.ivec2(), start.ivec2(), glm::ivec2{N})));
        return PlaneSlice(*this, start.ivec2(), end.ivec2());
    }

    constexpr auto plane_slice(Coord start = Coord{0}, Coord end = Coord{N}) const {
        assert((utils::in_bounds(start.ivec2(), glm::ivec2{0}, glm::ivec2{N}) &&
                utils::in_bounds(end.ivec2(), start.ivec2(), glm::ivec2{N})));
        return PlaneSlice(*this, start.ivec2(), end.ivec2());
    }

    constexpr auto flat_slice(size_t start = 0, size_t end = area) {
        assert(start >= 0 && end <= area && start <= end);
        return FlatSlice(*this, start, end);
    }

    constexpr auto flat_slice(size_t start = 0, size_t end = area) const {
        assert(start >= 0 && end <= area && start <= end);
        return FlatSlice(*this, start, end);
    }
};

// Predefine common units
template<typename T, size_t N>
using VoxelGrid2D = Grid2D<T, N, 1>;

template<typename T, size_t N>
using BrickGrid2D = Grid2D<T, N, VOXEL2BRICK>;

template<typename T, size_t N>
using ChunkGrid2D = Grid2D<T, N, VOXEL2CHUNK>;


template<typename G>
class PlaneSlice {
    public:
    using Coord = typename G::Coord;

    using Ref   = decltype(std::declval<G&>()[std::declval<Coord>()]);
    using Ptr   = std::remove_reference_t<Ref>*;
    using T     = std::remove_cv_t<std::remove_reference_t<Ref>>;

    using value_type = T;

    private:
    G& grid;
    const glm::ivec2 s;
    const glm::ivec2 e;

    public:
    PlaneSlice(G& grid, glm::ivec2 start, glm::ivec2 end) 
        : grid(grid), s(std::move(start)), e(std::move(end)) {}

    struct Iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = void;
        using value_type        = T;
        using reference         = Ref;  
        using pointer           = Ptr;  

        Iterator(G& grid, glm::ivec2 start, glm::ivec2 end, glm::ivec2 coord) :
            grid(&grid), start(std::move(start)), end(std::move(end)), c(std::move(coord)) {}

        reference operator*() const { return (*grid)[Coord(c)]; }
        pointer operator->() { return &(*grid)[Coord(c)]; }

        // Prefix increment
        Iterator& operator++() { 
            c.y++;
            if (c.y >= end.y) {
                c.y = start.y;
                c.x++;
            }
            return *this; 
        }  

        // Postfix increment
        Iterator operator++(int) { Iterator tmp = *this; ++(*this); return tmp; }

        friend bool operator== (const Iterator& a, const Iterator& b) { return a.c == b.c; };
        friend bool operator!= (const Iterator& a, const Iterator& b) { return a.c != b.c; };

        Coord coord() const { return Coord(c - start); }

        private:
        G* grid = nullptr;
        glm::ivec2 c{};
        glm::ivec2 start{};
        glm::ivec2 end{};
    };

    Iterator begin() { return  Iterator {grid, s, e, s}; }
    Iterator end() { return Iterator{ grid, s, e, { e.x, s.y } }; }
};

template<typename G>
class PlaneEnumerator {
    using Slice = PlaneSlice<G>;
    using Coord = typename Slice::Coord;

    Slice slice;

    struct Iterator {
        using Iter = decltype(std::begin(std::declval<Slice&>()));
        Iter iter;

        bool operator!=(const Iterator& other) const {
            return iter != other.iter;
        }

        void operator++() {
            ++iter;
        }

        auto operator*() const {
            return std::tuple<Coord, decltype(*iter)>{iter.coord(), *iter};
        }
    };

    public:
    explicit PlaneEnumerator(Slice slice) : slice(std::move(slice)) {}

    Iterator begin() { return Iterator{ std::begin(slice) }; }
    Iterator end() { return Iterator{ std::end(slice) }; }
};

template<typename G>
auto enumerate2d(PlaneSlice<G> slice) {
    return PlaneEnumerator(std::move(slice));
}

template<typename G>
class FlatSlice : public std::ranges::view_interface<FlatSlice<G>> {
    using Ref = decltype(std::declval<G&>()[size_t{0}]); // T& or const T&
    using Ptr = std::remove_reference_t<Ref>*;
    using T   = std::remove_cv_t<std::remove_reference_t<Ref>>;

    G* grid = nullptr;
    size_t s{0};
    size_t e{0};

public:
    FlatSlice(G* grid, size_t start, size_t end) : grid(grid), s(start), e(end) {}

    struct Iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = T;
        using reference         = Ref;
        using pointer           = Ptr;

        pointer ptr = nullptr;
        Iterator() = default;
        explicit Iterator(pointer ptr) : ptr(ptr) {}

        reference operator*()  const { return *ptr; }
        pointer   operator->() const { return ptr; }
        Iterator& operator++()    { ++ptr; return *this; }
        Iterator  operator++(int) { auto t = *this; ++(*this); return t; }
        friend bool operator==(const Iterator&, const Iterator&) = default;
    };

    size_t size() { return e - s; }
    Iterator begin() { return Iterator{ &(*grid)[0] + s }; }
    Iterator end()   { return Iterator{ &(*grid)[0] + e }; }
};
