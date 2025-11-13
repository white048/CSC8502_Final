#version 430 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal; // even if unused, keep for future

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

out vec3 vNormal;
out vec3 vWorldPos;

void main() {
    vec4 worldPos = uModel * vec4(position, 1.0);
    vWorldPos = worldPos.xyz;

    mat3 normalMat = mat3(transpose(inverse(uModel)));
    vNormal = normalize(normalMat * normal);

    gl_Position = uProj * uView * worldPos;
}
