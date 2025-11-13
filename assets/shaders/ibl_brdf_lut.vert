#version 330 core

layout(location = 0) in vec3 position;

out vec2 fragTexCoord;

void main() {
    // Map position [-1, 1] to texcoord [0, 1]
    fragTexCoord = position.xy * 0.5 + 0.5;
    gl_Position = vec4(position, 1.0);
}
