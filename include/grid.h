#pragma once

#include <utils.h>
#include <cstring>
#include <tuple>
#include <utility>
#include <iomanip>

template<typename T, size_t N>
class BoxSlice;

template<typename T, size_t N>
class PlaneSlice;

template<typename G>
class FlatSlice;

/// 3D Grid
template<typename T, size_t N>
class Grid3D {
    using value_type = T;

    private:
    std::unique_ptr<T[]> grid;

    public:
    static const int LENGTH = N; // Length of an axis
    static const int AREA = N * N; // Area of a side
    static const int VOLUME = N * N * N; // Total volume of the grid
    static const int SIZE = VOLUME * sizeof(T); // Size of grid in bytes

    Grid3D() : grid(std::make_unique<T[]>(VOLUME)) {}

    // Deep copy constructor
    Grid3D(const Grid3D& other) : grid(std::make_unique<T[]>(VOLUME)) {
        std::copy_n(other.grid.get(), VOLUME, grid.get());
    }

    // Deep copy assignment
    Grid3D& operator=(const Grid3D& other) {
        if (this == &other)
            return *this;

        std::copy_n(other.grid.get(), VOLUME, grid.get());

        return *this;
    }

    constexpr T* data() const {
        return grid.get();
    }

    static constexpr glm::ivec3 index2coord(size_t index) {
        return index2coord3d<N>(index);
    }

    static constexpr size_t coord2index(glm::ivec3 coord) {
        return coord2index3d<N>(coord);
    }

    /// Converts from a world coordinate to the inner coordinate of this grid type.
    /// Basiaclly asking: "Where would this coordinate be, if it was in a grid of this size".
    static constexpr glm::ivec3 inner(const glm::ivec3& coord) {
        return inner_coord<N>(coord);
    }

    /// Convert a lower level coordinate to a higher level,
    /// essentially expanding the coordinates system.
    static constexpr glm::ivec3 upper(const glm::ivec3& coord) {
        return upper_coord<N>(coord);
    }

    /// Convert a higher level coordinate to the lower level of this grid.
    static constexpr glm::ivec3 lower(const glm::ivec3& coord) {
        return lower_coord<N>(coord);
    }

    // Index using coord
    constexpr T& operator[](const glm::ivec3& coord) noexcept {
        assert(in_bounds(coord, glm::ivec3{0}, glm::ivec3{N - 1}) && "Fixed grid coordinate out of bounds");
        return grid[coord2index(coord)];
    }

    constexpr const T& operator[](const glm::ivec3& coord) const noexcept {
        assert(in_bounds(coord, glm::ivec3{0}, glm::ivec3{N - 1}) && "Fixed grid coordinate out of bounds");
        return grid[coord2index(coord)];
    }

    // Index using flat index
    constexpr T& operator[](const size_t idx) noexcept {
        assert(idx >= 0 && idx < VOLUME);
        return grid[idx];
    }

    constexpr const T& operator[](const size_t idx) const noexcept {
        assert(idx >= 0 && idx < VOLUME);
        return grid[idx];
    }

    constexpr auto box_slice(glm::ivec3 start = glm::ivec3{0}, glm::ivec3 end = glm::ivec3{N}) {
        assert((in_bounds(start, glm::ivec3{0}, glm::ivec3{N}) &&
                in_bounds(end, start, glm::ivec3{N})));
        return BoxSlice<T, N>(*this, start, end);
    }

    constexpr auto flat_slice(size_t start = 0, size_t end = VOLUME) {
        assert(start >= 0 && end <= VOLUME && start <= end);
        return FlatSlice(*this, start, end);
    }

    /// Shifts the grid in the direction of delta, setting out-of-bounds values to default values,
    /// returning all deleted values.
    std::vector<T> shift(const glm::ivec3& d) {
        if (glm::any(glm::greaterThanEqual(glm::abs(d), glm::ivec3(static_cast<int>(N))))) {
            std::vector<T> deleted(grid.get(), grid.get() + VOLUME);
            grid = std::make_unique<T[]>(VOLUME); // fresh default grid
            return deleted;
        }

        auto dst = std::make_unique<T[]>(VOLUME);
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

template<typename T, size_t N>
requires Streamable<T>
void print(const Grid3D<T, N>& grid) {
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

template<typename T, size_t N>
class BoxSlice {
    using G = Grid3D<T, N>;
    using value_type = T;

    private:
    G& grid;
    const glm::ivec3 s;
    const glm::ivec3 e;

    public:
    BoxSlice(G& grid, glm::ivec3 start, glm::ivec3 end) 
        : grid(grid), s(start), e(end) {}

    struct Iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = void;
        using value_type        = T;
        using reference         = T&;  // or also value_type&
        using pointer           = T*;  

        Iterator(G& grid, glm::ivec3 start, glm::ivec3 end, glm::ivec3 coord) :
            grid(&grid), start(start), end(end), c(coord) {}

        reference operator*() const { return (*grid)[c]; }
        pointer operator->() { return &(*grid)[c]; }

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

        glm::ivec3 coord() const { return c - start; }

        private:
        G* grid = nullptr;
        glm::ivec3 c{};
        glm::ivec3 start{};
        glm::ivec3 end{};
    };

    Iterator begin() { return  Iterator {grid, s, e, s}; }
    Iterator end() { return Iterator{ grid, s, e, { e.x, s.y, s.z } }; }
};

template<typename T, size_t N>
class BoxEnumerator {
    using G = BoxSlice<T, N>;
    G slice;

    struct Iterator {
        decltype(std::begin(std::declval<G&>())) iter;

        bool operator!=(const Iterator& other) const {
            return iter != other.iter;
        }

        void operator++() {
            ++iter;
        }

        auto operator*() const {
            return std::tuple<glm::ivec3, T&>{iter.coord(), *iter};
        }
    };

    public:
    explicit BoxEnumerator(const G& slice) : slice(slice) {}

    Iterator begin() { return Iterator{ std::begin(slice) }; }
    Iterator end() { return Iterator{ std::end(slice) }; }
};

template<typename T, size_t N>
BoxEnumerator<T, N> enumerate3d(const BoxSlice<T, N>& slice) {
    return BoxEnumerator<T, N>(slice);
}


/// 2D Grid
template<typename T, size_t N>
class Grid2D {
    using value_type = T;

    private:
    std::unique_ptr<T[]> grid;

    public:
    static const int LENGTH = N; // Length of an axis
    static const int AREA = N * N; // Area of a side
    static const int SIZE = AREA * sizeof(T); // Total size of grid in bytes

    Grid2D() : grid(std::make_unique<T[]>(AREA)) {}

    // Deep copy constructor
    Grid2D(const Grid2D& other) : grid(std::make_unique<T[]>(AREA)) {
        std::copy_n(other.grid.get(), AREA, grid.get());
    }

    // Deep copy assignment
    Grid2D& operator=(const Grid2D& other) {
        if (this == &other)
            return *this;

        std::copy_n(other.grid.get(), AREA, grid.get());

        return *this;
    }

    constexpr T* data() const {
        return grid.get();
    }

    static constexpr glm::ivec2 index2coord(size_t index) {
        return index2coord2d<N>(index);
    }

    static constexpr size_t coord2index(glm::ivec2 coord) {
        return coord2index2d<N>(coord);
    }

    /// Converts from a world coordinate to the inner coordinate of this grid type.
    /// Basiaclly asking: "Where would this coordinate be, if it was in a grid of this size".
    static constexpr glm::ivec2 inner(const glm::ivec2& coord) {
        return inner_coord<N>(coord);
    }

    /// Convert a lower level coordinate to a higher level,
    /// essentially expanding the coordinates system.
    static constexpr glm::ivec2 upper(const glm::ivec2& coord) {
        return upper_coord<N>(coord);
    }

    /// Convert a higher level coordinate to the lower level of this grid.
    static constexpr glm::ivec2 lower(const glm::ivec2& coord) {
        return lower_coord<N>(coord);
    }

    // Index using coord
    constexpr T& operator[](const glm::ivec2& coord) noexcept {
        assert(in_bounds(coord, glm::ivec2{0}, glm::ivec2{N - 1}) && "Fixed grid coordinate out of bounds");
        return grid[coord2index(coord)];
    }

    constexpr const T& operator[](const glm::ivec2& coord) const noexcept {
        assert(in_bounds(coord, glm::ivec2{0}, glm::ivec2{N - 1}) && "Fixed grid coordinate out of bounds");
        return grid[coord2index(coord)];
    }

    // Index using flat index
    constexpr T& operator[](const size_t idx) noexcept {
        assert(idx >= 0 && idx < AREA);
        return grid[idx];
    }

    constexpr const T& operator[](const size_t idx) const noexcept {
        assert(idx >= 0 && idx < AREA);
        return grid[idx];
    }

    constexpr auto plane_slice(glm::ivec2 start = glm::ivec2{0}, glm::ivec2 end = glm::ivec2{N}) {
        assert((in_bounds(start, glm::ivec2{0}, glm::ivec2{N}) &&
                in_bounds(end, start, glm::ivec2{N})));
        return PlaneSlice<T, N>(*this, start, end);
    }

    constexpr auto flat_slice(size_t start = 0, size_t end = AREA) {
        assert(start >= 0 && end <= AREA && start <= end);
        return FlatSlice(*this, start, end);
    }
};

template<typename T, size_t N>
class PlaneSlice {
    using G = Grid2D<T, N>;
    using value_type = T;

    private:
    G& grid;
    const glm::ivec2 s;
    const glm::ivec2 e;

    public:
    PlaneSlice(G& grid, glm::ivec2 start, glm::ivec2 end) 
        : grid(grid), s(start), e(end) {}

    struct Iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = void;
        using value_type        = T;
        using reference         = T&;  // or also value_type&
        using pointer           = T*;  

        Iterator(G& grid, glm::ivec2 start, glm::ivec2 end, glm::ivec2 coord) :
            grid(&grid), start(start), end(end), c(coord) {}

        reference operator*() const { return (*grid)[c]; }
        pointer operator->() { return &(*grid)[c]; }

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

        glm::ivec2 coord() const { return c - start; }

        private:
        G* grid = nullptr;
        glm::ivec2 c{};
        glm::ivec2 start{};
        glm::ivec2 end{};
    };

    Iterator begin() { return  Iterator {grid, s, e, s}; }
    Iterator end() { return Iterator{ grid, s, e, { e.x, s.y } }; }
};

template<typename T, size_t N>
class PlaneEnumerator {
    using G = PlaneSlice<T, N>;
    G slice;

    struct Iterator {
        decltype(std::begin(std::declval<G&>())) iter;

        bool operator!=(const Iterator& other) const {
            return iter != other.iter;
        }

        void operator++() {
            ++iter;
        }

        auto operator*() const {
            return std::tuple<glm::ivec2, T&>{iter.coord(), *iter};
        }
    };

    public:
    explicit PlaneEnumerator(const G& slice) : slice(slice) {}

    Iterator begin() { return Iterator{ std::begin(slice) }; }
    Iterator end() { return Iterator{ std::end(slice) }; }
};

template<typename T, size_t N>
auto enumerate2d(const PlaneSlice<T, N>& slice) {
    return PlaneEnumerator<T, N>(slice);
}

template<typename G>
class FlatSlice {
    using T = std::remove_reference_t<decltype(std::declval<G&>()[size_t{0}])>;

    G& grid;
    size_t s;
    size_t e;

public:
    FlatSlice(G& grid, size_t start, size_t end) 
        : grid(grid), s(start), e(end) {}

    struct Iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = T;
        using reference         = T&;
        using pointer           = T*;

        pointer ptr = nullptr;
        Iterator() = default;
        explicit Iterator(pointer ptr) : ptr(ptr) {}

        reference operator*()  const { return *ptr; }
        pointer   operator->() const { return ptr; }
        Iterator& operator++()    { ++ptr; return *this; }
        Iterator  operator++(int) { auto t = *this; ++(*this); return t; }
        friend bool operator==(const Iterator&, const Iterator&) = default;
    };

    Iterator begin() { return Iterator{ grid.data() + s }; }
    Iterator end()   { return Iterator{ grid.data() + e }; }
};
