#pragma once

#include <common.h>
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
    static constexpr size_t minBit = std::bit_width(MinBlockSize - 1);
    static constexpr size_t maxBit = std::bit_width(MaxBlockSize - 1);
    static constexpr size_t maxDepth = maxBit - minBit + 1;
    static constexpr size_t capacity = Sets * MaxBlockSize;

    SetAllocator() : sets(std::make_unique<BuddyNode*[]>(Sets)) {
        for (int setIdx = 0; setIdx < Sets; setIdx++) {
            sets[setIdx] = nullptr;
            largestTable[maxDepth - 1].insert(setIdx);
        }
        availableMask |= uint64_t(1) << (maxDepth - 1);
    }

    std::optional<size_t> malloc(size_t size) {
        if (size == 0 || size > MaxBlockSize)
            return std::nullopt;

        size_t target = std::max(size, MinBlockSize);
        size_t idx = std::bit_width(target - 1) - minBit;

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
            largestTable[maxDepth].insert(setIdx);
        } else {
            size_t newIdx = std::countr_zero(set->largest) - minBit;
            largestTable[newIdx].insert(setIdx);
            availableMask |= (uint64_t(1) << newIdx);
        }

        return setIdx * MaxBlockSize + node->pointer;
    }

    void free(size_t pointer) {
        if (pointer >= capacity)
            return;

        size_t setIdx = pointer / MaxBlockSize;
        auto& set = sets[setIdx];
        if (!set) return;
        size_t idx = set->largest ? std::countr_zero(set->largest) - minBit : maxDepth;

        size_t setBase = setIdx * MaxBlockSize;
        remove(set, pointer - setBase);
        size_t newIdx = set ? std::countr_zero(set->largest) - minBit : maxDepth - 1;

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
        for (int i = 0; i < Sets; ++i) {
            auto set = sets[i];
            size_t blockSize = set != nullptr ? set->largest : MaxBlockSize;
            std::cout << std::format("Largest block of set ({}): {}\n", i, blockSize);
        }

        i = 0;
        for (auto entry : largestTable) {
            size_t blockSize = i == maxDepth ? 0 : 1 << (i + minBit);
            std::cout << std::format("({}) Sets with largest block of ({}): ", i, blockSize);
            for (auto setIdx : entry) {
                std::cout << setIdx << ", ";
            }
            std::cout << "\n";
            i++;
        }
    }

    private:
    std::unique_ptr<BuddyNode*[]> sets;
    std::unordered_set<size_t> largestTable[maxDepth + 1];
    uint64_t availableMask{0};
};

template<size_t BlockSize, size_t N>
class FixedBlockAllocator {
    public:
    static constexpr size_t numSlots = N;
    static constexpr size_t blockSize = BlockSize;
    static constexpr size_t capacity = N * BlockSize;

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
