#include <cstring>
#include <gpustream.h>

/* void initialize_memory_node(BuddyNode* node, size_t pointer, size_t size) {
    node->pointer = pointer;
    node->size = size;
    node->largestFreeBlock = size;

    if (size == MIN_BLOCKSIZE) {
        node->left = nullptr;
        node->right = nullptr;
    } else {
        BuddyNode left;
        initialize_memory_node(&left, pointer, size / 2);
        node->left = &left;

        BuddyNode right;
        initialize_memory_node(&right, pointer + size / 2, size / 2);
        node->right = &right;
    }
}

BuddyAllocator::BuddyAllocator(size_t size, uint8_t* memory) : totalSize(size), memory(memory) {
    root = new BuddyNode {
        .pointer = 0,
        .size = size,
        .largestFreeBlock = size,
    };
}

BuddyNode* deallocate(BuddyNode* node, size_t pointer) {
    if (!node || node->pointer + node->size <= pointer)
        return nullptr;

    if (pointer == node->pointer && !node->left && !node->right) {
        return node;
    } else if (pointer < node->pointer + node->size / 2) {
        if (auto left = deallocate(node->left, pointer)) {
            if (left == node->left) {
                node->left = nullptr;
                delete left;
                if (node->right == nullptr) {
                    return node;
                } else {
                    node->largestFreeBlock = node->size / 2;
                    return node->right;
                }
            }
        }
    } else {
        if (auto right = deallocate(node->right, pointer)) {
            if (right == node->right) {
                node->right = nullptr;
                delete right;
                if (node->left == nullptr) {
                    return node;
                } else {
                    node->largestFreeBlock = node->size / 2;
                    return node->left;
                }
            } 
        }
    }

    return nullptr;
}

BuddyNode* allocate(BuddyNode* node, size_t size) {
    if (!node || node->largestFreeBlock <= size) 
        return nullptr;

    if (node->size / 2 <= size)
        return node;

    if (!node->left) {
        node->left = new BuddyNode {
            .pointer = node->pointer,
            .size = node->size / 2,
            .largestFreeBlock = node->size / 2,
        };
    }

    if (auto left = allocate(node->left, size)) {
        if (node->right == nullptr) {
            node->largestFreeBlock = node->size / 2;
        } else {
            node->largestFreeBlock = std::max(node->left->largestFreeBlock, node->right->largestFreeBlock);
        }
        return left;
    }

    if (!node->right) {
        node->right = new BuddyNode {
            .pointer = node->pointer + node->size / 2,
            .size = node->size / 2,
            .largestFreeBlock = node->size / 2,
        };
    }

    if (auto right = allocate(node->right, size)) {
        if (node->left == nullptr) {
            node->largestFreeBlock = node->size / 2;
        } else {
            node->largestFreeBlock = std::max(node->left->largestFreeBlock, node->right->largestFreeBlock);
        }
        return right;
    }

    return nullptr;
}

void* BuddyAllocator::malloc(size_t size) {
    if (auto node = allocate(root, size)) {
        return (void*)memory[node->pointer];
    }
    return nullptr;
}

bool BuddyAllocator::free(size_t pointer) {
    if (deallocate(root, pointer))
        return true;
    return false;
} */

GPUStream::GPUStream(
        Channel<BrickmapRequest>& brickRequestCh,
        Channel<BrickmapResponse>& brickResponseCh
) : brickRequestCh(brickRequestCh), brickResponseCh(brickResponseCh) {
        // TODO: make feedback buffer
        // int size = 256;
        // GLuint feedbackBuffer;
        // GLbitfield readFlags = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        // glCreateBuffers(1, &feedbackBuffer);
        // glNamedBufferStorage(feedbackBuffer, size, nullptr, readFlags);
        // void* feedbackPtr = glMapNamedBufferRange(feedbackBuffer, 0, size, readFlags);

        // Initialize brickmap memory
        for (GLuint i = 0; i < MAX_BRICKMAPS; i++)
            freeSlots.push_back(i);

        glCreateBuffers(1, &brickmapBuffer);

        glNamedBufferStorage(
            brickmapBuffer,
            MAX_BRICKMAPS * Brickmap::N / 8,
            nullptr,
            GL_DYNAMIC_STORAGE_BIT
        );

        glBindBufferBase(
            GL_SHADER_STORAGE_BUFFER,
            0,
            brickmapBuffer
        );
    } 

GLuint GPUStream::allocate() {
    if (freeSlots.empty())
        throw std::runtime_error("Brickmap pool full");

    auto index = freeSlots.back();
    freeSlots.pop_back();

    return index;
}

void GPUStream::deallocate(GLuint index) {
    freeSlots.push_back(index);
}

void GPUStream::upload_brickmap(Brickmap* brickmap, GLuint index) {
    // memoryRoot
    glNamedBufferSubData(
            brickmapBuffer,
            index,
            sizeof(Brickmap::solidMask),
            (void*)&brickmap->solidMask
            );

    auto pointer = voxelAllocator.malloc(brickmap->voxels.size());
    memcpy(pointer, brickmap->voxels.data(), brickmap->voxels.size());
}

