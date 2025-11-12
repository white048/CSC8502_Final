#version 330 core
in vec3 vDir;
out vec4 FragColor;

uniform samplerCube uSkybox;

void main() {
    vec3 color = texture(uSkybox, normalize(vDir)).rgb;
    FragColor = vec4(color, 1.0);
}
