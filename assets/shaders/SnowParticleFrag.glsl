#version 330 core

in vec2 v_TexCoord;
out vec4 fragColor;

uniform sampler2D snowTex;

void main() {
    vec4 texColor = texture(snowTex, v_TexCoord);

    // Discard fully transparent pixels
    if (texColor.a < 0.1) {
        discard;
    }

    // DEBUG: Use bright white with texture alpha for visibility testing
    fragColor = vec4(1.0, 1.0, 1.0, texColor.a);
}
