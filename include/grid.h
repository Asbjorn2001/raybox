#include "common.h"
#include "utils.h"
#include <tuple>

template<typename T, size_t N>
class GridSlice;

template<typename T, size_t N>
class Grid {
    private:
        T grid[N][N][N]{};

    public:
        using value_type = T;

        constexpr size_t dim() { return N; }

        constexpr T& operator[](const glm::ivec3& coord) noexcept {
            assert(in_bounds(coord) && "Fixed grid coordinate out of bounds");
            return grid[coord.x][coord.y][coord.z];
        }

        constexpr const T& operator[](const glm::ivec3& coord) const noexcept {
            assert(in_bounds(coord) && "Fixed grid coordinate out of bounds");
            return grid[coord.x][coord.y][coord.z];
        }

        constexpr bool in_bounds(const glm::ivec3& coord) const {
            return coord.x >= 0 && static_cast<std::size_t>(coord.x) < N &&
                coord.y >= 0 && static_cast<std::size_t>(coord.y) < N &&
                coord.z >= 0 && static_cast<std::size_t>(coord.z) < N;
        }

        constexpr GridSlice<T, N> slice(glm::ivec3 start = {0, 0, 0}, glm::ivec3 end = {N, N, N}) {
            return GridSlice<T, N>(*this, start, end);
        }
};

template<typename T, size_t N, size_t M>
Grid<T, M> subgrid(const Grid<T, N>& grid, glm::ivec3 startCoord) {
    Grid<T, M> subGrid;
    for (int x = startCoord.x; x < M; x++) {
        for (int y = startCoord.y; y < M; y++) {
            for (int z = startCoord.z; z < M; z++) {
                glm::ivec3 position{x, y, z};
                subGrid[position - startCoord] = grid[position];
            }
        }
    }
    return subGrid;
}

template<typename T, size_t N>
class GridSlice {
    using G = Grid<T, N>;
    using value_type = T;

    private:
    G& grid;
    glm::ivec3 s;
    glm::ivec3 e;
    
    public:
    GridSlice(G& grid, glm::ivec3 start, glm::ivec3 end) 
        : grid(grid), s(start), e(end) {
            assert((in_bounds(start, glm::ivec3{0, 0, 0}, glm::ivec3{N, N, N}) &&
                    in_bounds(end, start, glm::ivec3{N, N, N})) &&
                    "Invalid start and end coords for grid slice");
        }

    struct Iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = void;
        using value_type        = T;
        using reference         = T&;  // or also value_type&
        using pointer           = T*;  

        Iterator(G& grid, glm::ivec3 start, glm::ivec3 end, glm::ivec3 coord) :
            grid(grid), start(start), end(end), coord(coord) {}

        reference operator*() const { return grid[coord]; }
        pointer operator->() { return &grid[coord]; }

        // Prefix increment
        Iterator& operator++() { 
            coord.z++;
            if (coord.z >=  end.z) {
                coord.z = start.z;
                coord.y++;
                if (coord.y >= end.y) {
                    coord.y = start.y;
                    coord.x++;
                }
            }
            return *this; 
        }  

        // Postfix increment
        Iterator operator++(int) { Iterator tmp = *this; ++(*this); return tmp; }

        friend bool operator== (const Iterator& a, const Iterator& b) { return a.coord == b.coord; };
        friend bool operator!= (const Iterator& a, const Iterator& b) { return a.coord != b.coord; };

        glm::ivec3 local_coord() const { return coord - start; }

        private:
        G& grid;
        glm::ivec3 coord;
        glm::ivec3 start;
        glm::ivec3 end;
    };

    Iterator begin() { return  Iterator {grid, s, e, s}; }
    Iterator end() { return Iterator{ grid, s, e, { e.x, s.y, s.z } }; }
};

template<typename T, size_t N>
class GridEnumerator {
    using G = GridSlice<T, N>;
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
            return std::tuple<glm::ivec3, T&>{iter.local_coord(), *iter};
        }
    };

    public:
    explicit GridEnumerator(G& slice) : slice(slice) {}

    Iterator begin() { return Iterator{ std::begin(slice) }; }
    Iterator end() { return Iterator{ std::end(slice) }; }
};

template<typename T, size_t N>
auto enumerate3d(GridSlice<T, N> slice) {
    return GridEnumerator(slice);
}
