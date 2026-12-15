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

template<size_t Sets, size_t Max, size_t Min>
struct SetAllocator {
    static_assert(Min <= Max);

    static constexpr size_t MAX_DEPTH = Max - Min + 1;
    static constexpr size_t MIN_BLOCK_SIZE = 1 << Min;
    static constexpr size_t MAX_BLOCK_SIZE = 1 << Max;
    static constexpr size_t TOTAL_SIZE = Sets * MAX_BLOCK_SIZE;

    BuddyNode* sets[Sets];
    std::unordered_set<size_t> largestTable[MAX_DEPTH + 1];
    uint64_t availableMask;
    uint8_t* memory;

    SetAllocator(void* memory) {
        this->memory = (uint8_t*)memory;
        for (int setIdx = 0; setIdx < Sets; setIdx++) {
            sets[setIdx] = nullptr;
            this->largestTable[MAX_DEPTH - 1].insert(setIdx);
        }
        availableMask |= uint64_t(1) << (MAX_DEPTH - 1);
    }

    void* malloc(size_t size) {
        if (size == 0 || size > MAX_BLOCK_SIZE)
            return nullptr;

        size_t target = std::max(size, MIN_BLOCK_SIZE);
        size_t idx = std::bit_width(target - 1) - Min;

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
        auto node = add(set, size, MIN_BLOCK_SIZE, MAX_BLOCK_SIZE);
        if (set->largest == 0) {
            largestTable[MAX_DEPTH].insert(setIdx);
        } else {
            size_t newIdx = std::countr_zero(set->largest) - Min;
            largestTable[newIdx].insert(setIdx);
            availableMask |= (uint64_t(1) << newIdx);
        }

        return static_cast<void*>(memory + setIdx * MAX_BLOCK_SIZE + node->pointer);
    }

    bool free(void* pointer) {
        auto addr = reinterpret_cast<std::uintptr_t>(pointer);
        auto base = reinterpret_cast<std::uintptr_t>(memory);

        if (addr < base || addr - base >= TOTAL_SIZE)
            return false;

        size_t iPointer = addr - base;

        size_t setIdx = iPointer / MAX_BLOCK_SIZE;
        auto& set = sets[setIdx];

        if (!set) return false;
        size_t idx = set->largest != 0 ? std::countr_zero(set->largest) - Min : MAX_DEPTH;

        size_t setBase = setIdx * MAX_BLOCK_SIZE;
        remove(set, iPointer - setBase);
        size_t newIdx = set ? std::countr_zero(set->largest) - Min : MAX_DEPTH - 1;

        if (idx != newIdx) {
            largestTable[idx].erase(setIdx);
            if (largestTable[idx].empty()) 
                availableMask &= ~(uint64_t(1) << idx);

            largestTable[newIdx].insert(setIdx);
            availableMask |= (uint64_t(1) << newIdx);
        }

        return true;
    }

    void print() {
        int i = 0;
        for (auto set : sets) {
            size_t blockSize = set != nullptr ? set->largest : MAX_BLOCK_SIZE;
            std::cout << std::format("Largest block ({}): {}\n", i, blockSize);
            i++;
        }

        i = 0;
        for (auto stack : largestTable) {
            std::cout << std::format("Table entry ({}): ", i);
            for (auto setIdx : stack) {
                std::cout << setIdx << ", ";
            }
            std::cout << "\n";
            i++;
        }
    }
};

constexpr auto set_allocator(size_t numSets, size_t minBlockSize, size_t maxBlockSize) {
    assert(maxBlockSize >= minBlockSize);
    assert(std::has_single_bit(minBlockSize) && std::has_single_bit(maxBlockSize));
    return SetAllocator<numSets, maxBlockSize, minBlockSize>()
}
