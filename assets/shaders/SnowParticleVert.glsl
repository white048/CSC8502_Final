#version 330 core

// STAGE E: Billboard particle vertex shader (restored from Stage D)

// Vertex attributes for quad (local offset)
layout(location = 0) in vec3 position;    // Local quad position (-0.5 to 0.5)
layout(location = 1) in vec2 texCoord;    // Texture coordinates (0 to 1)

// Output to fragment shader
out vec2 v_TexCoord;

// Uniforms
uniform mat4 viewMatrix;
uniform mat4 projMatrix;
uniform vec3 particlePos;  // World position of this particle
uniform float snowSize;    // Size of the particle

void main() {
    // Extract camera right and up vectors from view matrix
    vec3 right = normalize(vec3(viewMatrix[0][0], viewMatrix[1][0], viewMatrix[2][0]));
    vec3 up    = normalize(vec3(viewMatrix[0][1], viewMatrix[1][1], viewMatrix[2][1]));

    // Billboard: construct world position facing camera
    vec3 worldPos = particlePos
                  + right * position.x * snowSize
                  + up    * position.y * snowSize;

    // Transform to clip space
    gl_Position = projMatrix * viewMatrix * vec4(worldPos, 1.0);

    // Pass texture coordinates to fragment shader
    v_TexCoord = texCoord;
}
