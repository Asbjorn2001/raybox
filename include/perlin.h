#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <random>

class PerlinNoise {
public:
    struct Settings {
        int octaves = 4;
        float frequency = 0.01f;
        float persistence = 0.5f;
        float lacunarity = 2.0f;
    };

private:
    std::array<int, 512> permutation{};

    static float fade(float t) {
        // Improved Perlin interpolation curve
        return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    }

    static float lerp(float a, float b, float t) {
        return a + t * (b - a);
    }

    static float grad(int hash, float x, float y, float z) {
        int h = hash & 15;

        float u = h < 8 ? x : y;
        float v = h < 4 ? y : (h == 12 || h == 14 ? x : z);

        return ((h & 1) ? -u : u) +
               ((h & 2) ? -v : v);
    }

    float noise(float x, float y, float z) const {
        int X = static_cast<int>(std::floor(x)) & 255;
        int Y = static_cast<int>(std::floor(y)) & 255;
        int Z = static_cast<int>(std::floor(z)) & 255;

        x -= std::floor(x);
        y -= std::floor(y);
        z -= std::floor(z);

        float u = fade(x);
        float v = fade(y);
        float w = fade(z);

        int A  = permutation[X] + Y;
        int AA = permutation[A] + Z;
        int AB = permutation[A + 1] + Z;
        int B  = permutation[X + 1] + Y;
        int BA = permutation[B] + Z;
        int BB = permutation[B + 1] + Z;

        return lerp(
            lerp(
                lerp(grad(permutation[AA], x, y, z),
                     grad(permutation[BA], x - 1, y, z), u),
                lerp(grad(permutation[AB], x, y - 1, z),
                     grad(permutation[BB], x - 1, y - 1, z), u),
                v
            ),
            lerp(
                lerp(grad(permutation[AA + 1], x, y, z - 1),
                     grad(permutation[BA + 1], x - 1, y, z - 1), u),
                lerp(grad(permutation[AB + 1], x, y - 1, z - 1),
                     grad(permutation[BB + 1], x - 1, y - 1, z - 1), u),
                v
            ),
            w
        );
    }

public:
    explicit PerlinNoise(uint32_t seed = 0) {
        std::array<int, 256> p;
        std::iota(p.begin(), p.end(), 0);

        std::mt19937 rng(seed);
        std::shuffle(p.begin(), p.end(), rng);

        for (int i = 0; i < 512; ++i)
            permutation[i] = p[i & 255];
    }

    // Single octave, 2D
    float sample(float x, float y) const {
        return noise(x, y, 0.0f);
    }

    // Single octave, 3D
    float sample(float x, float y, float z) const {
        return noise(x, y, z);
    }

    // Multi-octave 2D
    float octave(float x, float y, const Settings& settings) const {
        float total = 0.0f;
        float amplitude = 1.0f;
        float frequency = settings.frequency;
        float maxAmplitude = 0.0f;

        for (int i = 0; i < settings.octaves; ++i) {
            total += noise(
                x * frequency,
                y * frequency,
                0.0f
            ) * amplitude;

            maxAmplitude += amplitude;

            amplitude *= settings.persistence;
            frequency *= settings.lacunarity;
        }

        return maxAmplitude > 0.0f ? total / maxAmplitude : 0.0f;
    }

    // Multi-octave 3D
    float octave(float x, float y, float z,
                 const Settings& settings) const {
        float total = 0.0f;
        float amplitude = 1.0f;
        float frequency = settings.frequency;
        float maxAmplitude = 0.0f;

        for (int i = 0; i < settings.octaves; ++i) {
            total += noise(
                x * frequency,
                y * frequency,
                z * frequency
            ) * amplitude;

            maxAmplitude += amplitude;

            amplitude *= settings.persistence;
            frequency *= settings.lacunarity;
        }

        return maxAmplitude > 0.0f ? total / maxAmplitude : 0.0f;
    }
};

