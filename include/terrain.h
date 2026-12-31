#pragma once

#include "tasks.h"
#include <common.h>
#include <grid.h>
#include <httplib.h>
#include <perlin.h>
#include <utils.h>
#include <future>

// Number of samples on a terrain map axis
constexpr int TERRAIN_MAP_SIZE = 16; 

// Number of voxels between each terrain sample
constexpr int VOXEL2SAMPLE = 8;

// Length in meters between samples from the terrain server.
constexpr int SAMPLE_RESOLUTION = 30; 

// Size of a voxel in meters
constexpr float VOXEL2METER = float(SAMPLE_RESOLUTION) / float(VOXEL2SAMPLE);

// Lenght of a terrain map in voxels
constexpr int VOXEL2TERRAIN = TERRAIN_MAP_SIZE * VOXEL2SAMPLE; 

// Length of a terrain map in regular chunks
constexpr int CHUNK2TERRAIN = VOXEL2TERRAIN / VOXEL2CHUNK; 

// Maximum number of terrain maps allowed in cache
constexpr int MAX_TERRAIN_MAPS = (2 * CHUNK2WORLD * CHUNK2WORLD) / (CHUNK2TERRAIN * CHUNK2TERRAIN);

using TerrainMapCoord2D = Coord2D<VOXEL2TERRAIN>;

enum class Temperature {
    TROPICAL,
    TEMPERATE,
    TAIGA,
};

enum class Biome {
    OCEAN,
    MEADOW,
    FOREST, 
    DESSERT,
};

struct ClimateData {
    float temperature;
    float temperatureSeasonality;
    float precipitation;
    float precipitationSeasonality;
};

struct TerrainSample {
    float elevation;
    ClimateData climate;

    TerrainSample operator*(float scalar) const {
        return {
            .elevation = elevation * scalar,
            .climate = {
                .temperature = climate.temperature * scalar,
                .temperatureSeasonality = climate.temperatureSeasonality * scalar,
                .precipitation = climate.precipitation * scalar,
                .precipitationSeasonality = climate.precipitationSeasonality * scalar,
            }
        };
    }

    TerrainSample operator+(const TerrainSample& other) const {
        return {
            .elevation = elevation + other.elevation,
            .climate = {
                .temperature = climate.temperature + other.climate.temperature,
                .temperatureSeasonality = climate.temperatureSeasonality + other.climate.temperatureSeasonality,
                .precipitation = climate.precipitation + other.climate.precipitation,
                .precipitationSeasonality = climate.precipitationSeasonality + other.climate.precipitationSeasonality,
            }
        };
    }
};

// TODO: Figure out why terrain doesnt match the explorerer
struct TerrainData {
    size_t width;
    size_t height;

    std::vector<TerrainSample> samples;

    TerrainSample& at(size_t x, size_t z) {
        return samples.at(x * width + z);
    }

    const TerrainSample& at(size_t x, size_t z) const {
        return samples.at(x * width + z);
    }
};

using TerrainMap = VoxelGrid2D<TerrainSample, VOXEL2TERRAIN>;
float fade(float t);
TerrainMap generate(const TerrainData& data);

// struct TerrainMap {
//     using TerrainGrid = VoxelGrid2D<TerrainSample, VOXEL2TERRAIN>;
//
//     TerrainMap(const TerrainData& data);
//
//     TerrainGrid terrain;
//
//     // Improved interpolation curve
//     static float fade(float t) {
//         return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
//     }
// };

class Terrain {
    struct CacheEntry {
        std::shared_future<std::shared_ptr<TerrainMap>> future;
        std::list<glm::ivec2>::iterator lruIt;
    };

    struct Region {
        std::shared_ptr<TerrainMap> map;
        TerrainMap::Slice slice;

        float heighest_elevation(); 
    };

    private:
    std::unordered_map<glm::ivec2, CacheEntry, utils::IVec2Hash> terrainMaps;
    std::list<glm::ivec2> lru;

    // Terrain workers
    WorkerPool workers{5};

    httplib::Client terrainCli;

    PerlinNoise perlin;

    std::mutex cacheMutex;

    std::shared_future<std::shared_ptr<TerrainMap>> get_map(const TerrainMapCoord2D& mapCoord);

    TerrainMap load(const TerrainMapCoord2D& mapCoord);
    void evict();

    public:
    Terrain();

    // Returns true if terrain is currently loading at this map coord
    bool terrain_loading_at(const TerrainMapCoord2D& mapCoord);
    TerrainSample terrain_at(const VoxelCoord2D& worldCoord);
    Region terrain_at(const VoxelCoord2D& from, const VoxelCoord2D& to);

    void biome(const TerrainSample& sample);
};
