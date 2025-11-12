#version 330 core
layout(location = 0) in vec3 aPos;

out vec3 vDir;

uniform mat4 uProj;
uniform mat4 uView;

void main() {
    vDir = aPos;
    vec4 pos = uProj * uView * vec4(aPos, 1.0);
    gl_Position = pos.xyww; // Trick: z/w will always be 1.0 (far plane)
}
