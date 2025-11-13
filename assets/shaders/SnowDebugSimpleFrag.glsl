#version 430 core

out vec4 fragColor;

void main() {
    // Pure magenta, fully opaque, guaranteed to be visible
    fragColor = vec4(1.0, 0.0, 1.0, 1.0);
}
