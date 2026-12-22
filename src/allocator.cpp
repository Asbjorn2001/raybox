#include "allocator.h"
#include <bit>

size_t get_largest(BuddyNode* child, size_t halfSize) {
    return child ? child->largest : halfSize;
}

BuddyNode* add_helper(BuddyNode* node, size_t size, size_t minBlockSize) {
    if (!node || node->largest < size) {
        return nullptr;
    }

    size_t halfSize = node->size / 2;

    // Stop splitting if we reached the minimum block size OR halfSize is too small
    if (node->size <= minBlockSize || halfSize < size) {
        if (!node->left && !node->right) {
            node->largest = 0; // Mark leaf as completely occupied!
            return node;
        }
        return nullptr;
    }

    size_t leftFree = get_largest(node->left, halfSize);
    size_t rightFree = get_largest(node->right, halfSize);

    // Pick the child with the SMALLEST sufficient free block (Best-Fit)
    bool goLeft = (leftFree >= size) && (rightFree < size || leftFree <= rightFree);

    BuddyNode* result = nullptr;
    if (goLeft) {
        if (!node->left) {
            node->left = new BuddyNode {
                .pointer = node->pointer,
                .size = halfSize,
                .largest = halfSize
            };
        }
        result = add_helper(node->left, size, minBlockSize);
    } else if (rightFree >= size) {
        if (!node->right) {
            node->right = new BuddyNode {
                .pointer = node->pointer + halfSize,
                .size = halfSize,
                .largest = halfSize
            };
        }
        result = add_helper(node->right, size, minBlockSize);
    }

    // Update this parent's largest free block after child allocation
    if (result) {
        node->largest = std::max(
            get_largest(node->left, halfSize),
            get_largest(node->right, halfSize)
        );
    }

    return result;
}

BuddyNode* add(BuddyNode*& root, size_t size, size_t minBlockSize, size_t maxBlockSize) {
    assert(std::has_single_bit(minBlockSize) && std::has_single_bit(maxBlockSize));

    if (size > maxBlockSize) return nullptr;

    if (!root) {
        root = new BuddyNode {
            .pointer = 0,
            .size = maxBlockSize,
            .largest = maxBlockSize,
        };
    }

    return add_helper(root, size, minBlockSize);
}

bool remove_helper(BuddyNode* node, size_t pointer) {
    if (!node || pointer < node->pointer || pointer >= node->pointer + node->size)
        return false;

    // Leaf node is allocated, check the pointer
    if (!node->left && !node->right)
        return pointer == node->pointer;

    size_t halfSize = node->size / 2;

    if (pointer < node->pointer + halfSize) {
        if (remove_helper(node->left, pointer)) {
            delete node->left;
            node->left = nullptr;
        }
    } else {
        if (remove_helper(node->right, pointer)) {
            delete node->right;
            node->right = nullptr;
        }
    }

    // Let parent delete node if both children are now gone.
    if (!node->left && !node->right) return true;

    // Otherwise update the largest field
    node->largest = std::max(
        get_largest(node->left, halfSize),
        get_largest(node->right, halfSize)
    );

    return false;
}

BuddyNode* remove(BuddyNode*& root, size_t pointer) {
    if (remove_helper(root, pointer)) {
        delete root;
        root = nullptr;
    } 
    return root;
}
