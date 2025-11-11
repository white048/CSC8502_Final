#version 330 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec4 colour;
layout(location = 2) in vec2 texCoord;
layout(location = 3) in vec3 normal;
layout(location = 4) in vec4 tangent;

// Output to fragment shader
out vec3 fragPos;          // World-space position
out vec3 fragNormal;       // World-space normal
out vec2 fragTexCoord;     // UV coordinates
out vec4 fragColor;        // Vertex color (fallback)
out mat3 fragTBN;          // Tangent-space to world-space transform

uniform mat4 modelMatrix;
uniform mat4 viewMatrix;
uniform mat4 projMatrix;

void main() {
    // Transform position to world space
    vec4 worldPos = modelMatrix * vec4(position, 1.0);
    fragPos = worldPos.xyz;

    // Transform normal to world space (use normal matrix for non-uniform scaling)
    mat3 normalMatrix = mat3(transpose(inverse(modelMatrix)));
    vec3 N = normalize(normalMatrix * normal);
    fragNormal = N;

    // Transform tangent to world space
    vec3 T = normalize(normalMatrix * tangent.xyz);

    // Re-orthogonalize T with respect to N
    T = normalize(T - dot(T, N) * N);

    // Calculate bitangent (handedness from tangent.w)
    vec3 B = cross(N, T) * tangent.w;

    // Build TBN matrix (tangent space -> world space)
    fragTBN = mat3(T, B, N);

    // Pass through color and texcoord
    fragColor = colour;
    fragTexCoord = texCoord;

    // Final position
    gl_Position = projMatrix * viewMatrix * worldPos;
}
