#version 330 core
in vec4 fragColor;
in vec2 fragTexCoord;

uniform sampler2D diffuseTex;

out vec4 fragOutput;

void main() {
    // Sample the texture
    vec4 texColor = texture(diffuseTex, fragTexCoord);

    // Fix alpha channel if needed
    if(texColor.a < 0.01)
        texColor.a = 1.0;

    // Output texture color
    fragOutput = texColor;
}
