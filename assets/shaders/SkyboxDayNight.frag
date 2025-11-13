#version 430 core

in vec3 vTexDir; // from vertex shader: world-space direction for cubemap

out vec4 fragColor;

uniform samplerCube cubeTexDay;
uniform samplerCube cubeTexNight;
uniform float timeOfDay;  // 0.0 = day, 1.0 = night

void main() {
    vec3 dir = normalize(vTexDir);

    vec4 dayColor   = texture(cubeTexDay, dir);
    vec4 nightColor = texture(cubeTexNight, dir);

    // Darken night
    nightColor.rgb *= 0.3;

    // Smooth blend: fully day for timeOfDay < 0.3, fully night for > 0.7
    float blend = smoothstep(0.3, 0.7, timeOfDay);

    fragColor = mix(dayColor, nightColor, blend);
}
