#version 460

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
uniform uint BITSET_SIZE;
uniform uint GRID_DIM;

struct Brickmap {
    uint solidMask[BITSET_SIZE];
    uint voxelPointer;
    uint lodColor;
};

layout(std460, binding = 0) buffer brickmapBuffer {
    Brickmap brickmaps[]
};

layout(std460, binding = 1) buffer brickGridBuffer {
    uint brickGrid[]
};

uint getBrickIndex(uint brickPointer) {
    return brickPointer >> 8;
}

uint getBrickLod(uint brickPointer) {
    return brickPointer >> 8;
}

bool hasGeometry(uint brickPointer) {
    return brickPointer & 1u
}

bool isLoaded(uint brickPointer) {
    return brickPointer & 2u
}

layout(std460 binding = 2) buffer voxelBuffer {
    uint voxels[]
};

uint getVoxel(uint byteIndex) {
    uint wordIndex = byteIndex >> 2u;          // byteIndex / 4
    uint bitShift  = (byteIndex & 3u) << 3u;   // (byteIndex % 4) * 8
    return (voxels[wordIndex] >> bitShift) & 0xFFu;
}

uint positionToIndex(ivec3 position) {
    return position.z + GRID_DIM * (position.y + GRID_DIM * position.x);
}

struct RayData {
    bool hit;
    vec3 hitPos;
    vec3 normal;
    uint voxel;
};

// Trace ray through the world using origin and direction
RayData traceRay(vec3 rayOrigin, vec3 rayDir, uint maxSteps, bool ignoreTransparent) {
    vec3 step = sign(rayDir);
    vec3 voxelPos = floor(rayOrigin);
    vec3 tDelta = abs(1.0 / rayDir);
    vec3 tMax;
    for (int i = 0; i < 3; i++) {
        if (rayDir[i] < 0) {
            tMax[i] = (rayOrigin[i] - voxelPos[i]) * tDelta[i];
        } else {
            tMax[i] = (voxelPos[i] + 1 - rayOrigin[i]) * tDelta[i];
        }
    }
    for (int i = 0; i < maxSteps; i++) {
        uint voxel = positionToVoxel(voxelPos);
        if (voxel != 0 && !(ignoreTransparent && voxel == 9)) { // 9 is water
            float epsilon = 0.0001;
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

            RayData data = {true, hitPos, normal, voxel};
            return data;
        }

        // Move to the next voxel in the direction of the smallest distance
        if (tMax.x < tMax.y && tMax.x < tMax.z) {
            tMax.x += tDelta.x; // Move along X
            voxelPos.x += step.x;
        } else if (tMax.y < tMax.z) {
            tMax.y += tDelta.y; // Move along Y
            voxelPos.y += step.y;
        } else {
            tMax.z += tDelta.z; // Move along Z
            voxelPos.z += step.z;
        }

        if (voxelPos.x < 0 || voxelPos.x >= worldLen ||
            voxelPos.y < 0 || voxelPos.y >= worldLen ||
            voxelPos.z < 0 || voxelPos.z >= worldLen) {
            break;
        }
    }

    RayData data = {false, vec3(0.0), vec3(0.0), 0};
    return data;
}

void main() {
    vec3 rayOrigin = cameraPos;

    // Convert screen-space to Normalized Device Coordinates (NDC)
    vec2 ndc = (gl_FragCoord.xy / screenSize) * 2.0 - 1.0; // Map to range [-1, 1]

    // NDC position
    vec4 ndcPos = vec4(ndc, 1.0, 1.0); // Homogeneous clip space

    // Transform from NDC to world space using the inverse view-projection matrix
    vec4 worldPos = inverseVP * ndcPos;
    worldPos /= worldPos.w; // Perform perspective divide

    vec3 rayDir = normalize(worldPos.xyz);

    RayData cameraRay = traceRay(rayOrigin, rayDir, 512, false);
    if (cameraRay.hit) {
        position = cameraRay.hitPos;
        normal = cameraRay.normal;
        voxel = cameraRay.voxel;
    } else {
        position = vec3(0.0);
        normal = vec3(0.0);
        voxel = 0;
    }
}

