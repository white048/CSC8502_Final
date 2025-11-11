#version 330 core
in vec2 fragTexCoord;

out vec4 fragOutput;

uniform sampler2D u_ScreenTexture;
uniform int u_PostProcessMode; // 0=none, 1=grayscale, 2=invert

void main() {
    vec4 color = texture(u_ScreenTexture, fragTexCoord);

    if (u_PostProcessMode == 1) {
        // Grayscale
        float gray = dot(color.rgb, vec3(0.299, 0.587, 0.114));
        fragOutput = vec4(vec3(gray), color.a);
    }
    else if (u_PostProcessMode == 2) {
        // Invert
        fragOutput = vec4(1.0 - color.rgb, color.a);
    }
    else {
        // No effect
        fragOutput = color;
    }
}
