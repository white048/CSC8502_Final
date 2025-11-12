#version 330 core
out vec4 FragColor;

in vec3 vDir;

uniform samplerCube uSkybox;
uniform int uSkyboxDebug; // [FIX] 0=normal, 1=pure magenta for debugging (F6 visibility)

void main() {
    // [FIX] Debug branch to verify shader is active
    if (uSkyboxDebug == 1) {
        FragColor = vec4(1.0, 0.0, 1.0, 1.0); // Pure magenta
        return;
    }

    // Normal skybox rendering (no tone mapping)
    vec3 color = texture(uSkybox, normalize(vDir)).rgb;
    FragColor = vec4(color, 1.0);
}
