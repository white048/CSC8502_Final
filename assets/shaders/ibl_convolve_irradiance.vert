#version 330 core

layout(location = 0) in vec3 position;

out vec3 localPos;

uniform mat4 projMatrix;
uniform mat4 viewMatrix;

void main() {
    localPos = position;
    gl_Position = projMatrix * viewMatrix * vec4(localPos, 1.0);
}
