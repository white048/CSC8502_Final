#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 2) in vec2 aTexCoord;
layout(location = 3) in vec3 aNormal;

out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec2 vTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 proj;

void main() {
    // Transform position to world space
    vec4 worldPos = model * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;

    // Transform normal to world space (sphere normal ≈ normalized position)
    vWorldNormal = normalize(mat3(model) * aNormal);

    // Pass through texture coordinates
    vTexCoord = aTexCoord;

    // Final position
    gl_Position = proj * view * worldPos;
}
