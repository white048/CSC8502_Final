#version 330 core

in vec3 fragPos;
in vec3 fragNormal;
in vec2 fragTexCoord;
in vec3 fragTangent;
in vec3 fragBitangent;

out vec4 fragOutput;

// Debug toggles
uniform int uDebugConstMaterial;  // 0=use textures, 1=use constant material
uniform int uDebugUV;             // 0=normal, 1=visualize UV coordinates
uniform int uDebugNormal;         // 0=normal, 1=visualize normals

// Texture samplers (following glTF texture unit convention)
uniform sampler2D uAlbedoTex;      // Texture unit 0: BaseColor (sRGB)
uniform sampler2D uORMTex;         // Texture unit 1: ORM (R=AO, G=Roughness, B=Metallic, linear)
uniform sampler2D uNormalTex;      // Texture unit 2: Normal map (linear)
uniform samplerCube uIrradianceMap; // Texture unit 3: Irradiance cubemap
uniform samplerCube uPrefilterMap;  // Texture unit 4: Prefiltered environment map
uniform sampler2D uBRDFLUT;        // Texture unit 5: BRDF LUT

// Material properties (fallback when textures not available)
uniform vec3 uMaterialAlbedo;
uniform float uMaterialMetallic;
uniform float uMaterialRoughness;
uniform float uMaterialAO;

// Texture control flags
uniform int uUseAlbedoTex;
uniform int uUseORMTex;
uniform int uUseNormalMap;
uniform int uNormalIsDX;  // 1=DirectX format (invert green), 0=OpenGL format

// Camera and lighting
uniform vec3 uCamPos;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform float uLightIntensity;
uniform int uUseIBL;

// PBR constants
const float PI = 3.14159265359;
const vec3 F0_DIELECTRIC = vec3(0.04);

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
    float k = (r * r) / 8.0;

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

// Fresnel with roughness (for IBL)
vec3 FresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// ============================================================================
// MAIN PBR LIGHTING
// ============================================================================

vec3 CalculatePBR(vec3 albedo, float metalness, float roughness, vec3 N, vec3 V, vec3 L, vec3 radiance) {
    vec3 H = normalize(V + L);

    // Calculate F0 (surface reflection at zero incidence)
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
    vec3 kS = F;
    vec3 kD = vec3(1.0) - kS;
    kD *= 1.0 - metalness;

    float NdotL = max(dot(N, L), 0.0);

    // Lambert diffuse
    vec3 diffuse = kD * albedo / PI;

    // Final lighting
    return (diffuse + specular) * radiance * NdotL;
}

// ============================================================================
// HELPER FUNCTIONS
// ============================================================================

// Convert sRGB to linear (for albedo texture sampling)
vec3 SRGBToLinear(vec3 srgb) {
    return pow(srgb, vec3(2.2));
}

// Get normal from normal map with tangent space
vec3 GetNormalFromMap() {
    if (uUseNormalMap == 0) {
        return normalize(fragNormal);
    }

    // Sample normal map (stored in linear space)
    vec3 tangentNormal = texture(uNormalTex, fragTexCoord).xyz * 2.0 - 1.0;

    // Handle DirectX vs OpenGL format
    if (uNormalIsDX == 1) {
        tangentNormal.y = -tangentNormal.y;  // Invert green channel
    }

    // Build TBN matrix
    vec3 N = normalize(fragNormal);
    vec3 T = normalize(fragTangent);
    vec3 B = normalize(fragBitangent);
    mat3 TBN = mat3(T, B, N);

    return normalize(TBN * tangentNormal);
}

// ============================================================================
// MAIN FUNCTION
// ============================================================================

void main() {
    // Debug mode: Visualize UV coordinates
    if (uDebugUV == 1) {
        fragOutput = vec4(fragTexCoord, 0.0, 1.0);
        return;
    }

    // Debug mode: Visualize normals
    if (uDebugNormal == 1) {
        vec3 N = normalize(fragNormal);
        fragOutput = vec4(N * 0.5 + 0.5, 1.0);
        return;
    }

    // Sample material properties from textures or use uniforms
    vec3 albedo;
    float metalness;
    float roughness;
    float ao;

    if (uDebugConstMaterial == 1) {
        // Debug mode: Use constant material properties
        albedo = uMaterialAlbedo;
        metalness = uMaterialMetallic;
        roughness = uMaterialRoughness;
        ao = uMaterialAO;
    } else {
        // Normal mode: Sample from textures
        if (uUseAlbedoTex == 1) {
            // BaseColor texture is in sRGB space, convert to linear
            vec4 albedoSample = texture(uAlbedoTex, fragTexCoord);
            albedo = SRGBToLinear(albedoSample.rgb);
        } else {
            albedo = uMaterialAlbedo;
        }

        if (uUseORMTex == 1) {
            // ORM texture: R=AO, G=Roughness, B=Metallic (all linear)
            vec3 orm = texture(uORMTex, fragTexCoord).rgb;
            ao = orm.r;
            roughness = orm.g;
            metalness = orm.b;
        } else {
            metalness = uMaterialMetallic;
            roughness = uMaterialRoughness;
            ao = uMaterialAO;
        }
    }

    // Clamp roughness to avoid numerical issues
    roughness = clamp(roughness, 0.05, 0.95);

    // Get normal (either from normal map or vertex normal)
    vec3 N = GetNormalFromMap();

    // View and light directions
    vec3 V = normalize(uCamPos - fragPos);
    vec3 L = normalize(uLightPos - fragPos);

    // Calculate F0 for PBR
    vec3 F0 = mix(F0_DIELECTRIC, albedo, metalness);

    // Direct lighting (point light)
    float distance = length(uLightPos - fragPos);
    float attenuation = 1.0 / (1.0 + 0.02 * distance * distance);
    vec3 radiance = uLightColor * uLightIntensity * attenuation;

    vec3 Lo = CalculatePBR(albedo, metalness, roughness, N, V, L, radiance);

    // IBL contribution
    vec3 color = Lo;

    if (uUseIBL == 1) {
        vec3 F = FresnelSchlickRoughness(max(dot(N, V), 0.0), F0, roughness);
        vec3 kS = F;
        vec3 kD = vec3(1.0) - kS;
        kD *= 1.0 - metalness;

        // Diffuse IBL (irradiance)
        vec3 irradiance = texture(uIrradianceMap, N).rgb;
        vec3 diffuseIBL = irradiance * albedo;

        // Specular IBL (prefiltered environment + BRDF LUT)
        vec3 R = reflect(-V, N);
        const float MAX_REFLECTION_LOD = 4.0;
        vec3 prefilteredColor = textureLod(uPrefilterMap, R, roughness * MAX_REFLECTION_LOD).rgb;
        vec2 brdf = texture(uBRDFLUT, vec2(max(dot(N, V), 0.0), roughness)).rg;
        vec3 specularIBL = prefilteredColor * (F * brdf.x + brdf.y);

        // Combine diffuse and specular IBL
        vec3 ambientIBL = (kD * diffuseIBL + specularIBL) * ao;

        color += ambientIBL;
    }

    // Simple tone mapping (Reinhard)
    color = color / (color + vec3(1.0));

    // Gamma correction (assuming sRGB framebuffer)
    color = pow(color, vec3(1.0 / 2.2));

    fragOutput = vec4(color, 1.0);
}
