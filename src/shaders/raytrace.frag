#version 460 core

// Outputs
// layout(location = 0) out vec3 position;
// layout(location = 1) out vec3 normal;
// layout(location = 2) out uint voxel;
out vec4 fragment;

// Camera uniforms
uniform mat4 inverseVP;
uniform vec3 cameraPos;
uniform vec2 screenSize;

// Constants
const uint GRID_DIM = 32;
const uint BRICK_DIM = 8;
const uint BITSET_SIZE = 512 / 32;

struct Brickmap {
    uint solidMask[BITSET_SIZE];
    uint voxelPointer;
    uint lodColor;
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

uint positionToIndex(vec3 position, uint dim) {
    return uint(position.z + dim * (position.y + dim * position.x));
}

uint getBrickIndex(uint brickPointer) {
    return brickPointer >> 8;
}

uint getBrickLod(uint brickPointer) {
    return brickPointer >> 8;
}

bool hasGeometry(uint brickPointer) {
    return (brickPointer & 1u) != 0;
}

bool isLoaded(uint brickPointer) {
    return (brickPointer & 2u) != 0;
}

uint getVoxel(uint byteIndex) {
    uint wordIndex = byteIndex >> 2u;          // byteIndex / 4
    uint bitShift  = (byteIndex & 3u) << 3u;   // (byteIndex % 4) * 8
    return (voxels[wordIndex] >> bitShift) & 0xFFu;
}

bool isSolid(Brickmap brickmap, vec3 voxelCoord) {
    uint bitPos = positionToIndex(voxelCoord, BRICK_DIM);
    return (brickmap.solidMask[bitPos / 32u] & (1u << (bitPos % 32))) != 0;
}

struct RayData {
    bool hit;
    vec3 hitPos;
    vec3 gridCoord;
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

    float epsilon = 0.00001;
    for (int i = 0; i < maxSteps; i++) {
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

            RayData data = {true, hitPos, voxelCoord, normal};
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

        if (voxelCoord.x < 0 || voxelCoord.x >= BRICK_DIM ||
            voxelCoord.y < 0 || voxelCoord.y >= BRICK_DIM ||
            voxelCoord.z < 0 || voxelCoord.z >= BRICK_DIM) {
            break;
        }
    }

    RayData data = {false, vec3(0.0), vec3(0.0), vec3(0.0)};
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

    float epsilon = 0.00001;
    for (int i = 0; i < maxSteps; i++) {
        uint brickPointer = brickGrid[positionToIndex(brickCoord, GRID_DIM)];
        bool loaded = isLoaded(brickPointer);
        if (hasGeometry(brickPointer)) {
            tMax -= tDelta;
            vec3 hitPos = rayOrigin;
            vec3 normal = vec3(0.0);
            if (tMax.x >= tMax.y && tMax.x >= tMax.z) {
                normal = vec3(-step.x, 0.0, 0.0); // X-axis normal
                hitPos += rayDir * tMax.x;
            } else if (tMax.y >= tMax.z) {
                normal = vec3(0.0, -step.y, 0.0); // Y-axis normal
                hitPos += rayDir * tMax.y;
            } else {
                normal = vec3(0.0, 0.0, -step.z); // Z-axis normal
                hitPos += rayDir * tMax.z;
            }
            if (!loaded) {
                hitPos = hitPos * BRICK_DIM + normal * epsilon;
                return RayData(true, hitPos, brickCoord, normal);
            }

            // vec3 voxelOrigin = (hitPos - brickCoord) * BRICK_DIM;
            // Brickmap brickmap = brickmaps[getBrickIndex(brickPointer)];
            // RayData data = traverseBrickmap(voxelOrigin, rayDir, brickmap, 64);
            // if (data.hit) {
            //     return data;
            // }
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

        if (brickCoord.x < 0 || brickCoord.x >= GRID_DIM ||
            brickCoord.y < 0 || brickCoord.y >= GRID_DIM ||
            brickCoord.z < 0 || brickCoord.z >= GRID_DIM) {
            break;
        }
    }

    return RayData(false, vec3(0.0), vec3(0.0), vec3(0.0));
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

    vec3 rayDir = normalize(worldPos.xyz);
    // fragment = vec4(rayDir, 1.0);
    // fragment = vec4(normalize(rayOrigin), 1.0);

    RayData cameraRay = traverseBrickGrid(rayOrigin, rayDir, 256);
    if (cameraRay.hit) {
        fragment = vec4(1.0);
    } else {
        fragment = vec4(0.0);
    }
}

