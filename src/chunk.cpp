#include "chunk.h"

Chunk::Chunk(const glm::ivec3& chunkCoord, VoxelGrid& voxels) : chunkCoord(chunkCoord) {
    for (auto [brickCoord, brickmap] : enumerate3d(brickGrid.slice())) {
        auto base = brickCoord * VOXEL2BRICK;
        brickmap = Brickmap(voxels.slice(base, base + VOXEL2BRICK));
    }
}

Voxel Chunk::get(const glm::ivec3& localCoord) {
    auto brickCoord = Brickmap::VoxelGrid::upper(localCoord);
    auto voxelCoord = Brickmap::VoxelGrid::inner(localCoord);
    auto brickmap = brickGrid[brickCoord];
    return brickmap.get(voxelCoord);
}

void Chunk::set(const glm::ivec3& localCoord, Voxel voxel) {
    auto brickCoord = Brickmap::VoxelGrid::upper(localCoord);
    auto voxelCoord = Brickmap::VoxelGrid::inner(localCoord);
    auto brickmap = brickGrid[brickCoord];
    brickmap.set(voxelCoord, voxel);
}

Voxel Chunk::remove(const glm::ivec3& localCoord) {
    auto brickCoord = Brickmap::VoxelGrid::upper(localCoord);
    auto voxelCoord = Brickmap::VoxelGrid::inner(localCoord);
    auto brickmap = brickGrid[brickCoord];
    return brickmap.remove(voxelCoord);
}

bool Chunk::has_geometry() {
    for (auto& brickmap : brickGrid.slice()){
        if (brickmap.has_geometry())
            return true;
    }
    return false;
}

Chunk ChunkGenerator::generate(glm::ivec3 chunkCoord) {
    Chunk::VoxelGrid voxels;
    // std::cout << chunkCoord.y << std::endl;
    if (chunkCoord.y != 0)
        return Chunk(chunkCoord, voxels);

    for (int x = 0; x < VOXEL2CHUNK; x++) {
        for (int z = 0; z < VOXEL2CHUNK; z++) {
            const int r = std::rand() % 3;
            for (int y = 0; y < r; y++) {
                voxels[{x, y, z}] = Voxel(1);
            }
        }
    }

    return Chunk(chunkCoord, voxels);
}

ChunkPool::ChunkPool() {}

void ChunkPool::update() {
    // while (auto response = chunkResponseCh.try_receive()) {
    //     if (cache.size() >= MAX_CHUNKS) {
    //         cache.pop_back();
    //     }
    //
    //     cache.emplace_front(response->chunk);
    // }
}

void ChunkPool::evict() {
    while (chunks.size() > MAX_CHUNKS) {
        bool removed = false;

        for (auto it = lru.rbegin(); it != lru.rend(); ++it) {
            auto entry = chunks.find(*it);

            if (entry == chunks.end())
                continue;

            auto status = entry->second.future.wait_for(
                std::chrono::seconds(0)
            );

            if (status != std::future_status::ready)
                continue;

            // Remove from both structures.
            lru.erase(entry->second.lruIt);
            chunks.erase(entry);

            removed = true;
            break;
        }

        // All remaining entries are still loading.
        // Temporarily allow the cache to exceed capacity.
        if (!removed)
            break;
    }
}

std::shared_future<std::shared_ptr<Chunk>> ChunkPool::get(const glm::ivec3& chunkCoord) { 
    std::shared_ptr<std::promise<std::shared_ptr<Chunk>>> promise;
    std::shared_future<std::shared_ptr<Chunk>> future;

    {
        std::lock_guard lock(cacheMutex);

        // Check if future already exists and return it
        if (auto it = chunks.find(chunkCoord); it != chunks.end()) {
            lru.splice(lru.begin(), lru, it->second.lruIt);
            return it->second.future;
        }

        // Create new promise and future
        promise = std::make_shared<std::promise<std::shared_ptr<Chunk>>>();
        future = promise->get_future().share();

        // Insert in cache
        lru.push_front(chunkCoord);
        chunks.emplace(chunkCoord, CacheEntry{future, lru.begin()});

        // Evict if cache is full
        evict();
    }

    // Enqueue chunk promise
    workers.enqueue([this, promise, chunkCoord] {
        promise->set_value(std::make_shared<Chunk>(load(chunkCoord)));

        // Lock cache and evict if cache is full
        std::lock_guard lock(cacheMutex);
        evict();
    });

    // Return newly created future
    return future;
}

Chunk ChunkPool::load(const glm::ivec3& chunkCoord) {
    return generator.generate(chunkCoord);
}
