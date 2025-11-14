#version 330 core
in vec4 fragColor;
in vec2 fragTexCoord;

uniform sampler2D diffuseTex;

// Sun / Moon directional lighting for island and other vertex-color geometry (Stage K2)
uniform vec3 uSunDir;       // Direction from origin towards sun
uniform vec3 uSunColor;     // Warm sun color
uniform float uSunIntensity;
uniform vec3 uMoonDir;      // Direction from origin towards moon
uniform vec3 uMoonColor;    // Cool moon color
uniform float uMoonIntensity;

out vec4 fragOutput;

void main() {
    // Sample the texture
    vec4 texColor = texture(diffuseTex, fragTexCoord);

    // Fix alpha channel if needed
    if (texColor.a < 0.01)
        texColor.a = 1.0;

    // Base color
    vec3 baseColor = texColor.rgb;

    // [STAGE-K2] Simple directional diffuse + specular from sun and moon.
    // Use a constant upward normal to approximate lighting for the floating island.
    vec3 N = vec3(0.0, 1.0, 0.0);

    vec3 sunL = normalize(uSunDir);
    vec3 moonL = normalize(uMoonDir);

    float NdotSun = max(dot(N, sunL), 0.0);
    float NdotMoon = max(dot(N, moonL), 0.0);

    // Cheap specular term based on N·L only (no view dependency)
    float sunSpec = pow(NdotSun, 32.0);
    float moonSpec = pow(NdotMoon, 16.0);

    vec3 ambient = baseColor * 0.4;
    vec3 sunDiffuse = baseColor * uSunColor * NdotSun * uSunIntensity;
    vec3 moonDiffuse = baseColor * uMoonColor * NdotMoon * uMoonIntensity;
    vec3 sunSpecular = uSunColor * sunSpec * uSunIntensity;
    vec3 moonSpecular = uMoonColor * moonSpec * uMoonIntensity;

    vec3 litColor = ambient + sunDiffuse + moonDiffuse + sunSpecular + moonSpecular;

    fragOutput = vec4(litColor, texColor.a);
}
