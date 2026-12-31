#include <cstdlib>
#define GLFW_INCLUDE_NONE

#include <GLFW/glfw3.h>
#include <world.h>
#include <gl.h>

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

struct Camera {
    glm::vec3 position;
    glm::vec3 look_at; 
    glm::vec3 up{0.0, 1.0, 0.0};
    
    float fov; // Field of view in radians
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
        float halfPi = 3.14 / 2;
        pitch = std::clamp(pitch + d_pitch, -halfPi, halfPi);
    };

    void move(glm::vec3 dp) {
        position += dp;
    }
};

int main() {
    glfwSetErrorCallback(error_callback);
    if (!glfwInit()) {
        std::cerr << "GLFW initialization failed\n";
        return EXIT_FAILURE;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(640, 480, "My Title", NULL, NULL);
    if (!window) {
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

    Player player = { glm::vec3{-1000.0, 20.0, 200.0}, 0.0, 0.0 };
    // Player player = { glm::vec3{0.0, 0.0, 0.0}, 0.0, 0.0 };
    World world{VoxelCoord3D(player.position)};

    GLuint screenVao = generate_vao(screenQuad);

    // Fetch shader text
    const std::string vertexShaderText = utils::file2string("src/shaders/raytrace.vert");
    const std::string fragmentShaderText = utils::file2string("src/shaders/raytrace.frag");

    // Compile and link program
    auto programResult = create_program(vertexShaderText, fragmentShaderText);
    if (!programResult) return EXIT_FAILURE;
    GLuint program = *programResult;

    // Use program and set uniforms
    glUseProgram(program);

    const GLint inverseVPLocation = glGetUniformLocation(program, "inverseVP");
    const GLint cameraPosLocation = glGetUniformLocation(program, "cameraPos");
    const GLint screenSizeLocation = glGetUniformLocation(program, "screenSize");
    const GLint baseCoordLocation = glGetUniformLocation(program, "baseCoord");
    const GLint chunk2worldLocation = glGetUniformLocation(program, "CHUNK2WORLD");

    double nextLogTime = 0.0;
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

        float forward = 0.0; float right = 0.0; float up = 0.0;
        if (keydown[GLFW_KEY_W])
            forward -= 0.1;
        if (keydown[GLFW_KEY_S])
            forward += 0.1;
        if (keydown[GLFW_KEY_A])
            right -= 0.1;
        if (keydown[GLFW_KEY_D])
            right += 0.1;
        if (keydown[GLFW_KEY_SPACE])
            up += 0.1;
        if (keydown[GLFW_KEY_LEFT_SHIFT])
            up -= 0.1;

        auto view_dir = player.view_dir();
        Camera camera = {
            .position = player.position,
            .look_at = player.position + view_dir,
            .fov = 3.14 / 2.0,
        };

        auto g = -view_dir;
        glm::vec3 r = glm::cross(camera.up, g);
        glm::vec3 dp = g * forward + r * right + camera.up * up;

        float speed = 10.0;
        player.rotate(pitch, yaw);
        player.move(dp * speed);

        if (glm::any(glm::notEqual(dp, glm::vec3{0.0}))) {
            std::cout << std::format("Position: {}, {}, {}\n", player.position.x, player.position.y, player.position.z);
        }

        world.update(VoxelCoord3D(player.position));

        auto baseCoord = world.base_coord();
        glm::vec3 localCameraPos = camera.position - glm::vec3(world.base_coord().ivec3());
        glm::mat4 v = glm::lookAt(localCameraPos, localCameraPos + view_dir, camera.up);
        glm::mat4 p = glm::perspective(camera.fov, ratio, near, far);
        glm::mat4 inverseVP = glm::inverse(p * v);

        glUniformMatrix4fv(inverseVPLocation, 1, GL_FALSE, (const GLfloat*)&inverseVP); 
        glUniform3fv(cameraPosLocation, 1, (const GLfloat*)&localCameraPos); 
        glUniform2fv(screenSizeLocation, 1, (const GLfloat*)&screenSize); 
        glUniform3iv(baseCoordLocation, 1, (const GLint*)&baseCoord); 

        // Set render distance
        glUniform1ui(chunk2worldLocation, CHUNK2WORLD);

        glBindVertexArray(screenVao);
        glDrawArrays(GL_TRIANGLES, 0, screenQuad.size());

        glfwSwapBuffers(window);
        glfwPollEvents();

        // Logging
        if (nextLogTime - time < 0) {
            // std::cout << std::format("Time: {}s\n", time);
            nextLogTime += 5.0;
        }
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}
