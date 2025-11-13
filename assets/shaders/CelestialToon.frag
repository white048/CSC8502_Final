#version 430 core

in vec3 vNormal;
in vec3 vWorldPos;

out vec4 fragColor;

uniform vec3 uBaseColor;
uniform vec3 uLightDir;   // normalized direction
uniform vec3 uViewPos;

void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);  // light coming from direction
    float NdotL = max(dot(N, L), 0.0);

    // 2-step toon band
    float step1 = 0.2;
    float step2 = 0.7;
    float toon = 0.0;
    if (NdotL > step2) toon = 1.0;
    else if (NdotL > step1) toon = 0.6;
    else toon = 0.25;

    vec3 color = uBaseColor * toon;
    fragColor = vec4(color, 1.0);
}
