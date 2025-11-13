#pragma once
#include <glad/glad.h>
#include "Matrix4.h"
#include "Vector3.h"

// Forward declarations
class Shader;
class Mesh;
class MaterialManager;

// Scene Renderer Subsystem
// Renders scene geometry with PBR materials
class SceneRenderer {
public:
    SceneRenderer();
    ~SceneRenderer();

    // Initialize scene renderer
    void Init();

    // Render scene geometry
    void Render(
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
    );

    // Shutdown and cleanup
    void Shutdown();

    // Accessors
    bool IsInitialized() const { return initialized; }

private:
    Shader* pbrShader;
    Mesh* sphereMesh;
    Mesh* planeMesh;

    bool initialized;

    // Helper methods
    void RenderSphere(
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
    );

    void RenderPlane(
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
    );
};
