#pragma once

#include "common.h"

/* template <typename T>
class Enumerator {
    T& iterable;

    struct Iterator {
        size_t index;
        decltype(std::begin(std::declval<T&>())) iter;

        bool operator!=(const Iterator& other) const {
            return iter != other.iter;
        }

        void operator++() {
            ++index;
            ++iter;
        }

        auto operator*() const {
            return std::tie(index, *iter);
        }
    };

public:
    explicit Enumerator(T& iterable) : iterable(iterable) {}

    Iterator begin() { return {0, std::begin(iterable)}; }
    Iterator end()   { return {0, std::end(iterable)}; }
};

template <typename T>
auto enumerate(T& iterable) {
    return Enumerator<T>(iterable);
} */

bool in_bounds(glm::ivec3 v, glm::ivec3 l, glm::ivec3 h);

template <typename R, typename T>
concept range_of = std::ranges::range<R> && 
                   std::same_as<std::ranges::range_value_t<R>, T>;
