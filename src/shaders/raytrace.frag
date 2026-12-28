#version 460 core

// Outputs
// layout(location = 0) out vec3 position;
// layout(location = 1) out vec3 normal;
// layout(location = 2) out uint voxel;
out vec4 fragment;
// TODO: Add chunk geometry grid for faster traversal
// TODO: Create fog for unloaded brickmaps
// TODO: Apply post-processing pass for unloaded brickmaps
// TODO: Create texture for materials

// Camera uniforms
uniform mat4 inverseVP;
uniform vec3 cameraPos;
uniform vec2 screenSize;

// Constants
uniform uint GRID_DIM;

const uint BRICK_DIM = 8;
const uint BITSET_SIZE = 512 / 32;
const uint LOD_DISTANCE = 96; // Meassured in brickmaps
const float epsilon = 1e-9;

struct Brickmap {
    uint solidMask[BITSET_SIZE];
    uint voxelPointer;
    uint lodColor;
};

struct Material {
    uint color;
    float reflectivity;
    float shininess;
};

layout(std430, binding = 0) buffer brickmapBuffer {
    Brickmap brickmaps[];
};

layout(std430, binding = 1) buffer brickGridBuffer {
    uint brickGrid[];
};

layout(std430, binding = 2) buffer voxelBuffer {
    uint voxels[];
};

layout(std430, binding = 3) buffer feedbackBuffer {
    uint count;
    uint brickIndices[];
};

layout(std430, binding = 4) buffer requestFlagsBuffer {
    uint requested[];
};

layout(std430, binding = 5) buffer materialBuffer {
    Material materials[];
};

uint coord2index(vec3 coord, uint dim) {
    return uint(coord.z + dim * (coord.y + dim * coord.x));
}

vec3 unpackColor(uint color) {
    return unpackUnorm4x8(color).abg;
}

uint getBrickIndex(uint brickPointer) {
    return brickPointer >> 8;
}

bool hasGeometry(uint brickPointer) {
    return (brickPointer & 1u) != 0;
}

bool isLoaded(uint brickPointer) {
    return (brickPointer & 2u) != 0;
}

// Count the number of bits up to the given bit position in the given words.
uint count2pos(uint words[BITSET_SIZE], uint bitPos) {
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

bool isSolid(Brickmap brickmap, vec3 voxelCoord) {
    uint bitPos = coord2index(voxelCoord, BRICK_DIM);
    return (brickmap.solidMask[bitPos / 32u] & (1u << (bitPos % 32))) != 0;
}

void requestBrickmap(ivec3 brickCoord) {
    uint bitPos = coord2index(brickCoord, GRID_DIM);

    uint word = bitPos / 32u;
    uint bit = 1u << (bitPos % 32u);

    uint previous = atomicOr(requested[word], bit);

    if ((previous & bit) != 0u)
        return;

    uint index = atomicAdd(count, 1u);
    if (index < brickIndices.length()) {
        brickIndices[index] = bitPos;
    } else {
        atomicAnd(requested[word], ~bit);
    }
}

struct RayData {
    bool hit;
    vec3 hitPos;
    vec3 gridCoord;
    uint color;
    vec3 normal;
};

RayData traverseBrickmap(vec3 rayOrigin, vec3 rayDir, Brickmap brickmap, uint maxSteps) {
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

    for (int i = 0; i < maxSteps; i++) {
        if (any(lessThan(voxelCoord, vec3(0.0))) ||
            any(greaterThanEqual(voxelCoord, vec3(BRICK_DIM)))) break;

        if (isSolid(brickmap, ivec3(voxelCoord))) {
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

            uint bitPos = coord2index(voxelCoord, BRICK_DIM);
            uint voxelOffset = count2pos(brickmap.solidMask, bitPos);
            uint voxel = getVoxel(brickmap.voxelPointer + voxelOffset);
            RayData data = {true, hitPos, voxelCoord, materials[voxel].color, normal};
            return data;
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

    RayData data = {false, vec3(0.0), vec3(0.0), 0, vec3(0.0)};
    return data;
}

RayData traverseBrickGrid(vec3 rayOrigin, vec3 rayDir, uint maxSteps) {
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

    for (int i = 0; i < maxSteps; i++) {
        if (any(lessThan(brickCoord, vec3(0.0))) ||
            any(greaterThanEqual(brickCoord, vec3(GRID_DIM)))) break;

        uint brickPointer = brickGrid[coord2index(brickCoord, GRID_DIM)];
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

            // Unloaded with geometry is treated as a hit on the brickmap
            if (!loaded) {
                requestBrickmap(ivec3(brickCoord));
                hitPos = hitPos * BRICK_DIM + normal * epsilon;
                return RayData(true, hitPos, brickCoord, brickPointer, normal);  // Brickpointer stores the LOD color
            }

            // Get the brickmap at the loaded pointer
            Brickmap brickmap = brickmaps[getBrickIndex(brickPointer)];

            // Check if hit is out of LOD distance
            if (distance(rayOrigin, hitPos) > LOD_DISTANCE) {
                hitPos = hitPos * BRICK_DIM + normal * epsilon;
                return RayData(true, hitPos, brickCoord, brickmap.lodColor, normal);
            }

            vec3 voxelOrigin = i == 0 ? (rayOrigin - brickCoord) * BRICK_DIM
                : (hitPos - brickCoord) * BRICK_DIM;

            voxelOrigin = clamp(voxelOrigin, vec3(0.0), vec3(BRICK_DIM - 1e-6));

            RayData data = traverseBrickmap(voxelOrigin, rayDir, brickmap, 64);
            if (data.hit) {
                data.hitPos += i == 0 ? vec3(0.0) : hitPos * BRICK_DIM;
                return data;
            }
        } else if (!loaded) { // Load unloaded brickmaps
            requestBrickmap(ivec3(brickCoord));
            return RayData(false, vec3(0.0), vec3(0.0), 0, vec3(0.0));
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

    return RayData(false, vec3(0.0), vec3(0.0), 0, vec3(0.0));
}

vec3 applyFog(vec3 rgb, float distance, vec3 rayDir, vec3 sunDir) {
    // 1. Calculate exponential fog factor (adjust 0.02 for fog density)
    float fogAmount = 1.0 - exp(-distance * 0.01);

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

void main() {
    // Convert camera position to the brick coordinate system.
    vec3 rayOrigin = cameraPos / BRICK_DIM;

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

    vec3 color = vec3(0.0);

    float d = GRID_DIM; // Set to max distance

    RayData cameraRay = traverseBrickGrid(rayOrigin, rayDir, 512);
    if (cameraRay.hit) {
        vec3 voxelColor = unpackColor(cameraRay.color);
        float diffuse = max(0.0, dot(sunDir, cameraRay.normal));
        float ambient = 0.2;
        d = distance(cameraPos, cameraRay.hitPos) / BRICK_DIM;
        color = (ambient + diffuse) * voxelColor;
    }

    color = applyFog(color, d, rayDir, sunDir);

    fragment = vec4(color, 1.0);
}

