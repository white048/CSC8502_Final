#version 430 core

layout(location = 0) in vec3 position;

uniform mat4 uView;
uniform mat4 uProj;

out vec3 vTexDir; // world-space direction for cubemap sampling

void main() {
    // Remove translation from view matrix (keep camera at origin for skybox)
    mat4 viewNoTrans = uView;
    viewNoTrans[3][0] = 0.0;
    viewNoTrans[3][1] = 0.0;
    viewNoTrans[3][2] = 0.0;

    vec4 pos = uProj * viewNoTrans * vec4(position, 1.0);
    gl_Position = pos.xyww; // trick to make depth = 1.0 after perspective divide

    vTexDir = position; // use model-space position as cubemap direction
}
