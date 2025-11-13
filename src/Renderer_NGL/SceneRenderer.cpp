#include "SceneRenderer.h"
#include "Shader.h"
#include "Mesh.h"
#include "Materials.h"
#include <iostream>

SceneRenderer::SceneRenderer()
    : pbrShader(nullptr)
    , sphereMesh(nullptr)
    , planeMesh(nullptr)
    , initialized(false)
{
}

SceneRenderer::~SceneRenderer() {
    Shutdown();
}

void SceneRenderer::Init() {
    if (initialized) {
        std::cout << "[SCENE][WARN] Already initialized\n";
        return;
    }

    std::cout << "[SCENE] Initializing scene renderer\n";

    // Load PBR shader
    pbrShader = new Shader("pbr_lit.vert", "pbr_lit.frag");
    if (!pbrShader->LoadSuccess()) {
        std::cerr << "[SCENE][ERROR] Failed to load PBR shader\n";
        std::cerr << "[PBR_SHADER][ERROR] Shader compilation/linking failed\n";
        return;
    }
    std::cout << "[PBR_SHADER] Loaded successfully\n";

    // Create sphere mesh
    sphereMesh = Mesh::LoadFromMeshFile("Sphere.msh");
    if (!sphereMesh) {
        std::cerr << "[SCENE][ERROR] Failed to load sphere mesh\n";
        return;
    }

    // Create plane mesh (reuse cube for now, or load a plane mesh)
    planeMesh = Mesh::LoadFromMeshFile("Cube.msh");
    if (!planeMesh) {
        std::cerr << "[SCENE][WARN] Failed to load plane mesh, using sphere as fallback\n";
        planeMesh = sphereMesh;  // Fallback
    }

    initialized = true;
    std::cout << "[SCENE] Initialization complete\n";
}

void SceneRenderer::Shutdown() {
    if (!initialized) return;

    delete pbrShader;
    delete sphereMesh;
    if (planeMesh != sphereMesh) {
        delete planeMesh;
    }

    initialized = false;
}

void SceneRenderer::Render(
    const Matrix4& viewMatrix,
    const Matrix4& projMatrix,
    const Vector3& cameraPos,
    MaterialManager* materialManager,
    GLuint irradianceMap,
    GLuint prefilterMap,
    GLuint brdfLUT,
    const Vector3& lightPos,
    const Vector3& lightColor,
    float lightIntensity
) {
    if (!initialized || !pbrShader || !pbrShader->LoadSuccess()) {
        return;
    }

    // Check if IBL textures are available
    bool iblAvailable = (irradianceMap != 0 && prefilterMap != 0 && brdfLUT != 0);

    if (!iblAvailable) {
        std::cout << "[PBR_SHADER][WARN] IBL not ready, fallback lighting\n";
        // For now, we'll still render but with simpler lighting
    }

    // Render sphere
    RenderSphere(viewMatrix, projMatrix, cameraPos, materialManager,
                 irradianceMap, prefilterMap, brdfLUT, lightPos, lightColor, lightIntensity);

    // Render plane (ground)
    RenderPlane(viewMatrix, projMatrix, cameraPos, materialManager,
                irradianceMap, prefilterMap, brdfLUT, lightPos, lightColor, lightIntensity);
}

void SceneRenderer::RenderSphere(
    const Matrix4& viewMatrix,
    const Matrix4& projMatrix,
    const Vector3& cameraPos,
    MaterialManager* materialManager,
    GLuint irradianceMap,
    GLuint prefilterMap,
    GLuint brdfLUT,
    const Vector3& lightPos,
    const Vector3& lightColor,
    float lightIntensity
) {
    if (!sphereMesh) return;

    glUseProgram(pbrShader->GetProgram());

    // Model matrix (center sphere at origin)
    Matrix4 modelMatrix;
    modelMatrix = modelMatrix * Matrix4::Translation(Vector3(0, 0, 0));
    modelMatrix = modelMatrix * Matrix4::Scale(Vector3(2.0f, 2.0f, 2.0f));

    // Upload matrices
    glUniformMatrix4fv(glGetUniformLocation(pbrShader->GetProgram(), "modelMatrix"), 1, false, (float*)&modelMatrix);
    glUniformMatrix4fv(glGetUniformLocation(pbrShader->GetProgram(), "viewMatrix"), 1, false, (float*)&viewMatrix);
    glUniformMatrix4fv(glGetUniformLocation(pbrShader->GetProgram(), "projMatrix"), 1, false, (float*)&projMatrix);

    // Upload camera position
    glUniform3f(glGetUniformLocation(pbrShader->GetProgram(), "uCamPos"), cameraPos.x, cameraPos.y, cameraPos.z);

    // Upload light properties
    glUniform3f(glGetUniformLocation(pbrShader->GetProgram(), "uLightPos"), lightPos.x, lightPos.y, lightPos.z);
    glUniform3f(glGetUniformLocation(pbrShader->GetProgram(), "uLightColor"), lightColor.x, lightColor.y, lightColor.z);
    glUniform1f(glGetUniformLocation(pbrShader->GetProgram(), "uLightIntensity"), lightIntensity);

    // Upload material properties
    if (materialManager) {
        materialManager->UploadToShader(pbrShader->GetProgram());
    }

    // Upload IBL textures
    if (irradianceMap != 0) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceMap);
        glUniform1i(glGetUniformLocation(pbrShader->GetProgram(), "uIrradianceMap"), 0);
    }

    if (prefilterMap != 0) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterMap);
        glUniform1i(glGetUniformLocation(pbrShader->GetProgram(), "uPrefilterMap"), 1);
    }

    if (brdfLUT != 0) {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, brdfLUT);
        glUniform1i(glGetUniformLocation(pbrShader->GetProgram(), "uBRDFLUT"), 2);
    }

    // Draw mesh
    sphereMesh->Draw();
}

void SceneRenderer::RenderPlane(
    const Matrix4& viewMatrix,
    const Matrix4& projMatrix,
    const Vector3& cameraPos,
    MaterialManager* materialManager,
    GLuint irradianceMap,
    GLuint prefilterMap,
    GLuint brdfLUT,
    const Vector3& lightPos,
    const Vector3& lightColor,
    float lightIntensity
) {
    if (!planeMesh) return;

    glUseProgram(pbrShader->GetProgram());

    // Model matrix (place plane below sphere)
    Matrix4 modelMatrix;
    modelMatrix = modelMatrix * Matrix4::Translation(Vector3(0, -3.0f, 0));
    modelMatrix = modelMatrix * Matrix4::Scale(Vector3(10.0f, 0.1f, 10.0f));

    // Upload matrices
    glUniformMatrix4fv(glGetUniformLocation(pbrShader->GetProgram(), "modelMatrix"), 1, false, (float*)&modelMatrix);
    glUniformMatrix4fv(glGetUniformLocation(pbrShader->GetProgram(), "viewMatrix"), 1, false, (float*)&viewMatrix);
    glUniformMatrix4fv(glGetUniformLocation(pbrShader->GetProgram(), "projMatrix"), 1, false, (float*)&projMatrix);

    // Upload camera position
    glUniform3f(glGetUniformLocation(pbrShader->GetProgram(), "uCamPos"), cameraPos.x, cameraPos.y, cameraPos.z);

    // Upload light properties
    glUniform3f(glGetUniformLocation(pbrShader->GetProgram(), "uLightPos"), lightPos.x, lightPos.y, lightPos.z);
    glUniform3f(glGetUniformLocation(pbrShader->GetProgram(), "uLightColor"), lightColor.x, lightColor.y, lightColor.z);
    glUniform1f(glGetUniformLocation(pbrShader->GetProgram(), "uLightIntensity"), lightIntensity);

    // Upload material properties (use a different material for the plane)
    Material planeMaterial = MaterialPresets::SmoothPlastic();
    glUniform3f(glGetUniformLocation(pbrShader->GetProgram(), "uMaterialAlbedo"),
                planeMaterial.albedo.x, planeMaterial.albedo.y, planeMaterial.albedo.z);
    glUniform1f(glGetUniformLocation(pbrShader->GetProgram(), "uMaterialMetallic"), planeMaterial.metallic);
    glUniform1f(glGetUniformLocation(pbrShader->GetProgram(), "uMaterialRoughness"), planeMaterial.roughness);
    glUniform1f(glGetUniformLocation(pbrShader->GetProgram(), "uMaterialAO"), planeMaterial.ao);

    // Upload IBL textures
    if (irradianceMap != 0) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceMap);
        glUniform1i(glGetUniformLocation(pbrShader->GetProgram(), "uIrradianceMap"), 0);
    }

    if (prefilterMap != 0) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterMap);
        glUniform1i(glGetUniformLocation(pbrShader->GetProgram(), "uPrefilterMap"), 1);
    }

    if (brdfLUT != 0) {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, brdfLUT);
        glUniform1i(glGetUniformLocation(pbrShader->GetProgram(), "uBRDFLUT"), 2);
    }

    // Draw mesh
    planeMesh->Draw();
}
