#include "gl.h"

std::optional<GLuint> create_program(
    std::optional<std::string> vertexShaderText,
    std::optional<std::string> fragmentShaderText,
    std::optional<std::string> geometryShaderText
) {
    const GLuint program = glCreateProgram();

    if (vertexShaderText) {
        GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
        if (!compile_shader(vertexShader, *vertexShaderText)) {
            glDeleteProgram(program);
            return std::nullopt;
        }
        glAttachShader(program, vertexShader);
    }

    if (fragmentShaderText) {
        GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
        if (!compile_shader(fragmentShader, *fragmentShaderText)) {
            glDeleteProgram(program);
            return std::nullopt;
        }
        glAttachShader(program, fragmentShader);
    }

    if (geometryShaderText) {
        GLuint geometryShader = glCreateShader(GL_GEOMETRY_SHADER) ;
        if (!compile_shader(geometryShader, *geometryShaderText)) {
            glDeleteProgram(program);
            return std::nullopt;
        }
        glAttachShader(program, geometryShader);
    }

    glLinkProgram(program);

    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked == GL_FALSE) {
        GLint logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);

        std::vector<GLchar> errorLog(logLength);
        glGetProgramInfoLog(program, logLength, &logLength, &errorLog[0]);
        std::cerr << errorLog.data() << std::endl;

        glDeleteProgram(program);

        return std::nullopt;
    }

    return program;
}

bool compile_shader(GLuint shader, const std::string& shaderText) {
    const auto rawText = shaderText.c_str();
    glShaderSource(shader, 1, &rawText, NULL);
    glCompileShader(shader);

    GLint isCompiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &isCompiled);
    if (isCompiled == GL_FALSE) {
        GLint logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);

        std::vector<GLchar> errorLog(logLength);
        glGetShaderInfoLog(shader, logLength, &logLength, &errorLog[0]);
        std::cerr << errorLog.data() << std::endl;

        glDeleteShader(shader);

        return false;
    }
    return true;
}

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
