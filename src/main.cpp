#include <bitset>
#include <cstdint>
#include <fstream>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <random>
#include <sstream>
#include <sys/types.h>
#include <unordered_map>
#include <algorithm>
#include <string>
#include <vector>
#define GLFW_INCLUDE_NONE

#include <glm/detail/qualifier.hpp>
#include <glm/ext/vector_float4.hpp>
#include "../include/glad/glad.h"
#include <GLFW/glfw3.h>
#include <glm/vec4.hpp>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <iostream>

void error_callback(int error, const char* description)
{
    std::cerr << "Error: " << description << "\n";
}

bool keydown[GLFW_KEY_LAST];

static void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (action == GLFW_PRESS)
        keydown[key] = true;
    if (action == GLFW_RELEASE)
        keydown[key] = false;
}

static const std::vector<glm::vec3> voxel_vertices = {
    {-0.5, -0.5, -0.5},
    {-0.5, -0.5, 0.5},
    {-0.5, 0.5, -0.5},
    {-0.5, 0.5, 0.5},
    {0.5, -0.5, -0.5},
    {0.5, -0.5, 0.5},
    {0.5, 0.5, -0.5},
    {0.5, 0.5, 0.5},
};

static const std::vector<glm::vec3> voxel_colors = {
    {1.0, 0.0, 0.0},
    {1.0, 0.0, 0.0},
    {0.0, 1.0, 0.0},
    {0.0, 1.0, 0.0},
    {1.0, 0.0, 0.0},
    {1.0, 0.0, 0.0},
    {0.0, 1.0, 0.0},
    {0.0, 1.0, 0.0},
};

static const std::vector<GLuint> voxel_indices = {
    // +X side
    4, 6, 5,
    6, 7, 5,
    
    // -X side
    1, 3, 0,
    3, 2, 0,
    
    // +Z side
    5, 7, 1,
    7, 3, 1,
    
    // -Z side
    0, 2, 4,
    2, 6, 4,
    
    // +Y side
    3, 7, 2,
    7, 6, 2,

    // -Y side
    5, 1, 4,
    1, 0, 4,
};

static const char* vertex_shader_text =
"#version 460\n"
"in vec3 vPos;\n"
"in vec3 vCol;\n"
"uniform mat4 mvp;\n"
"out vec3 color;\n"
"void main()\n"
"{\n"
"    gl_Position = mvp * vec4(vPos, 1.0);\n"
"    color = vCol;\n"
"}\n";
 
static const char* fragment_shader_text =
"#version 460\n"
"in vec3 color;\n"
"out vec4 fragment;\n"
"void main()\n"
"{\n"
"    fragment = vec4(color, 1.0);\n"
"}\n";

GLuint generate_vao(
    const std::vector<glm::vec3>& vertices,
    const std::vector<GLuint>& indices
) {
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    // Generate vertex buffer
    GLuint vertex_vbo;
    glGenBuffers(1, &vertex_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vertex_vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glEnableVertexAttribArray(0);

    // Generate element buffer
    GLuint ibo;
    glGenBuffers(1, &ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);

    return vao;
}

GLuint generate_vao(
    const std::vector<glm::vec3>& vertices,
    const std::vector<GLuint>& indices,
    const std::vector<glm::vec3>& colors
) {
    GLuint vao = generate_vao(vertices, indices);

    // Generate color buffer
    GLuint color_vbo;
    glGenBuffers(1, &color_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, color_vbo);
    glBufferData(GL_ARRAY_BUFFER, colors.size() * sizeof(glm::vec3), colors.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, NULL);
    glEnableVertexAttribArray(1);

    return vao;
}

struct Camera {
    glm::vec3 position;
    glm::vec3 look_at; 
    glm::vec3 up{0.0, 1.0, 0.0};
    
    float fov; // Field of view in radians
};

struct Cube {
    glm::vec3 min;
    glm::vec3 max;
};

struct Ray {
    glm::vec3 pos;
    glm::vec3 dir;
};

float project_cube(Cube cube, Ray ray) {
    auto d = ray.dir;
    auto min = ray.pos - cube.min;
    auto max = cube.max - ray.pos;

    float tx = min.x / -d.x;
    float ty = min.y / -d.y;
    float tz = min.z / -d.z;
    float t_in = std::max({tx, ty, tz, 0.0f});

    tx = max.x / d.x;
    ty = max.y / d.y;
    tz = max.z / d.z;
    float t_out = std::min({tx, ty, tz, 1.0f});

    return t_in;
}

struct Voxel {
    Voxel(uint8_t v = 0) : value(v) {}
    uint8_t value;
};


// Number of brick maps per chunk per axis
const int CHUNK_DIM = 4; 

// Number of chunks per axis
const int CHUNK_GRID_DIM = 8; 

// Number of voxels per brick map per axis
const int BRICK_MAP_DIM = 8;

// Number of brick map per axis
const int BRICK_GRID_DIM = CHUNK_GRID_DIM * CHUNK_DIM;

// Number of voxels per chunk per axis
const int VOXELS_PER_CHUNK_DIM = CHUNK_DIM * BRICK_MAP_DIM;


struct BrickMap {
    const static size_t N = BRICK_MAP_DIM * BRICK_MAP_DIM * BRICK_MAP_DIM;

    std::bitset<N> solidMask;
    std::vector<Voxel> voxels;
    glm::vec3 lodColor; // Level of Detail color
    bool isDirty;
    
    bool add(glm::ivec3 localCoord, Voxel voxel) {
        assert(localCoord.x >= 0 && localCoord.y >= 0 && localCoord.z >= 0);
        assert(localCoord.x < BRICK_MAP_DIM && localCoord.y < BRICK_MAP_DIM && localCoord.z < BRICK_MAP_DIM);

        int position = localCoord.x + localCoord.y * BRICK_MAP_DIM + localCoord.z * BRICK_MAP_DIM * BRICK_MAP_DIM;

        if (solidMask.test(position))
            return false;
        
        auto idx = pos2idx(position);
        voxels.insert(voxels.begin() + idx, voxel);
        solidMask.set(position);
        isDirty = true;

        return true;
    }

    bool remove(glm::ivec3 localCoord) {
        assert(localCoord.x >= 0 && localCoord.y >= 0 && localCoord.z >= 0);
        assert(localCoord.x < BRICK_MAP_DIM && localCoord.y < BRICK_MAP_DIM && localCoord.z < BRICK_MAP_DIM);

        int position = localCoord.x + localCoord.y * BRICK_MAP_DIM + localCoord.z * BRICK_MAP_DIM * BRICK_MAP_DIM;

        if (!solidMask.test(position))
            return false;
        
        auto idx = pos2idx(position);
        voxels.erase(voxels.begin() + idx);
        solidMask.reset(position);
        isDirty = true;

        return true;
    }

    Voxel get(glm::ivec3 localCoord) {
        assert(localCoord.x >= 0 && localCoord.y >= 0 && localCoord.z >= 0);
        assert(localCoord.x < BRICK_MAP_DIM && localCoord.y < BRICK_MAP_DIM && localCoord.z < BRICK_MAP_DIM);

        int position = localCoord.x + localCoord.y * BRICK_MAP_DIM + localCoord.z * BRICK_MAP_DIM * BRICK_MAP_DIM;

        if (!solidMask.test(position))
            return Voxel(0);

        return voxels[pos2idx(position)];
    }

    size_t pos2idx(size_t position) {
        return (solidMask << (N - position)).count();
    }
};

// struct GridPointer {
//     uint32_t value;
//     const static uint32_t loaded_mask = 0b1;
//
//     GridPointer(int v = 0) : value(v) {}
//
//     GridPointer empty() {
//         return GridPointer(0);
//     }
//
//     bool loaded() {
//         return loaded_mask & value;
//     }
//
//     uint32_t lod_color() {
//         return value & ~0xFF;
//     }
//
//     void set_loaded() {
//         value |= loaded_mask;
//     }
//
//     void set_unloaded() {
//         value &= ~loaded_mask;
//     }
// };

struct BrickGrid {
    BrickMap* grid[BRICK_GRID_DIM][BRICK_GRID_DIM][BRICK_GRID_DIM];

    BrickMap* operator[](const glm::ivec3& brickCoord) {
        return grid[brickCoord.x][brickCoord.y][brickCoord.z];
    }
};

BrickGrid brickGrid;


using Chunk = BrickMap*[CHUNK_DIM][CHUNK_DIM][CHUNK_DIM];

Chunk chunkGrid[CHUNK_GRID_DIM][CHUNK_GRID_DIM][CHUNK_GRID_DIM];

// World generation procedure:
// Check player position. Did it move into a new quadrant?
// If yes, update the chunk grid accordingly (consider cache optimization?)
// Update and upload brickGrid indices according to new world center position, potentially loading in new chunks.
// Generate and upload brickMaps according to GPU requests.
// Execute rendering concurrently.
struct World {
    // The world coord that defines the bottom, left, near point in the grid
    glm::ivec3 zeroCoord; 

    // The chunk that this brick coordinate resides in
    glm::ivec3 brick2chunk(glm::ivec3 brickCoord) {
        return brickCoord / CHUNK_DIM;
    }

    // From chunk space to brick space
    glm::ivec3 chunk2brick(glm::ivec3 chunkCoord) {
        return chunkCoord * CHUNK_DIM;
    }

    // The brick that this voxel coordinate resides in
    glm::ivec3 voxel2brick(glm::ivec3 voxelCoord) {
        return voxelCoord / BRICK_MAP_DIM;
    }

    // From brick space to voxel space
    glm::ivec3 brick2voxel(glm::ivec3 brickCoord) {
        return brickCoord * BRICK_MAP_DIM;
    }

    // The chunk that this voxel coordinate resides in
    glm::ivec3 voxel2chunk(glm::ivec3 voxelCoord) {
        return voxelCoord / VOXELS_PER_CHUNK_DIM;
    }

    // From chunk space to voxel space
    glm::ivec3 chunk2voxel(glm::ivec3 chunkCoord) {
        return chunkCoord * VOXELS_PER_CHUNK_DIM;
    }

    // From local voxel coordinate to world voxel coordinate
    glm::ivec3 voxel2world(glm::ivec3 voxelCoord) {
        return zeroCoord + voxelCoord;
    }

    // From world voxel coordinate to local voxel coordinate. 
    glm::ivec3 world2voxel(glm::ivec3 worldCoord) {
        return worldCoord - zeroCoord;
    }

    // Updates the grid center by updating the local zero coord
    // using the formula: z = D * (floor((w + D/2) / D) - WD / 2)
    // where D is the number of voxel on a chunk axis, and WD is the number of chunks on the world axis.
    void set_grid_center(glm::ivec3 worldCenter) {
        zeroCoord = chunk2voxel(voxel2chunk(worldCenter + VOXELS_PER_CHUNK_DIM / 2) - glm::ivec3(CHUNK_DIM / 2));
    }

    bool add(glm::ivec3 worldCoord, Voxel voxel) {
        auto voxelCoord = world2voxel(worldCoord); 
        auto brickCoord = voxel2brick(voxelCoord);
        auto localCoord = voxelCoord - brickCoord * BRICK_MAP_DIM;

        auto brickMap = brickGrid[brickCoord];
        if (brickMap == nullptr) {
            brickMap = new BrickMap();
        }

        return brickMap->add(localCoord, voxel);
    }

    bool remove_voxel(glm::ivec3 worldCoord) {

    }

    Voxel get_voxel(glm::ivec3 worldCoord) {

    }

    void fetch_chunk(glm::ivec3 chunkCoord) {}

    void updateChunkGrid();
};

// Memory stream procedure
// Check for chunks that must be loaded from disk, and start loading.
// Check for birckmap requests from GPU and forward these.
// Check for brickmaps that have been generated, and ready to be (re)uploaded to GPU.
// Keep BrickGrid (pointers) up to date.
struct BrickStream {
    BrickStream() {
        // Example: Upload buffer (CPU -> GPU)
        int size = 256;
        GLuint uploadBuffer;
        GLbitfield uploadFlags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        glCreateBuffers(1, &uploadBuffer);
        glNamedBufferStorage(uploadBuffer, size, nullptr, uploadFlags);
        void* uploadPtr = glMapNamedBufferRange(uploadBuffer, 0, size, uploadFlags);

        // Example: Readback buffer (GPU -> CPU)
        GLuint feedbackBuffer;
        GLbitfield readFlags = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        glCreateBuffers(1, &feedbackBuffer);
        glNamedBufferStorage(feedbackBuffer, size, nullptr, readFlags);
        void* readbackPtr = glMapNamedBufferRange(feedbackBuffer, 0, size, readFlags);
    } 
};

struct Player {
    glm::vec3 position;

    float yaw;
    float pitch;

    glm::vec3 view_dir() {
        glm::mat4 ry = glm::rotate({1}, yaw, glm::vec3{0.0, 1.0, 0.0});
        glm::mat4 rx = glm::rotate({1}, pitch, glm::vec3{1.0, 0.0, 0.0});
        return ry * rx * glm::vec4{0.0, 0.0, -1.0, 1.0};
    }

    void rotate(float d_pitch=0.0, float d_yaw=0.0) {
        yaw += d_yaw;
        pitch += d_pitch;
    };

    void move(glm::vec3 dp) {
        position += dp;
    }
};

// A 3D grid for developing voxel sculptures.
struct Grid3D {

};

std::string file2string(const std::string filePath) {
    std::ifstream file(filePath);

    if (!file.is_open())
        std::cerr << "Error: Could not open the file.\n";

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

int main() {
    glfwSetErrorCallback(error_callback);
    if (!glfwInit()) {
        std::cerr << "GLFW initialization failed\n";
        return EXIT_FAILURE;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(640, 480, "My Title", NULL, NULL);
    if (!window)
    {
        // Window or OpenGL context creation failed
        std::cerr << "Window initialization failed\n";
        return EXIT_FAILURE;
    }

    glfwSetKeyCallback(window, key_callback);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "GLAD initialization failed\n";
        return EXIT_FAILURE;
    }

    glCullFace(GL_BACK);
    glEnable(GL_CULL_FACE);

    Player player = { glm::vec3{0.0}, 0.0, 0.0 };

    GLuint vao = generate_vao(voxel_vertices, voxel_indices, voxel_colors);
    SceneNode root_node = {};
    SceneNode voxel_node = SceneNode{.position = {0.0, 0.0, -10.0}, .vao = vao, .index_count = voxel_indices.size() };
    root_node.children.push_back(&voxel_node);

    // Compile shaders
    const GLuint vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex_shader, 1, &vertex_shader_text, NULL);
    glCompileShader(vertex_shader);
 
    const GLuint fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment_shader, 1, &fragment_shader_text, NULL);
    glCompileShader(fragment_shader);
 
    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glLinkProgram(program);

    const GLint mvp_location = glGetUniformLocation(program, "mvp");

    while (!glfwWindowShouldClose(window)) {
        double time = glfwGetTime();

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        float ratio = width / (float)height;
        float near = 1.0; float far = 50.0;

        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT);

        float yaw = 0.0;
        if (keydown[GLFW_KEY_RIGHT])
            yaw -= 0.1; 
        if (keydown[GLFW_KEY_LEFT])
            yaw += 0.1;

        float forward = 0.0; float right = 0.0;
        if (keydown[GLFW_KEY_W])
            forward -= 0.1;
        if (keydown[GLFW_KEY_S])
            forward += 0.1;
        if (keydown[GLFW_KEY_A])
            right -= 0.1;
        if (keydown[GLFW_KEY_D])
            right += 0.1;

        auto view_dir = player.view_dir();
        Camera camera = {
            .position = player.position,
            .look_at = player.position + view_dir,
            .fov = 3.14 / 2.0,
        };

        auto g = -view_dir;
        glm::vec3 r = glm::cross(camera.up, g);
        glm::vec3 delta_p = g * forward + r * right;

        player.rotate(0.0, yaw);
        player.move(delta_p);

        glm::mat4 v = glm::lookAt(camera.position, camera.look_at, camera.up);
        glm::mat4 p = glm::perspective(camera.fov, ratio, near, far);

        for(auto node : root_node.children) {
            glm::vec3 axis {1.0, 1.0, 1.0};
            glm::mat4 r = glm::rotate({1}, (float)time, axis);
            glm::mat4 t = glm::translate({1}, node->position);
            glm::mat4 m = t * r;

            glm::mat4 mvp = p * v * m;

            glUseProgram(program);
            glUniformMatrix4fv(mvp_location, 1, GL_FALSE, (const GLfloat*)&mvp);
            glBindVertexArray(node->vao);
            glDrawElements(GL_TRIANGLES, node->index_count, GL_UNSIGNED_INT, NULL);
        }
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}
