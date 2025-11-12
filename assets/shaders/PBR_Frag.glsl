#version 330 core

in vec3 fragPos;
in vec3 fragNormal;
in vec2 fragTexCoord;
in vec4 fragColor;
in mat3 fragTBN;

out vec4 fragOutput;

// Material textures
uniform sampler2D uAlbedoTex;
uniform sampler2D uNormalTex;
uniform sampler2D uMetalTex;
uniform sampler2D uRoughTex;

// PBR parameters
uniform vec3 uCamPos;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform float uLightIntensity;
uniform float uAmbientStrength;

// Rendering parameters
uniform float uExposure;
uniform int uToneMappingMode;  // 0=Reinhard, 1=ACES

// Toggle switches (changed from bool to int to prevent driver optimization)
uniform int uUseNormalMap;
uniform int uUseGamma;
uniform int uLightingEnabled;
uniform int uManualGamma;     // Manual gamma correction (when FRAMEBUFFER_SRGB disabled)
uniform int uInvertGreen;     // Invert normal map G channel (DX ↔ OpenGL) [F8]
uniform int uUseIBL;          // Toggle IBL [F5]

// IBL textures
uniform samplerCube uIrradianceMap;
uniform samplerCube uPrefilterMap;
uniform sampler2D uBRDFLUT;

// PBR constants
const float PI = 3.14159265359;
const vec3 F0_DIELECTRIC = vec3(0.04); // Non-metal base reflectance

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

// sRGB to Linear conversion
vec3 sRGBToLinear(vec3 srgb) {
    return pow(srgb, vec3(2.2));
}

// Linear to sRGB conversion
vec3 linearToSRGB(vec3 linear) {
    return pow(linear, vec3(1.0 / 2.2));
}

// Tone mapping: Reinhard
vec3 tonemapReinhard(vec3 color) {
    return color / (color + vec3(1.0));
}

// Tone mapping: ACES (Narkowicz 2015 approximation)
vec3 tonemapACES(vec3 color) {
    float a = 2.51;
    float b = 0.03;
    float c = 2.43;
    float d = 0.59;
    float e = 0.14;
    return clamp((color * (a * color + b)) / (color * (c * color + d) + e), 0.0, 1.0);
}

// ============================================================================
// PBR BRDF COMPONENTS (Cook-Torrance)
// ============================================================================

// Normal Distribution Function (GGX/Trowbridge-Reitz)
float DistributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH * NdotH;

    float nom = a2;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    denom = PI * denom * denom;

    return nom / max(denom, 0.0001);
}

// Geometry Function (Smith-Schlick GGX)
float GeometrySchlickGGX(float NdotV, float roughness) {
    float r = (roughness + 1.0);
    float k = (r * r) / 8.0; // Direct lighting

    float nom = NdotV;
    float denom = NdotV * (1.0 - k) + k;

    return nom / max(denom, 0.0001);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    float ggx1 = GeometrySchlickGGX(NdotV, roughness);
    float ggx2 = GeometrySchlickGGX(NdotL, roughness);

    return ggx1 * ggx2;
}

// Fresnel Equation (Schlick approximation)
vec3 FresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// ============================================================================
// MAIN PBR LIGHTING
// ============================================================================

vec3 CalculatePBR(vec3 albedo, float metalness, float roughness, vec3 N, vec3 V, vec3 L, vec3 radiance) {
    vec3 H = normalize(V + L);

    // Calculate F0 (surface reflection at zero incidence)
    // Metals use albedo as F0, dielectrics use 0.04
    vec3 F0 = mix(F0_DIELECTRIC, albedo, metalness);

    // Cook-Torrance BRDF
    float NDF = DistributionGGX(N, H, roughness);
    float G = GeometrySmith(N, V, L, roughness);
    vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);

    // Specular component
    vec3 numerator = NDF * G * F;
    float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0);
    vec3 specular = numerator / max(denominator, 0.0001);

    // Diffuse component (energy conservation)
    vec3 kS = F; // Specular contribution
    vec3 kD = vec3(1.0) - kS; // Diffuse contribution
    kD *= 1.0 - metalness; // Metals have no diffuse

    float NdotL = max(dot(N, L), 0.0);

    // Lambert diffuse
    vec3 diffuse = kD * albedo / PI;

    // Final lighting
    return (diffuse + specular) * radiance * NdotL;
}

// ============================================================================
// MAIN FUNCTION
// ============================================================================

void main() {
    // Sample material textures
    vec3 albedoSRGB = texture(uAlbedoTex, fragTexCoord).rgb;
    vec3 albedo = sRGBToLinear(albedoSRGB); // Convert albedo to linear space

    float metalness = texture(uMetalTex, fragTexCoord).r;
    float roughness = texture(uRoughTex, fragTexCoord).r;
    roughness = clamp(roughness, 0.05, 0.95); // Clamp to avoid extremes

    // Calculate normal
    vec3 N;
    if (uUseNormalMap == 1) {
        // Sample normal map (tangent space, OpenGL convention)
        vec3 normalTS = texture(uNormalTex, fragTexCoord).xyz * 2.0 - 1.0;

        // [FIX] F8 green channel inversion
        if (uInvertGreen == 1) {
            normalTS.g = -normalTS.g;
        }

        // Transform to world space using TBN matrix
        N = normalize(fragTBN * normalTS);
    } else {
        N = normalize(fragNormal);
    }

    // View and light directions
    vec3 V = normalize(uCamPos - fragPos);
    vec3 L = normalize(uLightPos - fragPos);

    // Light radiance (point light with intensity multiplier and gentle attenuation)
    float distance = length(uLightPos - fragPos);
    float k2 = 0.02;  // Quadratic attenuation
    float attenuation = 1.0 / (1.0 + k2 * distance * distance);
    vec3 radiance = uLightColor * uLightIntensity * attenuation;

    // Calculate direct lighting (point light)
    vec3 Lo = vec3(0.0);
    if (uLightingEnabled == 1) {
        Lo = CalculatePBR(albedo, metalness, roughness, N, V, L, radiance);
    }

    // [FIX] Branchless IBL mixing using float conversion
    // Always calculate IBL contribution (driver cannot optimize out the textures)
    vec3 F0 = mix(F0_DIELECTRIC, albedo, metalness);
    vec3 F = FresnelSchlick(max(dot(N, V), 0.0), F0);
    vec3 kS = F;
    vec3 kD = vec3(1.0) - kS;
    kD *= 1.0 - metalness;

    // Diffuse IBL (irradiance)
    vec3 irradiance = texture(uIrradianceMap, N).rgb;
    vec3 diffuseIBL = irradiance * albedo;

    // Specular IBL (prefiltered environment + BRDF LUT)
    vec3 R = reflect(-V, N);
    const float MAX_REFLECTION_LOD = 4.0;
    float roughnessMip = roughness * MAX_REFLECTION_LOD;
    vec3 prefilteredColor = textureLod(uPrefilterMap, R, roughnessMip).rgb;
    vec2 brdf = texture(uBRDFLUT, vec2(max(dot(N, V), 0.0), roughness)).rg;
    vec3 specularIBL = prefilteredColor * (F * brdf.x + brdf.y);

    // Combine diffuse and specular IBL
    vec3 ambientIBL = (kD * diffuseIBL + specularIBL) * uAmbientStrength;

    // [FIX] Branchless mix: use float(uUseIBL) as weight
    float iblWeight = float(uUseIBL);
    Lo += ambientIBL * iblWeight;

    // Fallback ambient when IBL is off
    if (uLightingEnabled == 1 && uUseIBL == 0) {
        vec3 ambient = uAmbientStrength * albedo;
        Lo += ambient;
    } else if (uLightingEnabled == 0) {
        // No lighting at all, just show albedo
        Lo = albedo;
    }

    // Apply exposure
    vec3 color = Lo * uExposure;

    // Apply tone mapping
    if (uToneMappingMode == 0) {
        color = tonemapReinhard(color);
    } else {
        color = tonemapACES(color);
    }

    // Manual gamma correction (only if FRAMEBUFFER_SRGB is disabled)
    if (uManualGamma == 1) {
        color = linearToSRGB(color);
    }

    fragOutput = vec4(color, 1.0);
}
