#include <chunk.h>
#include <ranges>

Voxel Chunk::get(const VoxelCoord3D& localCoord) const {
    auto brickmap = brickGrid[localCoord.parent<BrickCoord3D>()];
    return brickmap.get(localCoord.offset_in<BrickCoord3D>());
}

void Chunk::set(const VoxelCoord3D& localCoord, Voxel voxel) {
    auto brickmap = brickGrid[localCoord.parent<BrickCoord3D>()];
    brickmap.set(localCoord.offset_in<BrickCoord3D>(), voxel);
}

Voxel Chunk::remove(const VoxelCoord3D& localCoord) {
    auto brickmap = brickGrid[localCoord.parent<BrickCoord3D>()];
    return brickmap.remove(localCoord.offset_in<BrickCoord3D>());
}

bool Chunk::is_solid(const VoxelCoord3D& localCoord) {
    auto brickmap = brickGrid[localCoord.parent<BrickCoord3D>()];
    return brickmap.get(localCoord.offset_in<BrickCoord3D>()) != AIR;
}

bool Chunk::has_geometry() {
    return std::ranges::any_of(
        brickGrid.flat_slice(),
        [](auto bm){ return bm.has_geometry(); }
    );
}

int Chunk::voxel_count() {
    auto voxelCounts = brickGrid.flat_slice() 
        | std::views::transform([](auto bm){ return bm.solidMask.count(); });
    return std::ranges::fold_left(voxelCounts, 0, std::plus());
}

// TODO: Should be possible to iterate only solid voxels, using the brickmap bitsets
// Maybe impl a general function to iterate solid voxels.
void preprocess(Chunk& chunk) {
    if (chunk.voxel_count() < 7)
        return;

    std::vector<VoxelCoord3D> toDelete;
    for (int x = 1; x < VOXEL2CHUNK - 1; ++x) {
        for (int y = 1; y < VOXEL2CHUNK - 1; ++y) {
            for (int z = 1; z < VOXEL2CHUNK - 1; ++z) {
                VoxelCoord3D coord{ x, y, z };
                if (!chunk.is_solid(coord))
                    continue;

                bool shouldRemove = true;
                for (auto normal : iCubeNormals) {
                    if (!chunk.is_solid(coord + VoxelCoord3D(normal))) {
                        shouldRemove = false;
                        break;
                    }
                }

                if (shouldRemove)
                    toDelete.push_back(coord);
            }
        }
    }

    for (auto coord : toDelete)
        chunk.remove(coord);
}

Chunk ChunkPool::generate(const ChunkCoord3D& worldCoord) {
    VoxelCoord3D world = worldCoord.as<VoxelCoord3D>();
    auto base = VoxelCoord2D{world.x(), world.z()};
    auto region = terrain.terrain_at(base, base + VOXEL2CHUNK);

    // Early exit for empty chunks
    if (int(std::round(region.heighest_elevation())) < world.y() && world.y() > 0)
        return Chunk();

    Chunk::VoxelGrid voxels;
    for (const auto [local, sample] : enumerate2d(region.slice)) {
        int x = local.x(); int z = local.y();
        for (int y = 0; y < VOXEL2CHUNK; ++y) {
            int height = world.y() + y;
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
    
    return Chunk(voxels);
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

std::shared_future<std::shared_ptr<Chunk>> ChunkPool::get(const ChunkCoord3D& worldCoord) { 
    std::shared_ptr<std::promise<std::shared_ptr<Chunk>>> promise;
    std::shared_future<std::shared_ptr<Chunk>> future;

    {
        std::lock_guard lock(cacheMutex);

        // Check if future already exists and return it
        if (auto it = chunks.find(worldCoord.ivec3()); it != chunks.end()) {
            lru.splice(lru.begin(), lru, it->second.lruIt);
            return it->second.future;
        }

        // Create new promise and future
        promise = std::make_shared<std::promise<std::shared_ptr<Chunk>>>();
        future = promise->get_future().share();

        // Insert in cache
        lru.push_front(worldCoord.ivec3());
        chunks.emplace(worldCoord.ivec3(), CacheEntry{future, lru.begin()});

        // Evict if cache is full
        evict();
    }

    // Enqueue chunk promise
    workers.enqueue([this, promise, worldCoord] {
        promise->set_value(std::make_shared<Chunk>(load(worldCoord)));

        // Lock cache and evict if cache is full
        std::lock_guard lock(cacheMutex);
        evict();
    });

    // Return newly created future
    return future;
}

bool ChunkPool::terrain_loading_at(const ChunkCoord2D& worldCoord) {
    auto mapCoord = worldCoord.parent<TerrainMapCoord2D>();
    return terrain.terrain_loading_at(mapCoord);
}

Chunk ChunkPool::load(const ChunkCoord3D& chunkCoord) {
    // TODO: Load from disk when available, indlude LOD color
    return generate(chunkCoord);
}
