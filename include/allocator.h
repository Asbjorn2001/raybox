#pragma once

#include "common.h"
#include <bit>
#include <cstdint>
#include <format>
#include <unordered_set>

struct BuddyNode {
    size_t pointer; // Pointer to the block in memory represented by this node
    size_t size; // Size of the memory block pointed to by this node
    size_t largest; // The largest allocatable size in this node
    BuddyNode* left = nullptr;
    BuddyNode* right = nullptr;
};

BuddyNode* add(BuddyNode*& root, size_t size, size_t minBlockSize, size_t maxBlockSize);
BuddyNode* remove(BuddyNode*& root, size_t pointer);

template<size_t Sets, size_t MinBlockSize, size_t MaxBlockSize>
class SetAllocator {
    // Only allow powers of two
    static_assert(std::has_single_bit(MinBlockSize) && std::has_single_bit(MaxBlockSize));
    static_assert(MaxBlockSize >= MinBlockSize);

    public:
    static constexpr size_t MIN_BIT = std::bit_width(MinBlockSize - 1);
    static constexpr size_t MAX_BIT = std::bit_width(MaxBlockSize - 1);
    static constexpr size_t MAX_DEPTH = MAX_BIT - MIN_BIT + 1;
    static constexpr size_t TOTAL_SIZE = Sets * MaxBlockSize;

    SetAllocator() {
        for (int setIdx = 0; setIdx < Sets; setIdx++) {
            sets[setIdx] = nullptr;
            largestTable[MAX_DEPTH - 1].insert(setIdx);
        }
        availableMask |= uint64_t(1) << (MAX_DEPTH - 1);
    }

    std::optional<size_t> malloc(size_t size) {
        if (size == 0 || size > MaxBlockSize)
            return std::nullopt;

        size_t target = std::max(size, MinBlockSize);
        size_t idx = std::bit_width(target - 1) - MIN_BIT;

        uint64_t validMask = availableMask & (~uint64_t(0) << idx);
        if (validMask == 0)
            return std::nullopt;

        size_t bestIdx = std::countr_zero(validMask);

        size_t setIdx = *largestTable[bestIdx].begin();
        largestTable[bestIdx].erase(setIdx);
        if (largestTable[bestIdx].empty()) {
            availableMask &= ~(uint64_t(1) << bestIdx);
        }

        auto& set = sets[setIdx];
        auto node = add(set, size, MinBlockSize, MaxBlockSize);
        if (set->largest == 0) {
            largestTable[MAX_DEPTH].insert(setIdx);
        } else {
            size_t newIdx = std::countr_zero(set->largest) - MIN_BIT;
            largestTable[newIdx].insert(setIdx);
            availableMask |= (uint64_t(1) << newIdx);
        }

        return setIdx * MaxBlockSize + node->pointer;
    }

    void free(size_t pointer) {
        if (pointer >= TOTAL_SIZE)
            return;

        size_t setIdx = pointer / MaxBlockSize;
        auto& set = sets[setIdx];
        if (!set) return;
        size_t idx = set->largest ? std::countr_zero(set->largest) - MIN_BIT : MAX_DEPTH;

        size_t setBase = setIdx * MaxBlockSize;
        remove(set, pointer - setBase);
        size_t newIdx = set ? std::countr_zero(set->largest) - MIN_BIT : MAX_DEPTH - 1;

        if (idx != newIdx) {
            largestTable[idx].erase(setIdx);
            if (largestTable[idx].empty()) 
                availableMask &= ~(uint64_t(1) << idx);

            largestTable[newIdx].insert(setIdx);
            availableMask |= (uint64_t(1) << newIdx);
        }
    }

    void print() {
        int i = 0;
        for (auto set : sets) {
            size_t blockSize = set != nullptr ? set->largest : MaxBlockSize;
            std::cout << std::format("Largest block of set ({}): {}\n", i, blockSize);
            i++;
        }

        i = 0;
        for (auto entry : largestTable) {
            size_t blockSize = i == MAX_DEPTH ? 0 : 1 << (i + MIN_BIT);
            std::cout << std::format("({}) Sets with largest block of ({}): ", i, blockSize);
            for (auto setIdx : entry) {
                std::cout << setIdx << ", ";
            }
            std::cout << "\n";
            i++;
        }
    }

    private:
    BuddyNode* sets[Sets];
    std::unordered_set<size_t> largestTable[MAX_DEPTH + 1];
    uint64_t availableMask{0};
};

template<typename T, size_t N>
class FixedBlockAllocator {
    public:
    static constexpr size_t TOTAL_SIZE = N * sizeof(T);

    FixedBlockAllocator() {
        for (size_t i = 0; i < N; i++) {
            freeSlots.push_back(i);
        }
    }

    std::optional<size_t> malloc() {
        if (freeSlots.empty())
            return std::nullopt;

        auto index = freeSlots.back();
        freeSlots.pop_back();

        return index;
    }

    void free(size_t index) {
        assert(index >= 0 && index < N);
        assert(std::find(freeSlots.begin(), freeSlots.end(), index) == freeSlots.end());
        freeSlots.push_back(index); 
    }

    private:
    std::vector<size_t> freeSlots;
};
