#include <chunk.h>

Voxel Chunk::get(const glm::ivec3& localCoord) const {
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
    for (const auto& brickmap : brickGrid.flat_slice()){
        if (brickmap.has_geometry())
            return true;
    }
    return false;
}

Chunk ChunkPool::generate(const glm::ivec3& chunkCoord) {
    auto voxelCoord = Chunk::VoxelGrid::lower(chunkCoord);
    auto base = glm::ivec2{voxelCoord.x, voxelCoord.z};
    auto region = terrain.terrain_at(base, base + glm::ivec2{VOXEL2CHUNK});

    // Early exit for empty chunks
    if (int(std::round(region.heighest_elevation())) < voxelCoord.y && voxelCoord.y > 0)
        return Chunk(chunkCoord);

    Chunk::VoxelGrid voxels;
    for (const auto [coord, sample] : enumerate2d(region.slice)) {
        int x = coord.x; int z = coord.y;
        for (int y = 0; y < VOXEL2CHUNK; ++y) {
            int height = voxelCoord.y + y;
            int terrainHeight = int(std::round(sample.elevation));
            int depth = terrainHeight - height;
            if (depth < 0) {
                if (height <= 0) {
                    voxels[{x, y, z}] = WATER;
                    continue;
                } else {
                    break;
                }
            } 
            voxels[{x, y, z}] = depth > 8 ? STONE : (depth > 2 ? DIRT : GRASS);
        }
    }
    
    return Chunk(chunkCoord, voxels);
}

ChunkPool::ChunkPool() {}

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

bool ChunkPool::terrain_loading_at(const glm::ivec2& chunkCoord) {
    auto mapCoord = upper_coord<CHUNK2TERRAIN>(chunkCoord);
    return terrain.terrain_loading_at(mapCoord);
}

Chunk ChunkPool::load(const glm::ivec3& chunkCoord) {
    // TODO: Load from disk when available, indlude LOD color
    return generate(chunkCoord);
}
