#version 330 core

in vec3 fragNormal;

out vec4 fragOutput;

void main() {
    // Map normal from [-1, 1] to [0, 1] for visualization
    // X -> Red, Y -> Green, Z -> Blue
    vec3 normalColor = fragNormal * 0.5 + 0.5;
    fragOutput = vec4(normalColor, 1.0);
}
