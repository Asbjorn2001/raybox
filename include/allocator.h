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
struct SetAllocator {
    static_assert(MaxBlockSize >= MinBlockSize);
    // Only allow powers of two
    static_assert(std::has_single_bit(MinBlockSize) && std::has_single_bit(MaxBlockSize));

    static constexpr size_t MIN_BIT = std::bit_width(MinBlockSize - 1);
    static constexpr size_t MAX_BIT = std::bit_width(MaxBlockSize - 1);
    static constexpr size_t MAX_DEPTH = MAX_BIT - MIN_BIT + 1;
    static constexpr size_t TOTAL_SIZE = Sets * MaxBlockSize;

    BuddyNode* sets[Sets];
    std::unordered_set<size_t> largestTable[MAX_DEPTH + 1];
    uint64_t availableMask;
    uint8_t* memory;

    SetAllocator() {
        this->memory = reinterpret_cast<uint8_t*>(malloc(TOTAL_SIZE));
        for (int setIdx = 0; setIdx < Sets; setIdx++) {
            sets[setIdx] = nullptr;
            this->largestTable[MAX_DEPTH - 1].insert(setIdx);
        }
        availableMask |= uint64_t(1) << (MAX_DEPTH - 1);
    }

    void* malloc(size_t size) {
        if (size == 0 || size > MaxBlockSize)
            return nullptr;

        size_t target = std::max(size, MinBlockSize);
        size_t idx = std::bit_width(target - 1) - MIN_BIT;

        uint64_t validMask = availableMask & (~uint64_t(0) << idx);
        if (validMask == 0)
            return nullptr;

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

        return static_cast<void*>(memory + setIdx * MaxBlockSize + node->pointer);
    }

    void free(void* pointer) {
        size_t offset = pointer2offset(pointer);
        if (offset < 0)
            return;

        size_t setIdx = offset / MaxBlockSize;
        auto& set = sets[setIdx];
        if (!set) return;
        size_t idx = set->largest ? std::countr_zero(set->largest) - MIN_BIT : MAX_DEPTH;

        size_t setBase = setIdx * MaxBlockSize;
        remove(set, offset - setBase);
        size_t newIdx = set ? std::countr_zero(set->largest) - MIN_BIT : MAX_DEPTH - 1;

        if (idx != newIdx) {
            largestTable[idx].erase(setIdx);
            if (largestTable[idx].empty()) 
                availableMask &= ~(uint64_t(1) << idx);

            largestTable[newIdx].insert(setIdx);
            availableMask |= (uint64_t(1) << newIdx);
        }
    }

    void* offset2pointer(size_t offset) {
        if (offset >= TOTAL_SIZE)
            return nullptr;
        return static_cast<void*>(memory + offset);
    }

    size_t pointer2offset(void* pointer) {
        auto addr = reinterpret_cast<uint8_t*>(pointer);
        auto base = reinterpret_cast<uint8_t*>(memory);

        if (addr < base || addr - base >= TOTAL_SIZE)
            return -1;

        return addr - base;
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
};
