#version 430 core

layout(location = 0) in vec3 inPosition; // world-space snow position

uniform mat4 uView;
uniform mat4 uProj;

// [STAGE-I] control flake size
uniform float uPointSize; // e.g. 6.0

void main() {
    gl_Position = uProj * uView * vec4(inPosition, 1.0);
    gl_PointSize = uPointSize;
}
