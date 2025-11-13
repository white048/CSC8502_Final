#include "SkyboxRenderer.h"
#include "Shader.h"
#include "UnitCube.h"
#include <iostream>
#include <SOIL.h>

SkyboxRenderer::SkyboxRenderer()
    : skyboxShader(nullptr)
    , unitCube(nullptr)
    , currentCubemap(0)
    , currentCubemapIndex(0)
    , initialized(false)
    , enabled(true)
{
}

SkyboxRenderer::~SkyboxRenderer() {
    Shutdown();
}

void SkyboxRenderer::Init() {
    if (initialized) {
        std::cout << "[SKYBOX][WARN] Already initialized\n";
        return;
    }

    std::cout << "[SKYBOX] Initializing skybox renderer\n";

    // Create unit cube for rendering
    unitCube = new UnitCube();

    // Load skybox shader
    skyboxShader = new Shader("Skybox_Vert.glsl", "Skybox_Frag.glsl");
    if (!skyboxShader->LoadSuccess()) {
        std::cerr << "[SKYBOX][ERROR] Failed to load skybox shader\n";
        enabled = false;
        return;
    }

    // Load default cubemap (envmap_interstellar)
    if (!LoadCubemapByName("envmap_interstellar")) {
        std::cerr << "[SKYBOX][WARN] Failed to load default cubemap\n";
    }

    initialized = true;
    std::cout << "[SKYBOX] Initialization complete\n";
}

void SkyboxRenderer::Shutdown() {
    if (!initialized) return;

    delete skyboxShader;
    delete unitCube;

    // Delete all loaded cubemaps
    for (auto& pair : availableCubemaps) {
        if (pair.second != 0) {
            glDeleteTextures(1, &pair.second);
        }
    }
    availableCubemaps.clear();

    initialized = false;
}

bool SkyboxRenderer::LoadCubemap(const std::string& folderPath) {
    GLuint cubemapID = LoadCubemapFromFolder(folderPath);
    if (cubemapID == 0) {
        std::cerr << "[SKYBOX][ERROR] Failed to load cubemap from: " << folderPath << "\n";
        return false;
    }

    // Extract name from path
    std::string name = folderPath;
    size_t lastSlash = name.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        name = name.substr(lastSlash + 1);
    }

    availableCubemaps.push_back({name, cubemapID});
    currentCubemap = cubemapID;
    currentCubemapName = name;
    currentCubemapIndex = static_cast<int>(availableCubemaps.size()) - 1;

    std::cout << "[SKYBOX] Loaded cubemap: " << name << " (ID=" << cubemapID << ")\n";
    return true;
}

bool SkyboxRenderer::LoadCubemapByName(const std::string& name) {
    std::string folderPath = "assets/textures/" + name + "/";
    return LoadCubemap(folderPath);
}

void SkyboxRenderer::Render(const Matrix4& viewMatrix, const Matrix4& projMatrix) {
    if (!initialized || !enabled || currentCubemap == 0) {
        return;
    }

    // Disable depth writing (but keep depth test)
    glDepthMask(GL_FALSE);

    // Use skybox shader
    glUseProgram(skyboxShader->GetProgram());

    // Remove translation from view matrix (only keep rotation)
    Matrix4 viewNoTranslation = viewMatrix;
    viewNoTranslation.values[12] = 0.0f;
    viewNoTranslation.values[13] = 0.0f;
    viewNoTranslation.values[14] = 0.0f;

    // Upload matrices
    glUniformMatrix4fv(glGetUniformLocation(skyboxShader->GetProgram(), "viewMatrix"), 1, false, (float*)&viewNoTranslation);
    glUniformMatrix4fv(glGetUniformLocation(skyboxShader->GetProgram(), "projMatrix"), 1, false, (float*)&projMatrix);

    // Bind cubemap
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, currentCubemap);
    glUniform1i(glGetUniformLocation(skyboxShader->GetProgram(), "uSkybox"), 0);

    // Draw unit cube
    unitCube->Draw();

    // Re-enable depth writing
    glDepthMask(GL_TRUE);
}

void SkyboxRenderer::NextCubemap() {
    if (availableCubemaps.empty()) return;

    currentCubemapIndex = (currentCubemapIndex + 1) % static_cast<int>(availableCubemaps.size());
    currentCubemap = availableCubemaps[currentCubemapIndex].second;
    currentCubemapName = availableCubemaps[currentCubemapIndex].first;

    std::cout << "[SKYBOX] Switched to: " << currentCubemapName << " (ID=" << currentCubemap << ")\n";
}

void SkyboxRenderer::PreviousCubemap() {
    if (availableCubemaps.empty()) return;

    currentCubemapIndex = (currentCubemapIndex - 1 + static_cast<int>(availableCubemaps.size())) % static_cast<int>(availableCubemaps.size());
    currentCubemap = availableCubemaps[currentCubemapIndex].second;
    currentCubemapName = availableCubemaps[currentCubemapIndex].first;

    std::cout << "[SKYBOX] Switched to: " << currentCubemapName << " (ID=" << currentCubemap << ")\n";
}

GLuint SkyboxRenderer::LoadCubemapFromFolder(const std::string& folderPath) {
    GLuint textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);

    // Face files in order: +X, -X, +Y, -Y, +Z, -Z
    const char* faceFiles[6] = {
        "posx.jpg", "negx.jpg",
        "posy.jpg", "negy.jpg",
        "posz.jpg", "negz.jpg"
    };

    bool success = true;
    for (int i = 0; i < 6; ++i) {
        std::string fullPath = folderPath + faceFiles[i];

        int width, height, channels;
        unsigned char* data = stbi_load(fullPath.c_str(), &width, &height, &channels, 3); // Force RGB

        if (data) {
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
            stbi_image_free(data);
        } else {
            std::cerr << "[SKYBOX][ERROR] Failed to load face: " << fullPath << " - " << stbi_failure_reason() << "\n";
            success = false;
            break;
        }
    }

    if (!success) {
        glDeleteTextures(1, &textureID);
        return 0;
    }

    // Set texture parameters
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    return textureID;
}
