#version 330 core
in vec4 fragColor;
in vec2 fragTexCoord;

out vec4 fragOutput;

uniform sampler2D u_Texture;
uniform bool u_UseTexture;

void main() {
    if (u_UseTexture) {
        // Sample texture and multiply by vertex color
        vec4 texColor = texture(u_Texture, fragTexCoord);
        fragOutput = texColor * fragColor;
    } else {
        // Just use vertex color
        fragOutput = fragColor;
    }
}
