#version 460 core

// Outputs
// layout(location = 0) out vec3 position;
// layout(location = 1) out vec3 normal;
// layout(location = 2) out uint voxel;
out vec4 fragment;
// TODO: Add chunk geometry grid for faster traversal
// TODO: Create texture for materials

// Camera uniforms
uniform mat4 inverseVP;
uniform vec3 cameraPos;
uniform vec2 screenSize;
uniform ivec3 baseCoord;

// Constants
uniform uint GRID_DIM; // TODO: Make this a constant power of two for optimization

const uint VOXEL2BRICK = 8;
const uint BRICK2CHUNK = 8;
const uint VOXEL2CHUNK = VOXEL2BRICK * BRICK2CHUNK;
const uint BRICKGRID_VOLUME = BRICK2CHUNK * BRICK2CHUNK * BRICK2CHUNK;
const uint BITSET_WORD_COUNT = 512 / 32;
const uint LOD_DISTANCE = 64 * VOXEL2BRICK;
const float epsilon = 1e-9;

// TODO: Replace brickmap lodColor with lodVoxel (name)
struct Brickmap {
    uint solidMask[BITSET_WORD_COUNT];
    uint voxelPointer;
    uint lodColor;
};

struct Material {
    uint color;
    float reflectivity;
    float shininess;
    float textureVariance;
};

layout(std430, binding = 0) buffer voxelBuffer {
    uint voxels[];
};

layout(std430, binding = 1) buffer brickmapBuffer {
    Brickmap brickmaps[];
};

layout(std430, binding = 2) buffer brickGridBuffer {
    uint brickGrids[][BRICKGRID_VOLUME];
};

layout(std430, binding = 3) buffer chunkGridBuffer {
    uint chunkGrid[];
}

layout(std430, binding = 4) buffer feedbackBuffer {
    uint count;
    uint chunkIndices[];
};

layout(std430, binding = 5) buffer requestFlagsBuffer {
    uint requested[];
};

layout(std430, binding = 6) buffer materialBuffer {
    Material materials[];
};

uint coord2index(uvec3 coord, uint dim) {
    return uint(coord.z + dim * (coord.y + dim * coord.x));
}

vec3 unpackColor(uint color) {
    return unpackUnorm4x8(color).abg;
}

uint getIndex(uint ptr) {
    return ptr >> 8;
}

bool hasGeometry(uint ptr) {
    return (ptr & 1u) != 0;
}

bool isLoaded(uint ptr) {
    return (ptr & 2u) != 0;
}

// Count the number of bits up to the given bit position in the given words.
uint count2pos(uint words[BITSET_WORD_COUNT], uint bitPos) {
    uint fullWords = bitPos / 32;
    uint remainingBits = bitPos % 32;

    uint count = 0;
    for (int i = 0; i < fullWords; ++i) {
        count += bitCount(words[i]);
    }

    if (remainingBits > 0 && fullWords < words.length()) {
        uint mask = (1u << remainingBits) - 1u;
        count += bitCount(mask & words[fullWords]);
    }

    return count;
}

// Converts 4 byte addressing to 1 byte addressing, returning the voxel at that index
uint getVoxel(uint byteIndex) {
    uint wordIndex = byteIndex / 4;
    uint bitShift  = (byteIndex % 4) * 8;
    return (voxels[wordIndex] >> bitShift) & 0xFFu;
}

bool isSolid(Brickmap brickmap, uvec3 voxelCoord) {
    uint bitPos = coord2index(voxelCoord, VOXEL2BRICK);
    return (brickmap.solidMask[bitPos / 32u] & (1u << (bitPos % 32))) != 0;
}

void requestChunk(uvec3 chunkCoord) {
    uint bitPos = coord2index(chunkCoord, GRID_DIM);

    uint word = bitPos / 32u;
    uint bit = 1u << (bitPos % 32u);

    uint previous = atomicOr(requested[word], bit);

    if ((previous & bit) != 0u)
        return;

    uint index = atomicAdd(count, 1u);
    if (index < chunkIndices.length()) {
        chunkIndices[index] = bitPos;
    } else {
        atomicAnd(requested[word], ~bit);
    }
}

// TODO: Only request brickmaps when they are in LOD distance.
void requestBrickmap(uvec3 brickCoord) {
    uvec3 chunkCoord = brickCoord / BRICK2CHUNK;
    requestChunk(chunkCoord);
}

struct RayResult {
    bool hit;
    vec3 hitPos;
    uvec3 voxelCoord;
    vec3 normal;
    uint voxel;
    float dist;
};

const RayResult noHit = RayResult(false, vec3(0.0), uvec3(0), vec3(0.0), 0, 512.0 * VOXEL2BRICK);

RayResult traverseBrickmap(vec3 rayOrigin, vec3 rayDir, Brickmap brickmap) {
    vec3 step = sign(rayDir);
    vec3 voxelCoord = floor(rayOrigin);
    vec3 tDelta = abs(1.0 / rayDir);
    vec3 tMax;
    for (int i = 0; i < 3; i++) {
        if (rayDir[i] < 0) {
            tMax[i] = (rayOrigin[i] - voxelCoord[i]) * tDelta[i];
        } else {
            tMax[i] = (voxelCoord[i] + 1 - rayOrigin[i]) * tDelta[i];
        }
    }

    for (int i = 0; i < VOXEL2BRICK * 2; i++) {
        if (any(lessThan(voxelCoord, uvec3(0))) ||
            any(greaterThanEqual(voxelCoord, uvec3(VOXEL2BRICK)))) break;

        if (isSolid(brickmap, uvec3(voxelCoord))) {
            tMax -= tDelta;
            vec3 hitPos = rayOrigin;
            vec3 normal = vec3(0.0);
            if (tMax.x >= tMax.y && tMax.x >= tMax.z) {
                normal = vec3(-step.x, 0.0, 0.0); // X-axis normal
                hitPos += rayDir * tMax.x + normal * epsilon;
            } else if (tMax.y >= tMax.z) {
                normal = vec3(0.0, -step.y, 0.0); // Y-axis normal
                hitPos += rayDir * tMax.y + normal * epsilon;
            } else {
                normal = vec3(0.0, 0.0, -step.z); // Z-axis normal
                hitPos += rayDir * tMax.z + normal * epsilon;
            }

            uint bitPos = coord2index(uvec3(voxelCoord), VOXEL2BRICK);
            uint voxelOffset = count2pos(brickmap.solidMask, bitPos);
            uint voxel = getVoxel(brickmap.voxelPointer + voxelOffset);
            float dist = distance(rayOrigin, hitPos);

            return RayResult(true, hitPos, uvec3(voxelCoord), normal, voxel, dist);
        }

        // Move to the next voxel in the direction of the smallest distance
        if (tMax.x < tMax.y && tMax.x < tMax.z) {
            tMax.x += tDelta.x; // Move along X
            voxelCoord.x += step.x;
        } else if (tMax.y < tMax.z) {
            tMax.y += tDelta.y; // Move along Y
            voxelCoord.y += step.y;
        } else {
            tMax.z += tDelta.z; // Move along Z
            voxelCoord.z += step.z;
        }
    }

    return noHit;
}

RayResult traverseBrickGrid(vec3 rayOrigin, vec3 rayDir, uint brickGridIndex) {
    vec3 step = sign(rayDir);
    vec3 brickCoord = floor(rayOrigin);
    vec3 tDelta = abs(1.0 / rayDir);
    vec3 tMax;
    for (int i = 0; i < 3; i++) {
        if (rayDir[i] < 0) {
            tMax[i] = (rayOrigin[i] - brickCoord[i]) * tDelta[i];
        } else {
            tMax[i] = (brickCoord[i] + 1 - rayOrigin[i]) * tDelta[i];
        }
    }

    for (int i = 0; i < 2 * BRICK2CHUNK; i++) {
        if (any(lessThan(brickCoord, vec3(0.0))) ||
            any(greaterThanEqual(brickCoord, vec3(BRICK2CHUNK)))) break;

        uint brickIndex = coord2index(uvec3(brickCoord), BRICK2CHUNK);
        uint brickPointer = brickGrids[brickGridIndex][brickIndex];
        bool loaded = isLoaded(brickPointer);

        if (hasGeometry(brickPointer)) {
            vec3 tEntry = tMax - tDelta;
            vec3 hitPos = rayOrigin;
            vec3 normal = vec3(0.0);
            if (tEntry.x >= tEntry.y && tEntry.x >= tEntry.z) {
                normal = vec3(-step.x, 0.0, 0.0); // X-axis normal
                hitPos += rayDir * tEntry.x;
            } else if (tEntry.y >= tEntry.z) {
                normal = vec3(0.0, -step.y, 0.0); // Y-axis normal
                hitPos += rayDir * tEntry.y;
            } else {
                normal = vec3(0.0, 0.0, -step.z); // Z-axis normal
                hitPos += rayDir * tEntry.z;
            }

            // Distance meassured in voxels
            float dist = distance(rayOrigin, hitPos) * VOXEL2BRICK;

            // Unloaded with geometry is treated as a hit on the brickmap
            if (!loaded) {
                requestBrickmap(uvec3(brickCoord));
                hitPos = hitPos * VOXEL2BRICK + normal * epsilon;
                uvec3 voxelCoord = uvec3(brickCoord * VOXEL2BRICK);
                return RayResult(true, hitPos, voxelCoord, normal, brickPointer, dist);
            }

            // Get the brickmap at the loaded pointer
            Brickmap brickmap = brickmaps[getIndex(brickPointer)];

            vec3 voxelOrigin = i == 0 ? (rayOrigin - brickCoord) * VOXEL2BRICK
                : (hitPos - brickCoord) * VOXEL2BRICK;

            voxelOrigin = clamp(voxelOrigin, vec3(0.0), vec3(VOXEL2BRICK - 1e-6));

            RayResult result = traverseBrickmap(voxelOrigin, rayDir, brickmap);
            if (result.hit) {
                result.hitPos += i == 0 ? vec3(0.0) : hitPos * VOXEL2BRICK;
                result.voxelCoord += uvec3(brickCoord * VOXEL2BRICK);
                result.dist += dist;
                result.voxel = result.dist > LOD_DISTANCE ? brickmap.lodColor : result.voxel; // Adjust for LOD
                return result;
            }
        } else if (!loaded) { // Load unloaded brickmaps
            requestBrickmap(ivec3(brickCoord));
            return noHit;
        }

        // Move to the next brickmap in the direction of the smallest distance
        if (tMax.x < tMax.y && tMax.x < tMax.z) {
            tMax.x += tDelta.x; // Move along X
            brickCoord.x += step.x;
        } else if (tMax.y < tMax.z) {
            tMax.y += tDelta.y; // Move along Y
            brickCoord.y += step.y;
        } else {
            tMax.z += tDelta.z; // Move along Z
            brickCoord.z += step.z;
        }
    }

    return noHit;
}

RayResult traverseChunkGrid(vec3 rayOrigin, vec3 rayDir, uint maxSteps) {
    vec3 step = sign(rayDir);
    vec3 chunkCoord = floor(rayOrigin);
    vec3 tDelta = abs(1.0 / rayDir);
    vec3 tMax;
    for (int i = 0; i < 3; i++) {
        if (rayDir[i] < 0) {
            tMax[i] = (rayOrigin[i] - chunkCoord[i]) * tDelta[i];
        } else {
            tMax[i] = (chunkCoord[i] + 1 - rayOrigin[i]) * tDelta[i];
        }
    }

    for (int i = 0; i < maxSteps; i++) {
        if (any(lessThan(chunkCoord, vec3(0.0))) ||
            any(greaterThanEqual(chunkCoord, vec3(GRID_DIM)))) break;

        uint chunkPointer = chunkGrid[coord2index(uvec3(chunkCoord), GRID_DIM)];

        if (!isLoaded(chunkPointer)) {
            requestChunk(uvec3(chunkCoord));
            return noHit;
        }

        if (hasGeometry(chunkPointer)) {
            vec3 tEntry = tMax - tDelta;
            vec3 hitPos = rayOrigin;
            vec3 normal = vec3(0.0);
            if (tEntry.x >= tEntry.y && tEntry.x >= tEntry.z) {
                normal = vec3(-step.x, 0.0, 0.0); // X-axis normal
                hitPos += rayDir * tEntry.x;
            } else if (tEntry.y >= tEntry.z) {
                normal = vec3(0.0, -step.y, 0.0); // Y-axis normal
                hitPos += rayDir * tEntry.y;
            } else {
                normal = vec3(0.0, 0.0, -step.z); // Z-axis normal
                hitPos += rayDir * tEntry.z;
            }

            // Distance meassured in voxels
            float dist = distance(rayOrigin, hitPos) * VOXEL2CHUNK;

            // Get the brickgrid at the loaded pointer
            uint brickGrid[BRICKGRID_VOLUME] = brickGrids[getIndex(chunkPointer)];

            vec3 brickOrigin = i == 0 ? (rayOrigin - chunkCoord) * BRICK2CHUNK
                : (hitPos - chunkCoord) * BRICK2CHUNK;

            brickOrigin = clamp(brickOrigin, vec3(0.0), vec3(BRICK2CHUNK - 1e-6));

            RayResult result = traverseBrickGrid(brickOrigin, rayDir, getIndex(chunkPointer));
            if (result.hit) {
                result.hitPos += i == 0 ? vec3(0.0) : hitPos * VOXEL2CHUNK;
                result.voxelCoord += uvec3(chunkCoord * VOXEL2CHUNK);
                result.dist += dist;
                // result.voxel = result.dist > LOD_DISTANCE ? brickmap.lodColor : result.voxel; // Adjust for LOD
                return result;
            }
        }

        // Move to the next brickmap in the direction of the smallest distance
        if (tMax.x < tMax.y && tMax.x < tMax.z) {
            tMax.x += tDelta.x; // Move along X
            chunkCoord.x += step.x;
        } else if (tMax.y < tMax.z) {
            tMax.y += tDelta.y; // Move along Y
            chunkCoord.y += step.y;
        } else {
            tMax.z += tDelta.z; // Move along Z
            chunkCoord.z += step.z;
        }
    }

    return noHit;
}

vec3 applyFog(vec3 rgb, float distance, vec3 rayDir, vec3 sunDir) {
    // 1. Calculate exponential fog factor (adjust for fog density)
    float fogAmount = 1.0 - exp(-distance * 0.002);

    // 2. Define the sky/miss color (with optional sun glow)
    float sunAmount = max(dot(rayDir, sunDir), 0.0);
    vec3 fogColor = mix(
        vec3(0.5, 0.6, 0.7), // Base blue-grey fog color
        vec3(1.0, 0.9, 0.7), // Warm sun scatter color
        pow(sunAmount, 8.0)
    );

    // 3. Blend the surface color with the fog color
    return mix(rgb, fogColor, fogAmount);
}

float hash3(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}

float hash3i(ivec3 p) {
    uvec3 q = uvec3(p) * uvec3(1597334677U, 3812015801U, 2798796415U);
    uint n = (q.x ^ q.y ^ q.z) * 1597334677U;
    return float(n) * (1.0 / float(0xffffffffU));
}

void main() {
    // Convert camera position to the brick coordinate system.
    vec3 rayChunkOrigin = cameraPos / VOXEL2CHUNK;

    // Convert screen-space to Normalized Device Coordinates (NDC)
    vec2 ndc = (gl_FragCoord.xy / screenSize) * 2.0 - 1.0; // Map to range [-1, 1]

    // NDC position
    vec4 ndcPos = vec4(ndc, 1.0, 1.0); // Homogeneous clip space

    // Transform from NDC to world space using the inverse view-projection matrix
    vec4 worldPos = inverseVP * ndcPos;
    worldPos /= worldPos.w; // Perform perspective divide

    vec3 rayDir = normalize(worldPos.xyz - cameraPos);
    rayDir.x = rayDir.x == 0.0 ? epsilon : rayDir.x;
    rayDir.y = rayDir.y == 0.0 ? epsilon : rayDir.y;
    rayDir.z = rayDir.z == 0.0 ? epsilon : rayDir.z;

    vec3 sunDir = normalize(vec3(0.2, 0.8, 0.3));
    float dist = GRID_DIM * VOXEL2BRICK; // Max distance in voxels
    vec3 color = vec3(0.0);

    RayResult cameraRay = traverseChunkGrid(rayOrigin, rayDir, 64);
    if (cameraRay.hit) {
        Material material = materials[cameraRay.voxel];

        // Set the ray hit the distance
        dist = cameraRay.dist;

        // Unpack color
        color = unpackColor(material.color);

        // Add material texture variance
        float variation = hash3i(baseCoord + ivec3(cameraRay.voxelCoord));
        color *= (1.0 - material.textureVariance) + (material.textureVariance * variation);

        float diffuse = max(0.0, dot(sunDir, cameraRay.normal));
        float ambient = 0.2;

        // Combine ambient and diffuse
        color = (ambient + diffuse) * color;
    }

    color = applyFog(color, dist, rayDir, sunDir);

    fragment = vec4(color, 1.0);
}

