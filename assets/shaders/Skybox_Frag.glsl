#version 330 core
in vec3 texCoords;
out vec4 fragColor;

uniform samplerCube uSkybox;
uniform float uExposure;
uniform int uToneMappingMode;

const float PI = 3.14159265359;

vec3 tonemapReinhard(vec3 color) {
    return color / (color + vec3(1.0));
}

vec3 tonemapACES(vec3 color) {
    float a = 2.51;
    float b = 0.03;
    float c = 2.43;
    float d = 0.59;
    float e = 0.14;
    return clamp((color * (a * color + b)) / (color * (c * color + d) + e), 0.0, 1.0);
}

vec3 linearToSRGB(vec3 linear) {
    return pow(linear, vec3(1.0 / 2.2));
}

void main() {
    vec3 envColor = texture(uSkybox, texCoords).rgb;

    // Apply exposure
    vec3 color = envColor * uExposure;

    // Apply tone mapping
    if (uToneMappingMode == 0) {
        color = tonemapReinhard(color);
    } else {
        color = tonemapACES(color);
    }

    // Note: If GL_FRAMEBUFFER_SRGB is enabled, no need for manual gamma
    // But skybox can optionally do it for consistency

    fragColor = vec4(color, 1.0);
}
