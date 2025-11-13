#version 330 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;
layout(location = 2) in vec3 normal;
layout(location = 3) in vec4 tangent;
layout(location = 4) in vec2 texCoord;

out vec3 fragPos;
out vec3 fragNormal;
out vec2 fragTexCoord;
out vec3 fragTangent;
out vec3 fragBitangent;

uniform mat4 modelMatrix;
uniform mat4 viewMatrix;
uniform mat4 projMatrix;

void main() {
    // Transform position to world space
    vec4 worldPos = modelMatrix * vec4(position, 1.0);
    fragPos = worldPos.xyz;

    // Transform normal to world space (use normal matrix to handle non-uniform scaling)
    mat3 normalMatrix = transpose(inverse(mat3(modelMatrix)));
    fragNormal = normalize(normalMatrix * normal);

    // Transform tangent and compute bitangent for normal mapping
    fragTangent = normalize(normalMatrix * tangent.xyz);
    fragBitangent = cross(fragNormal, fragTangent) * tangent.w;

    // Pass through texture coordinates
    fragTexCoord = texCoord;

    // Transform to clip space
    gl_Position = projMatrix * viewMatrix * worldPos;
}
