#include <cstdlib>
#define GLFW_INCLUDE_NONE

#include <fstream>
#include <sstream>
#include <GLFW/glfw3.h>
#include "world.h"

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

GLuint generate_vao(
    const std::vector<glm::vec3>& vertices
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

    return vao;
}

GLuint generate_vao(
    const std::vector<glm::vec3>& vertices,
    const std::vector<GLuint>& indices
) {
    GLuint vao = generate_vao(vertices);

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

static const std::vector<glm::vec3> screenQuad = {
    {1.0, 1.0, 1.0}, {-1.0, 1.0, 1.0}, {-1.0, -1.0, 1.0},
    {1.0, -1.0, 1.0}, {1.0, 1.0, 1.0}, {-1.0, -1.0, 1.0},
};

struct SceneNode {
    glm::vec3 position;
    GLuint vao;
    size_t index_count;

    std::vector<SceneNode*> children;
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
    World world{glm::ivec3(0)};
    GLuint screenVao = generate_vao(screenQuad);

    auto brickmap = world.chunks.get({0, 0, 0})->brickmap({0, 0, 0});
    world.gpuStream.upload_brickmap(brickmap, {0, 0, 0});
    world.gpuStream.upload_brickgrid();

    // Compile shaders
    const std::string vertex_shader_text = file2string("src/shaders/raytrace.vert");
    const std::string fragment_shader_text = file2string("src/shaders/raytrace.frag");
    const auto vertex_shader_raw = vertex_shader_text.c_str();
    const auto fragment_shader_raw = fragment_shader_text.c_str();

    // Compile vertex shader
    const GLuint vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex_shader, 1, &vertex_shader_raw, NULL);
    glCompileShader(vertex_shader);
    GLint isCompiled = 0;
    glGetShaderiv(vertex_shader, GL_COMPILE_STATUS, &isCompiled);
    if (isCompiled == GL_FALSE) {
        GLint maxLength = 0;
        glGetShaderiv(vertex_shader, GL_INFO_LOG_LENGTH, &maxLength);

        std::vector<GLchar> errorLog(maxLength);
        glGetShaderInfoLog(vertex_shader, maxLength, &maxLength, &errorLog[0]);
        std::cerr << errorLog.data() << std::endl;
        return EXIT_FAILURE;
    }
 
    // Compile fragment shader
    const GLuint fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment_shader, 1, &fragment_shader_raw, NULL);
    glCompileShader(fragment_shader);
    isCompiled = 0;
    glGetShaderiv(fragment_shader, GL_COMPILE_STATUS, &isCompiled);
    if (isCompiled == GL_FALSE) {
        GLint maxLength = 0;
        glGetShaderiv(fragment_shader, GL_INFO_LOG_LENGTH, &maxLength);

        std::vector<GLchar> errorLog(maxLength);
        glGetShaderInfoLog(fragment_shader, maxLength, &maxLength, &errorLog[0]);
        std::cerr << errorLog.data() << std::endl;
        return EXIT_FAILURE;
    }
 
    // Create program
    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glLinkProgram(program);

    // const GLint mvp_location = glGetUniformLocation(program, "mvp");
    const GLint inverseVPLocation = glGetUniformLocation(program, "inverseVP");
    const GLint cameraPosLocation = glGetUniformLocation(program, "cameraPos");
    const GLint screenSizeLocation = glGetUniformLocation(program, "screenSize");

    const GLint gridDimLocation = glGetUniformLocation(program, "GRID_DIM");
    const GLint brickDimLocation = glGetUniformLocation(program, "BRICK_DIM");
    const GLint bitsetSizeLocation = glGetUniformLocation(program, "BITSET_SIZE");

    glUniform1i(gridDimLocation, BRICK2WORLD);
    glUniform1i(brickDimLocation, VOXEL2BRICK);
    glUniform1i(bitsetSizeLocation, Brickmap::BITSET_SIZE);

    while (!glfwWindowShouldClose(window)) {
        double time = glfwGetTime();

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glm::vec2 screenSize(width, height);
        float ratio = width / (float)height;
        float near = 1.0; float far = 50.0;

        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT);

        float yaw = 0.0;
        float pitch = 0.0;
        if (keydown[GLFW_KEY_RIGHT])
            yaw -= 0.1; 
        if (keydown[GLFW_KEY_LEFT])
            yaw += 0.1;
        if (keydown[GLFW_KEY_DOWN])
            pitch -= 0.1;
        if (keydown[GLFW_KEY_UP])
            pitch += 0.1;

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

        player.rotate(pitch, yaw);
        player.move(delta_p);

        glm::mat4 v = glm::lookAt(camera.position, camera.look_at, camera.up);
        glm::mat4 p = glm::perspective(camera.fov, ratio, near, far);
        glm::mat4 inverseVP = glm::inverse(p * v);

        glUniformMatrix4fv(inverseVPLocation, 1, GL_FALSE, (const GLfloat*)&inverseVP); 
        glUniformMatrix4fv(cameraPosLocation, 1, GL_FALSE, (const GLfloat*)&camera.position); 
        glUniformMatrix4fv(screenSizeLocation, 1, GL_FALSE, (const GLfloat*)&screenSize); 

        glUseProgram(program);
        glBindVertexArray(screenVao);
        glDrawArrays(GL_TRIANGLES, 0, screenQuad.size());

        /* for(auto node : root_node.children) {
            glm::vec3 axis {1.0, 1.0, 1.0};
            glm::mat4 r = glm::rotate({1}, (float)time, axis);
            glm::mat4 t = glm::translate({1}, node->position);
            glm::mat4 m = t * r;

            glm::mat4 mvp = p * v * m;


            glUseProgram(program);
            glUniformMatrix4fv(mvp_location, 1, GL_FALSE, (const GLfloat*)&mvp);
            glBindVertexArray(node->vao);
            glDrawElements(GL_TRIANGLES, node->index_count, GL_UNSIGNED_INT, NULL);
        } */

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}
