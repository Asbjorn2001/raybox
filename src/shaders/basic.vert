#version 460

in vec3 vPos;
in vec3 vCol;
uniform mat4 mvp;
out vec3 color;

void main() {
    gl_Position = mvp * vec4(vPos, 1.0);
    color = vCol;
};
