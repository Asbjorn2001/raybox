#include "chunk.h"

Brickmap& Chunk::brickmap(const glm::ivec3& brickCoord) {
    assert(in_bounds(brickCoord, glm::ivec3{0}, glm::ivec3{BRICK2CHUNK}));
    return brickGrid[brickCoord];
}

Chunk::Chunk(const glm::ivec3& chunkCoord, VoxelGrid& voxels) : coord(chunkCoord) {
    for (auto [brickCoord, brickmap] : enumerate3d(brickGrid.slice())) {
        auto base = brickCoord * VOXEL2BRICK;
        brickmap = Brickmap(voxels.slice(base, base + VOXEL2BRICK));
    }
}

Voxel Chunk::get(const glm::ivec3& localCoord) {
    auto brickCoord = Brickmap::VoxelGrid::coord_upper(localCoord);
    auto voxelCoord = Brickmap::VoxelGrid::coord_inner(localCoord);
    auto brickmap = brickGrid[brickCoord];
    return brickmap.get(voxelCoord);
}

void Chunk::set(const glm::ivec3& localCoord, Voxel voxel) {
    auto brickCoord = Brickmap::VoxelGrid::coord_upper(localCoord);
    auto voxelCoord = Brickmap::VoxelGrid::coord_inner(localCoord);
    auto brickmap = brickGrid[brickCoord];
    brickmap.set(voxelCoord, voxel);
}

Voxel Chunk::remove(const glm::ivec3& localCoord) {
    auto brickCoord = Brickmap::VoxelGrid::coord_upper(localCoord);
    auto voxelCoord = Brickmap::VoxelGrid::coord_inner(localCoord);
    auto brickmap = brickGrid[brickCoord];
    return brickmap.remove(voxelCoord);
}

bool Chunk::has_gemoetry() {
    for (auto& brickmap : brickGrid.slice()){
        if (brickmap.has_gemoetry())
            return true;
    }
    return false;
}

Chunk ChunkGenerator::generate(glm::ivec3 chunkCoord) {
    Chunk::VoxelGrid voxels;
    for (int x = 0; x < VOXEL2CHUNK; x++) {
        for (int z = 0; z < VOXEL2CHUNK; z++) {
            voxels[{x, 0, z}] = Voxel(1);
        }
    }

    return Chunk(chunkCoord, voxels);
}

ChunkPool::ChunkPool() : 
    chunkRequestCh(Channel<ChunkRequest>(256)),
    chunkResponseCh(Channel<ChunkResponse>(256))
{
    std::jthread producer([this] {
        while (true) {
            if (chunkRequestCh.is_closed() || chunkResponseCh.is_closed()) break;

            if (auto request = chunkRequestCh.try_receive()) {
                ChunkResponse response(request->chunkCoord, load(request->chunkCoord));
                while (chunkResponseCh.try_send(response) && !chunkResponseCh.is_closed()) {
                    std::this_thread::yield();
                }
            } else {
                std::this_thread::yield();
            }
        }
    });
}

void ChunkPool::update() {
    while (auto response = chunkResponseCh.try_receive()) {
        if (cache.size() >= MAX_CHUNKS) {
            cache.pop_back();
        }

        cache.emplace_front(response->chunk);
    }
}

Chunk* ChunkPool::get(const glm::ivec3& chunkCoord) {
    auto it = std::find_if(
        cache.rbegin(),
        cache.rend(),
        [&chunkCoord](const Chunk& c) { return c.coord == chunkCoord; }
    );

    // Cache hit, move to front
    if (it != cache.rend()) {
        cache.splice(cache.begin(), cache, std::prev(it.base()));
        return &cache.front();
    };

    // Check size and remove back
    if (cache.size() >= MAX_CHUNKS) {
        cache.pop_back();
    }

    // Load new chunk to the front
    cache.emplace_front(load(chunkCoord));
    return &cache.front();

    // Cahce miss, start a request
    // chunkRequestCh.try_send({chunkCoord});

    //return nullptr;
}

Chunk ChunkPool::load(const glm::ivec3& chunkCoord) {
    return generator.generate(chunkCoord);
}
