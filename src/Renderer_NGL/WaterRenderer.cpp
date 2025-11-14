#include "WaterRenderer.h"
#include "Extra/stb/stb_image.h"
#include <iostream>
#include <cmath>
#include <vector>

WaterRenderer::WaterRenderer()
    : waterShader(nullptr)
    , sphereMesh(nullptr)
    , normalMap1(0)
    , normalMap2(0)
    , wireframeMode(false)
    , debugFlatMode(false)
    , initialized(false)
    , boatWorldPos(0.0f, 0.0f, 0.0f)
    , foamRadius(0.0f)
    , foamWidth(0.0f)
    , foamIntensity(0.7f)
{
}

WaterRenderer::~WaterRenderer() {
    Shutdown();
}

Mesh* WaterRenderer::CreateSphereMesh(float radius, int segments, int rings) {
    std::vector<Vector3> positions;
    std::vector<Vector2> texCoords;
    std::vector<Vector3> normals;
    std::vector<unsigned int> indices;

    // Generate sphere vertices
    for (int ring = 0; ring <= rings; ++ring) {
        float phi = (float)ring / rings * 3.14159265359f;
        float y = radius * cosf(phi);
        float ringRadius = radius * sinf(phi);

        for (int seg = 0; seg <= segments; ++seg) {
            float theta = (float)seg / segments * 2.0f * 3.14159265359f;
            float x = ringRadius * cosf(theta);
            float z = ringRadius * sinf(theta);

            positions.push_back(Vector3(x, y, z));

            // Normal is just the normalized position for a unit sphere
            Vector3 normal = Vector3(x, y, z);
            normal.Normalise();
            normals.push_back(normal);

            // UV coordinates
            float u = (float)seg / segments;
            float v = (float)ring / rings;
            texCoords.push_back(Vector2(u, v));
        }
    }

    // Generate indices
    for (int ring = 0; ring < rings; ++ring) {
        for (int seg = 0; seg < segments; ++seg) {
            int current = ring * (segments + 1) + seg;
            int next = current + segments + 1;

            indices.push_back(current);
            indices.push_back(next);
            indices.push_back(current + 1);

            indices.push_back(current + 1);
            indices.push_back(next);
            indices.push_back(next + 1);
        }
    }

    // Create empty vectors for unused parameters
    std::vector<Vector4> colours;
    std::vector<Vector4> tangents;
    std::vector<Vector4> skinWeights;
    std::vector<Vector4i> skinIndices;

    // Create single submesh for entire sphere
    std::vector<Mesh::SubMesh> submeshes;
    Mesh::SubMesh sm;
    sm.start = 0;
    sm.count = (int)indices.size();
    sm.base = 0;
    submeshes.push_back(sm);

    // Create mesh using factory
    Mesh* mesh = Mesh::MeshFromVectors(positions, colours, texCoords, normals, tangents,
                                       skinWeights, skinIndices, indices, submeshes);

    if (mesh) {
        std::cout << "[WATER] Created sphere mesh: verts=" << positions.size()
                  << ", indices=" << indices.size()
                  << ", submeshes=" << submeshes.size()
                  << ", tris=" << mesh->GetTriCount() << "\n";
    } else {
        std::cerr << "[ERROR] Failed to create sphere mesh via MeshFromVectors\n";
    }

    return mesh;
}

void WaterRenderer::SetBoatFoamParams(const Vector3& boatPos,
                                      float radius, float width,
                                      float intensity) {
    boatWorldPos   = boatPos;
    foamRadius     = std::max(0.0f, radius);
    foamWidth      = std::max(0.0f, width);
    foamIntensity  = std::max(0.0f, intensity);

    std::cout << "[FOAM] pos=(" << boatWorldPos.x << "," << boatWorldPos.y << "," << boatWorldPos.z
              << ") R=" << foamRadius << " W=" << foamWidth
              << " I=" << foamIntensity << std::endl;
}

bool WaterRenderer::Init(const std::string& normalMap1Path, const std::string& normalMap2Path) {
    std::cout << "[WATER] Initializing water renderer...\n";

    // Load shader
    waterShader = new Shader("assets/shaders/water_sphere.vert", "assets/shaders/water_sphere.frag");
    if (!waterShader->LoadSuccess()) {
        std::cerr << "[ERROR] Failed to load water shader\n";
        return false;
    }

    // Create sphere mesh
    sphereMesh = CreateSphereMesh(1.0f, 64, 32);  // Radius will be scaled by uniform

    // Load normal maps
    int width, height, channels;

    // Normal map 1
    stbi_set_flip_vertically_on_load(false);  // Don't flip normal maps
    unsigned char* data1 = stbi_load(normalMap1Path.c_str(), &width, &height, &channels, 4);
    if (data1) {
        glGenTextures(1, &normalMap1);
        glBindTexture(GL_TEXTURE_2D, normalMap1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data1);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(data1);
        std::cout << "[WATER] Loaded normal map 1: " << normalMap1Path << " (" << width << "x" << height << ")\n";
    } else {
        std::cerr << "[ERROR] Failed to load normal map 1: " << normalMap1Path << " - " << stbi_failure_reason() << "\n";
        return false;
    }

    // Normal map 2
    unsigned char* data2 = stbi_load(normalMap2Path.c_str(), &width, &height, &channels, 4);
    if (data2) {
        glGenTextures(1, &normalMap2);
        glBindTexture(GL_TEXTURE_2D, normalMap2);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data2);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(data2);
        std::cout << "[WATER] Loaded normal map 2: " << normalMap2Path << " (" << width << "x" << height << ")\n";
    } else {
        std::cerr << "[ERROR] Failed to load normal map 2: " << normalMap2Path << " - " << stbi_failure_reason() << "\n";
        return false;
    }

    initialized = true;

    // Log settings
    std::cout << "[WATER] Settings: radius=" << settings.radius
              << ", F0=" << settings.fresnel_F0
              << ", nm1_scale=" << settings.nm1_scale
              << ", nm2_scale=" << settings.nm2_scale
              << ", nm1_scroll=(" << settings.nm1_scroll.x << "," << settings.nm1_scroll.y << ")"
              << ", nm2_scroll=(" << settings.nm2_scroll.x << "," << settings.nm2_scroll.y << ")"
              << ", absorb=(" << settings.absorbCoeff.x << "," << settings.absorbCoeff.y << "," << settings.absorbCoeff.z << ")\n";

    return true;
}

void WaterRenderer::Update(float deltaTime) {
    settings.time += deltaTime;
}

void WaterRenderer::Render(const Matrix4& viewMatrix, const Matrix4& projMatrix,
                           const Vector3& cameraPos, GLuint irradianceMap, GLuint prefilterMap,
                           const Vector3& sunDir, const Vector3& sunColor,
                           const Vector3& moonDir, const Vector3& moonColor,
                           float sunIntensity, float moonIntensity,
                           float waterCenterY) {
    if (!initialized || !waterShader || !sphereMesh) {
        return;
    }

    // Set wireframe mode if enabled
    if (wireframeMode) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    }

    // Ensure reasonable depth / culling / blending state for water
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Bind shader
    glUseProgram(waterShader->GetProgram());

    // Set matrices
    Matrix4 modelMatrix = Matrix4::Scale(Vector3(settings.radius, settings.radius, settings.radius));
    glUniformMatrix4fv(glGetUniformLocation(waterShader->GetProgram(), "model"), 1, false, modelMatrix.values);
    glUniformMatrix4fv(glGetUniformLocation(waterShader->GetProgram(), "view"), 1, false, viewMatrix.values);
    glUniformMatrix4fv(glGetUniformLocation(waterShader->GetProgram(), "proj"), 1, false, projMatrix.values);

    // Set camera position
    glUniform3f(glGetUniformLocation(waterShader->GetProgram(), "cameraPos"),
                cameraPos.x, cameraPos.y, cameraPos.z);

    // Foam band placement relative to water sphere center
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uWaterCenterY"), waterCenterY);
    float foamThickness = settings.radius * 0.07f; // Slightly wider band for clearer visibility
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uFoamThickness"), foamThickness);

    // Boat-centered foam parameters
    glUniform3f(glGetUniformLocation(waterShader->GetProgram(), "uBoatWorldPos"),
                boatWorldPos.x, boatWorldPos.y, boatWorldPos.z);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uFoamRadius"), foamRadius);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uFoamWidth"), foamWidth);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uFoamIntensity"), foamIntensity);

    // Sun / Moon directional lighting parameters
    glUniform3f(glGetUniformLocation(waterShader->GetProgram(), "uSunDir"),
                sunDir.x, sunDir.y, sunDir.z);
    glUniform3f(glGetUniformLocation(waterShader->GetProgram(), "uSunColor"),
                sunColor.x, sunColor.y, sunColor.z);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uSunIntensity"),
                sunIntensity);

    glUniform3f(glGetUniformLocation(waterShader->GetProgram(), "uMoonDir"),
                moonDir.x, moonDir.y, moonDir.z);
    glUniform3f(glGetUniformLocation(waterShader->GetProgram(), "uMoonColor"),
                moonColor.x, moonColor.y, moonColor.z);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uMoonIntensity"),
                moonIntensity);

    // Set water settings
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uRadius"), settings.radius);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uTime"), settings.time);
    glUniform2f(glGetUniformLocation(waterShader->GetProgram(), "uNM1Scroll"),
                settings.nm1_scroll.x, settings.nm1_scroll.y);
    glUniform2f(glGetUniformLocation(waterShader->GetProgram(), "uNM2Scroll"),
                settings.nm2_scroll.x, settings.nm2_scroll.y);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uNM1Scale"), settings.nm1_scale);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uNM2Scale"), settings.nm2_scale);
    glUniform1f(glGetUniformLocation(waterShader->GetProgram(), "uFresnelF0"), settings.fresnel_F0);
    glUniform3f(glGetUniformLocation(waterShader->GetProgram(), "uDeepColor"),
                settings.deepColor.x, settings.deepColor.y, settings.deepColor.z);
    glUniform3f(glGetUniformLocation(waterShader->GetProgram(), "uAbsorbCoeff"),
                settings.absorbCoeff.x, settings.absorbCoeff.y, settings.absorbCoeff.z);

    // Debug flag
    glUniform1i(glGetUniformLocation(waterShader->GetProgram(), "uDebugFlat"), debugFlatMode ? 1 : 0);

    // Bind textures
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, normalMap1);
    glUniform1i(glGetUniformLocation(waterShader->GetProgram(), "uNM1"), 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, normalMap2);
    glUniform1i(glGetUniformLocation(waterShader->GetProgram(), "uNM2"), 1);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceMap);
    glUniform1i(glGetUniformLocation(waterShader->GetProgram(), "uIrradiance"), 2);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterMap);
    glUniform1i(glGetUniformLocation(waterShader->GetProgram(), "uPrefilter"), 3);

    // Draw sphere
    sphereMesh->Draw();

    // Restore state
    glDisable(GL_BLEND);
    if (wireframeMode) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
}

void WaterRenderer::Shutdown() {
    if (waterShader) {
        delete waterShader;
        waterShader = nullptr;
    }
    if (sphereMesh) {
        delete sphereMesh;
        sphereMesh = nullptr;
    }
    if (normalMap1) {
        glDeleteTextures(1, &normalMap1);
        normalMap1 = 0;
    }
    if (normalMap2) {
        glDeleteTextures(1, &normalMap2);
        normalMap2 = 0;
    }
    initialized = false;
}
