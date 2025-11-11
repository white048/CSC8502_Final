#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec4 colour;
layout(location = 2) in vec2 texCoord;
layout(location = 3) in vec3 normal;

out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;
out vec2 fragTexCoord;

uniform mat4 modelMatrix;
uniform mat4 viewMatrix;
uniform mat4 projMatrix;

void main() {
    // Transform position to world space
    vec4 worldPos = modelMatrix * vec4(position, 1.0);
    fragPos = worldPos.xyz;

    // Transform normal to world space (use normal matrix for non-uniform scaling)
    fragNormal = mat3(transpose(inverse(modelMatrix))) * normal;

    // Pass through color and texcoord
    fragColor = colour;
    fragTexCoord = texCoord;

    // Final position
    gl_Position = projMatrix * viewMatrix * worldPos;
}
