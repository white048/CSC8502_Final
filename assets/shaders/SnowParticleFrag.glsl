#version 330 core

// STAGE E: Billboard particle fragment shader (restored from Stage D)

in vec2 v_TexCoord;

uniform sampler2D snowTex;

out vec4 fragColor;

void main() {
    // Sample snowflake texture
    vec4 texColor = texture(snowTex, v_TexCoord);

    // Discard fully transparent pixels
    if (texColor.a < 0.1) {
        discard;
    }

    // Output white snowflake with texture alpha
    fragColor = vec4(1.0, 1.0, 1.0, texColor.a * 0.8);  // Slightly transparent
}
