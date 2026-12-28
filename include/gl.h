#pragma once

#include <common.h>
#include <glad/glad.h>

std::optional<GLuint> create_program(
    std::optional<std::string> vertexShaderText = std::nullopt,
    std::optional<std::string> fragmentShaderText = std::nullopt,
    std::optional<std::string> geometryShaderText = std::nullopt
);

bool compile_shader(GLuint shader, const std::string& shaderText);

GLuint generate_vao(
    const std::vector<glm::vec3>& vertices
); 

GLuint generate_vao(
    const std::vector<glm::vec3>& vertices,
    const std::vector<GLuint>& indices
);

GLuint generate_vao(
    const std::vector<glm::vec3>& vertices,
    const std::vector<GLuint>& indices,
    const std::vector<glm::vec3>& colors
); 

static const std::vector<glm::vec3> screenQuad = {
    {1.0, 1.0, 1.0}, {-1.0, 1.0, 1.0}, {-1.0, -1.0, 1.0},
    {1.0, -1.0, 1.0}, {1.0, 1.0, 1.0}, {-1.0, -1.0, 1.0},
};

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
