#include <terrain.h>

// TODO: Use ML to find cutoffs between biomes
Terrain::Terrain() 
    : terrainCli(httplib::Client("http://localhost:8000")) 
{
    auto response = terrainCli.Post(
            "/seed",
            R"({"seed": 1})",
            "application/json"
            );

    if (response) {
        std::cout << response->body << std::endl;
    } else {
        std::cerr << "Seed request failed: " << response.error() << '\n';
    }
}

static size_t parse_dimension(
    const httplib::Response& response,
    const char* header
) {
    std::string value = response.get_header_value(header);

    size_t result = 0;

    auto [ptr, ec] = std::from_chars(
        value.data(),
        value.data() + value.size(),
        result
    );

    if (ec != std::errc{} || ptr != value.data() + value.size() || result == 0)
        throw std::runtime_error(
            std::string("Invalid terrain header: ") + header
        );

    return result;
}

static uint16_t read_u16_le(const char* data) {
    auto b0 = static_cast<uint8_t>(data[0]);
    auto b1 = static_cast<uint8_t>(data[1]);

    return static_cast<uint16_t>(b0)
         | (static_cast<uint16_t>(b1) << 8);
}

static uint32_t read_u32_le(const char* data) {
    auto b0 = static_cast<uint8_t>(data[0]);
    auto b1 = static_cast<uint8_t>(data[1]);
    auto b2 = static_cast<uint8_t>(data[2]);
    auto b3 = static_cast<uint8_t>(data[3]);

    return static_cast<uint32_t>(b0)
         | (static_cast<uint32_t>(b1) << 8)
         | (static_cast<uint32_t>(b2) << 16)
         | (static_cast<uint32_t>(b3) << 24);
}

TerrainData parse_terrain_response(
    const httplib::Response& response
) {
    if (response.status != 200)
        throw std::runtime_error("Terrain server returned HTTP error");

    static_assert(sizeof(float) == 4);
    static_assert(std::numeric_limits<float>::is_iec559);

    TerrainData result;

    result.width = parse_dimension(response, "X-Width");
    result.height = parse_dimension(response, "X-Height");

    // Check dimensions for overflow.
    if (result.width > std::numeric_limits<size_t>::max() / result.height)
        throw std::runtime_error("Terrain dimensions overflow");

    const size_t count = result.width * result.height;

    if (count > std::numeric_limits<size_t>::max() / 18)
        throw std::runtime_error("Terrain response size overflow");

    // 2 bytes elevation + 16 bytes climate per sample.
    const size_t expectedSize = count * 18;

    const std::string& body = response.body;

    if (body.size() != expectedSize)
        throw std::runtime_error("Invalid terrain response size");

    result.samples.resize(count);

    const char* data = body.data();

    // First section: elevation (int16).
    const char* elevationData = data;

    // Second section: climate (4 x float32).
    const char* climateData = data + count * 2;

    for (size_t i = 0; i < count; ++i) {
        auto elevationBits = read_u16_le(
            elevationData + i * 2
        );

        auto& sample = result.samples[i];

        sample.elevation = static_cast<float>(std::bit_cast<int16_t>(elevationBits));

        const char* climate = climateData + i * 16;

        sample.climate.temperature =
            std::bit_cast<float>(read_u32_le(climate + 0));

        sample.climate.temperatureSeasonality =
            std::bit_cast<float>(read_u32_le(climate + 4));

        sample.climate.precipitation =
            std::bit_cast<float>(read_u32_le(climate + 8));

        sample.climate.precipitationSeasonality =
            std::bit_cast<float>(read_u32_le(climate + 12));
    }

    return result;
}

float fade(float t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

TerrainMap generate(const TerrainData& data) {
    assert(data.width == TERRAIN_MAP_SIZE + 1 && data.height == TERRAIN_MAP_SIZE + 1);
    auto terrain = TerrainMap{};
    for (int x = 0; x < TERRAIN_MAP_SIZE; ++x) {
        for (int z = 0; z < TERRAIN_MAP_SIZE; ++z) {
            auto baseCoord = glm::ivec2{x, z} * VOXEL2SAMPLE;
            
            auto bottomLeft = data.at(x, z);
            auto bottomRight = data.at(x + 1, z);
            auto topLeft = data.at(x, z + 1);
            auto topRight = data.at(x + 1, z + 1);

            for (int xInner = 0; xInner < VOXEL2SAMPLE; ++xInner) {
                for (int zInner = 0; zInner < VOXEL2SAMPLE; ++zInner) {
                    auto voxelCoord = VoxelCoord2D(baseCoord + glm::ivec2{xInner, zInner});

                    // Lerp between samples
                    float tRight = fade(float(xInner) / float(VOXEL2SAMPLE));
                    float tLeft = 1.0 - tRight;
                    float tTop = fade(float(zInner) / float(VOXEL2SAMPLE));
                    float tBottom = 1.0 - tTop;

                    auto sample = 
                        bottomLeft * (tBottom * tLeft) + 
                        bottomRight * (tBottom * tRight) +
                        topLeft * (tTop * tLeft) +
                        topRight * (tTop * tRight);

                    // Scale elevation based on sample and voxel resolution
                    sample.elevation /= VOXEL2METER;

                    terrain[voxelCoord] = sample;
                }
            }
        }
    }

    return terrain;
}

// TerrainMap::TerrainMap(const TerrainData& data) {
//     assert(data.width == TERRAIN_MAP_SIZE + 1 && data.height == TERRAIN_MAP_SIZE + 1);
//     for (int x = 0; x < TERRAIN_MAP_SIZE; ++x) {
//         for (int z = 0; z < TERRAIN_MAP_SIZE; ++z) {
//             auto baseCoord = glm::ivec2{x, z} * VOXEL2SAMPLE;
//             
//             auto bottomLeft = data.at(x, z);
//             auto bottomRight = data.at(x + 1, z);
//             auto topLeft = data.at(x, z + 1);
//             auto topRight = data.at(x + 1, z + 1);
//
//             for (int xInner = 0; xInner < VOXEL2SAMPLE; ++xInner) {
//                 for (int zInner = 0; zInner < VOXEL2SAMPLE; ++zInner) {
//                     auto voxelCoord = VoxelCoord2D(baseCoord + glm::ivec2{xInner, zInner});
//
//                     // Lerp between samples
//                     float tRight = fade(float(xInner) / float(VOXEL2SAMPLE));
//                     float tLeft = 1.0 - tRight;
//                     float tTop = fade(float(zInner) / float(VOXEL2SAMPLE));
//                     float tBottom = 1.0 - tTop;
//
//                     auto sample = 
//                         bottomLeft * (tBottom * tLeft) + 
//                         bottomRight * (tBottom * tRight) +
//                         topLeft * (tTop * tLeft) +
//                         topRight * (tTop * tRight);
//
//                     // Scale elevation based on sample and voxel resolution
//                     sample.elevation /= VOXEL2METER;
//
//                     terrain[voxelCoord] = sample;
//                 }
//             }
//         }
//     }
// }

std::shared_future<std::shared_ptr<TerrainMap>> Terrain::get_map(const TerrainMapCoord2D& mapCoord) {
    std::shared_ptr<std::promise<std::shared_ptr<TerrainMap>>> promise;
    std::shared_future<std::shared_ptr<TerrainMap>> future;

    {
        std::lock_guard lock(cacheMutex);

        if (auto it = terrainMaps.find(mapCoord.ivec2()); it != terrainMaps.end()) {
            lru.splice(lru.begin(), lru, it->second.lruIt);
            return it->second.future;
        }

        // Create new promise and future
        promise = std::make_shared<std::promise<std::shared_ptr<TerrainMap>>>();
        future = promise->get_future().share();

        // Insert in cache
        lru.push_front(mapCoord.ivec2());
        terrainMaps.emplace(mapCoord.ivec2(), CacheEntry{future, lru.begin()});

        evict();
    }

    workers.enqueue([this, mapCoord, promise]() {
        // Load and set promise
        promise->set_value(std::make_shared<TerrainMap>(load(mapCoord)));

        // Set guard and evict if cache is full
        std::lock_guard lock(cacheMutex);
        evict();
    });

    return future;
}

TerrainMap Terrain::load(const TerrainMapCoord2D& mapCoord) {
    auto base = mapCoord * TERRAIN_MAP_SIZE; 
    auto response = terrainCli.Get("/terrain", httplib::Params{
            { "i1", std::to_string(base.x()) },
            { "j1", std::to_string(base.y()) },
            { "i2", std::to_string(base.x() + TERRAIN_MAP_SIZE + 1) },
            { "j2", std::to_string(base.y() + TERRAIN_MAP_SIZE + 1) },
            { "scale", "1" },
            });
    if (!response || response->status != 200) {
        throw std::runtime_error("Failed to fetch terrain from terrain server");
    }

    TerrainData data = parse_terrain_response(*response);

    return generate(data);
}

void Terrain::evict() {
    while (terrainMaps.size() > MAX_TERRAIN_MAPS) {
        bool removed = false;

        for (auto it = lru.rbegin(); it != lru.rend(); ++it) {
            auto entry = terrainMaps.find(*it);

            if (entry == terrainMaps.end())
                continue;

            auto status = entry->second.future.wait_for(
                std::chrono::seconds(0)
            );

            if (status != std::future_status::ready)
                continue;

            // Remove from both structures.
            lru.erase(entry->second.lruIt);
            terrainMaps.erase(entry);

            removed = true;
            break;
        }

        // All remaining entries are still loading.
        // Temporarily allow the cache to exceed capacity.
        if (!removed)
            break;
    }
}

float Terrain::Region::heighest_elevation() {
    auto it = std::max_element(
        slice.begin(),
        slice.end(),
        [](const auto& a, const auto& b) { return a.elevation < b.elevation; }
    );
    return it->elevation;
}

bool Terrain::terrain_loading_at(const TerrainMapCoord2D& mapCoord) {
    if (auto it = terrainMaps.find(mapCoord.ivec2()); it != terrainMaps.end() &&
        it->second.future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return true;
    }
    return false;
}

TerrainSample Terrain::terrain_at(const VoxelCoord2D& worldCoord) {
    auto map = get_map(worldCoord.parent<TerrainMapCoord2D>()).get();
    return (*map)[worldCoord.offset_in<TerrainMapCoord2D>()];
}

Terrain::Region Terrain::terrain_at(const VoxelCoord2D& from, const VoxelCoord2D& to) {
    assert(glm::all(glm::greaterThan(to.ivec2(), from.ivec2())));
    assert(from.parent<TerrainMapCoord2D>() == 
          (to - VoxelCoord2D(glm::ivec2{1})).parent<TerrainMapCoord2D>());

    auto mapCoord = from.parent<TerrainMapCoord2D>();
    auto base = mapCoord.as<VoxelCoord2D>();

    auto map = get_map(mapCoord).get();
    auto slice = map->plane_slice(from - base, to - base);
    return { std::move(map), slice };
}
