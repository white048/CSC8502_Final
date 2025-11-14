#version 330 core

in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec2 vTexCoord;

out vec4 FragColor;

// Textures
uniform sampler2D uNM1;           // Normal map 1
uniform sampler2D uNM2;           // Normal map 2
uniform samplerCube uIrradiance;  // Irradiance map for refraction
uniform samplerCube uPrefilter;   // Prefiltered environment map for reflection

// Camera
uniform vec3 cameraPos;

// Water settings
uniform float uRadius;
uniform float uTime;
uniform vec2 uNM1Scroll;
uniform vec2 uNM2Scroll;
uniform float uNM1Scale;
uniform float uNM2Scale;
uniform float uFresnelF0;
uniform vec3 uDeepColor;
uniform vec3 uAbsorbCoeff;

// Debug
uniform int uDebugFlat;

// Water sphere center & foam band parameters
uniform float uWaterCenterY;
uniform float uFoamThickness;

// Boat-centered foam ring around island "boat"
uniform vec3  uBoatWorldPos;
uniform float uFoamRadius;
uniform float uFoamWidth;
uniform float uFoamIntensity;
uniform int   uFoamDebug;

// Sun / Moon directional lighting (Stage K2)
uniform vec3 uSunDir;       // Direction from origin towards sun
uniform vec3 uSunColor;     // Warm sun color
uniform float uSunIntensity;
uniform vec3 uMoonDir;      // Direction from origin towards moon
uniform vec3 uMoonColor;    // Cool moon color
uniform float uMoonIntensity;

const float PI = 3.14159265359;

// ============================================================================
// TRIPLANAR NORMAL MAPPING
// ============================================================================

vec3 triplanarNormal(vec3 worldPos, sampler2D normalMap, vec2 scroll, float scale) {
    // Calculate blend weights based on world normal
    vec3 blendWeights = abs(vWorldNormal);
    blendWeights = blendWeights / (blendWeights.x + blendWeights.y + blendWeights.z);

    // Apply scrolling and scaling
    vec2 uvX = worldPos.zy * scale + scroll * uTime;
    vec2 uvY = worldPos.xz * scale + scroll * uTime;
    vec2 uvZ = worldPos.xy * scale + scroll * uTime;

    // Sample normal map from three planes
    vec3 nmX = texture(normalMap, uvX).xyz * 2.0 - 1.0;
    vec3 nmY = texture(normalMap, uvY).xyz * 2.0 - 1.0;
    vec3 nmZ = texture(normalMap, uvZ).xyz * 2.0 - 1.0;

    // Blend normals
    vec3 blendedNormal = nmX * blendWeights.x + nmY * blendWeights.y + nmZ * blendWeights.z;

    return blendedNormal;
}

// ============================================================================
// FRESNEL-SCHLICK
// ============================================================================

float fresnelSchlick(float cosTheta, float F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// ============================================================================
// BEER-LAMBERT ABSORPTION
// ============================================================================

float distancePointToRay(vec3 sphereCenter, vec3 rayOrigin, vec3 rayDir) {
    // Distance from sphere center to the ray
    vec3 toCenter = sphereCenter - rayOrigin;
    float projLength = dot(toCenter, rayDir);
    vec3 closestPoint = rayOrigin + rayDir * projLength;
    return length(sphereCenter - closestPoint);
}

vec3 calculateRefraction(vec3 N, vec3 V, float radius) {
    // [STAGE-H] WaterSphere: use symmetric normal sampling for consistent underwater color

    // Calculate approximate thickness using distance from center to view ray
    vec3 sphereCenter = vec3(0.0, 0.0, 0.0);  // Sphere is at origin in world space
    float d = distancePointToRay(sphereCenter, cameraPos, -V);

    // Thickness approximation: chord length through sphere
    float rSq = radius * radius;
    float dSq = d * d;
    float thickness = 0.0;
    if (rSq > dSq) {
        thickness = 2.0 * sqrt(rSq - dSq);
    }
    thickness = clamp(thickness, 0.0, 2.0 * radius);

    // Beer-Lambert attenuation - reduce absorption for more uniform color
    vec3 atten = exp(-uAbsorbCoeff * thickness * 0.5);  // Reduced absorption

    // [STAGE-H] Use upward-biased normal for irradiance to avoid dark bottom hemisphere
    // This ensures consistent bright underwater color regardless of sphere rotation
    vec3 sampleNormal = vec3(N.x, abs(N.y), N.z);  // Make Y always positive
    vec3 irradiance = texture(uIrradiance, sampleNormal).rgb;

    // Mix deep color with irradiance, apply attenuation
    vec3 underwaterColor = mix(uDeepColor, irradiance, 0.5);
    return underwaterColor * atten;
}

// ============================================================================
// MAIN
// ============================================================================

void main() {
    // Debug mode: flat shading with simple color
    if (uDebugFlat == 1) {
        FragColor = vec4(0.2, 0.5, 0.7, 1.0);
        return;
    }

    // Calculate perturbed normal using triplanar mapping
    vec3 n0 = triplanarNormal(vWorldPos, uNM1, uNM1Scroll, uNM1Scale);
    vec3 n1 = triplanarNormal(vWorldPos, uNM2, uNM2Scroll, uNM2Scale);

    // Combine normals with base sphere normal
    vec3 N = normalize(vWorldNormal + 0.6 * n0 + 0.4 * n1);

    // View direction
    vec3 V = normalize(cameraPos - vWorldPos);

    // Calculate Fresnel term
    float NdotV = max(dot(N, V), 0.0);
    float fresnel = fresnelSchlick(NdotV, uFresnelF0);

    // Reflection: sample prefiltered environment map
    vec3 R = reflect(-V, N);
    vec3 reflectionColor = textureLod(uPrefilter, R, 0.0).rgb;  // Low roughness for water

    // Refraction: underwater color with absorption
    vec3 refractionColor = calculateRefraction(N, V, uRadius);

    // Mix reflection and refraction based on Fresnel
    vec3 color = mix(refractionColor, reflectionColor, fresnel);

    // [STAGE-K2] Add direct specular highlights from sun and moon
    vec3 Lsun = normalize(uSunDir);
    vec3 Lmoon = normalize(uMoonDir);

    float NdotLsun = max(dot(N, Lsun), 0.0);
    float NdotLmoon = max(dot(N, Lmoon), 0.0);

    // Blinn-Phong specular for crisp highlights on water
    vec3 Hsun = normalize(Lsun + V);
    vec3 Hmoon = normalize(Lmoon + V);
    float specSun = pow(max(dot(N, Hsun), 0.0), 96.0);
    float specMoon = pow(max(dot(N, Hmoon), 0.0), 64.0);

    vec3 sunLight = (NdotLsun * 0.4 + specSun) * uSunColor * uSunIntensity;
    vec3 moonLight = (NdotLmoon * 0.25 + specMoon * 0.8) * uMoonColor * uMoonIntensity;

    color += sunLight + moonLight;

    // Optional: add micro-foam at grazing angles
    float foam = pow(1.0 - NdotV, 4.0) * 0.1;
    color += vec3(foam);

    // [STAGE-K4] Lightweight foam band near water / island intersection
    const vec3 FOAM_COLOR = vec3(0.95, 0.98, 1.0);
    // Position relative to water sphere center
    float relY = vWorldPos.y - uWaterCenterY;
    float bandStart = uRadius - uFoamThickness;
    float bandEnd   = uRadius + uFoamThickness;
    float foamBand = smoothstep(bandStart, bandEnd, relY);
    color = mix(color, FOAM_COLOR, foamBand * 0.6);

    // Boat-centered foam / wave ring around island "boat"
    vec2 pXZ    = vWorldPos.xz;
    vec2 boatXZ = uBoatWorldPos.xz;
    float d     = length(pXZ - boatXZ);
    float ringInner = uFoamRadius - uFoamWidth;
    float ringOuter = uFoamRadius + uFoamWidth;
    float ringMask  = 1.0 - smoothstep(ringInner, ringOuter, d);

    // Subtle temporal wobble to keep foam lively
    float wobble = 1.0 + 0.1 * sin(uTime * 0.5 + d * 0.3);
    float foamMask = clamp(ringMask * wobble, 0.0, 1.0);

    vec3 boatFoamColor = vec3(0.95, 0.97, 1.0);
    color = mix(color, boatFoamColor, foamMask * uFoamIntensity);

    // Optional debug: visualize foam mask only
    if (uFoamDebug == 1) {
        FragColor = vec4(vec3(foamMask), 1.0);
        return;
    }

    // Output with slight transparency
    float alpha = mix(0.9, 1.0, fresnel);  // More opaque at grazing angles
    FragColor = vec4(color, alpha);
}
