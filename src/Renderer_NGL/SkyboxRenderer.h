#pragma once
#include <glad/glad.h>
#include "Matrix4.h"
#include <string>
#include <vector>

// Forward declarations
class Shader;
class UnitCube;

// Skybox Renderer Subsystem
// Renders a 6-face cubemap skybox
class SkyboxRenderer {
public:
    SkyboxRenderer();
    ~SkyboxRenderer();

    // Initialize skybox renderer
    void Init();

    // Load a 6-face cubemap from a folder
    // Expects files: posx.jpg, negx.jpg, posy.jpg, negy.jpg, posz.jpg, negz.jpg
    bool LoadCubemap(const std::string& folderPath);

    // Load specific cubemap by name (e.g., "envmap_interstellar")
    bool LoadCubemapByName(const std::string& name);

    // Render the skybox
    void Render(const Matrix4& viewMatrix, const Matrix4& projMatrix);

    // Shutdown and cleanup
    void Shutdown();

    // Accessors
    GLuint GetCurrentCubemap() const { return currentCubemap; }
    const std::string& GetCurrentCubemapName() const { return currentCubemapName; }
    bool IsEnabled() const { return enabled; }
    void SetEnabled(bool enable) { enabled = enable; }

    // Switch between available cubemaps
    void NextCubemap();
    void PreviousCubemap();

private:
    Shader* skyboxShader;
    UnitCube* unitCube;

    GLuint currentCubemap;
    std::string currentCubemapName;
    int currentCubemapIndex;

    // List of available cubemaps (name, texture ID)
    std::vector<std::pair<std::string, GLuint>> availableCubemaps;

    bool initialized;
    bool enabled;

    // Helper to load cubemap from six files
    GLuint LoadCubemapFromFolder(const std::string& folderPath);
};
