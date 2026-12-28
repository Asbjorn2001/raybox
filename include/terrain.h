#pragma once

#include <common.h>
#include <grid.h>
#include <httplib.h>
#include <perlin.h>
#include <utils.h>
#include <future>

// Number of samples on a terrain map axis
constexpr int TERRAIN_MAP_SIZE = 16; 

// Number of voxels between each terrain sample
constexpr int SAMPLE_RESOLUTION = 16; 

// Lenght of a terrain map in voxels
constexpr int VOXEL2TERRAIN = TERRAIN_MAP_SIZE * SAMPLE_RESOLUTION; 

// Length of a terrain map in regular chunks
constexpr int CHUNK2TERRAIN = VOXEL2TERRAIN / VOXEL2CHUNK; 

// Maximum number of terrain maps allowed in cache
constexpr int MAX_TERRAIN_MAPS = (4 * CHUNK2WORLD * CHUNK2WORLD) / (CHUNK2TERRAIN * CHUNK2TERRAIN);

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

struct TerrainMap {
    using TerrainGrid = Grid2D<TerrainSample, VOXEL2TERRAIN>;

    TerrainMap(const TerrainData& data);

    TerrainGrid terrain;

    // Improved interpolation curve
    static float fade(float t) {
        return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    }
};

class Terrain {
    struct CacheEntry {
        std::shared_future<std::shared_ptr<TerrainMap>> future;
        std::list<glm::ivec2>::iterator lruIt;
    };

    struct Region {
        std::shared_ptr<TerrainMap> map;
        PlaneSlice<TerrainSample, VOXEL2TERRAIN> slice;

        float heighest_elevation(); 
    };

    private:
    std::unordered_map<glm::ivec2, CacheEntry, IVec2Hash> terrainMaps;
    std::list<glm::ivec2> lru;

    httplib::Client terrainCli;

    PerlinNoise perlin;

    std::mutex cacheMutex;

    std::shared_future<std::shared_ptr<TerrainMap>> get_map(const glm::ivec2& terrainCoord);

    void evict();

    public:
    Terrain();

    TerrainSample terrain_at(const glm::ivec2& worldCoord);
    Region terrain_at(const glm::ivec2& from, const glm::ivec2& to);
};
