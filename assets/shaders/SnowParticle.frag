#version 430 core

out vec4 FragColor;

void main() {
    // circular alpha in the point sprite
    vec2 coord = gl_PointCoord * 2.0 - 1.0;
    float r2 = dot(coord, coord);
    if (r2 > 1.0) {
        discard;
    }

    float alpha = 1.0 - r2;
    vec3 snowColor = vec3(1.0);

    FragColor = vec4(snowColor, alpha);
}
