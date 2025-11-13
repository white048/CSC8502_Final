#version 330 core

layout(location = 0) in vec3 position;
layout(location = 3) in vec3 normal;

out vec3 fragNormal;

uniform mat4 modelMatrix;
uniform mat4 viewMatrix;
uniform mat4 projMatrix;

void main() {
    // Transform position
    gl_Position = projMatrix * viewMatrix * modelMatrix * vec4(position, 1.0);

    // Transform normal to world space (use normal matrix for non-uniform scaling)
    mat3 normalMatrix = mat3(transpose(inverse(modelMatrix)));
    fragNormal = normalize(normalMatrix * normal);
}
