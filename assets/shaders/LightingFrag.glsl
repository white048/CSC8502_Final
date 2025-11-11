#version 330 core
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;
in vec2 fragTexCoord;

out vec4 fragOutput;

// Phong lighting parameters
uniform vec3 u_LightPos;
uniform vec3 u_LightColor;
uniform vec3 u_ViewPos;
uniform float u_Shininess;
uniform bool u_LightingEnabled;

void main() {
    if (!u_LightingEnabled) {
        // No lighting - just use vertex color
        fragOutput = fragColor;
        return;
    }

    // Normalize interpolated normal
    vec3 norm = normalize(fragNormal);

    // Ambient
    float ambientStrength = 0.2;
    vec3 ambient = ambientStrength * u_LightColor;

    // Diffuse
    vec3 lightDir = normalize(u_LightPos - fragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * u_LightColor;

    // Specular
    vec3 viewDir = normalize(u_ViewPos - fragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), u_Shininess);
    vec3 specular = spec * u_LightColor;

    // Combine lighting with base color
    vec3 result = (ambient + diffuse + specular) * fragColor.rgb;
    fragOutput = vec4(result, fragColor.a);
}
