#include "utils.h"

bool in_bounds(glm::ivec3 v, glm::ivec3 l, glm::ivec3 h) {
    return (v.x >= l.x && v.y >= l.y && v.z >= l.z &&
            v.x <= h.x && v.y <= h.y && v.z <= h.z);
}
