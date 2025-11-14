#pragma once
#include "OGLRenderer.h"
#include "Shader.h"
#include "Mesh.h"
#include "Vector3.h"
#include <glad/glad.h>

// Water rendering settings
struct WaterSettings {
    float radius;           // Water sphere radius (e.g., 1.5)
    float time;             // Animation time
    Vector2 nm1_scroll;     // Normal map 1 scroll speed (u,v)
    Vector2 nm2_scroll;     // Normal map 2 scroll speed (u,v)
    float nm1_scale;        // Normal map 1 texture scale
    float nm2_scale;        // Normal map 2 texture scale
    float fresnel_F0;       // Water base reflectance (~0.02)
    Vector3 deepColor;      // Deep water color (absorption result)
    Vector3 absorbCoeff;    // RGB absorption coefficients

    WaterSettings()
        : radius(1.5f)
        , time(0.0f)
        , nm1_scroll(0.05f, 0.0f)
        , nm2_scroll(-0.03f, 0.02f)
        , nm1_scale(1.0f)
        , nm2_scale(2.0f)
        , fresnel_F0(0.02f)
        , deepColor(0.0f, 0.25f, 0.35f)
        , absorbCoeff(1.5f, 0.7f, 0.3f)  // Stronger absorption for red
    {}
};

class WaterRenderer {
public:
    WaterRenderer();
    ~WaterRenderer();

    // Initialize water rendering resources
    bool Init(const std::string& normalMap1Path, const std::string& normalMap2Path);

    // Render the water sphere
    void Render(const Matrix4& viewMatrix, const Matrix4& projMatrix,
                const Vector3& cameraPos, GLuint irradianceMap, GLuint prefilterMap,
                const Vector3& sunDir, const Vector3& sunColor,
                const Vector3& moonDir, const Vector3& moonColor,
                float sunIntensity, float moonIntensity,
                float waterCenterY);

    // Boat-centered foam parameters (around island "boat")
    void SetBoatFoamParams(const Vector3& boatPos,
                           float radius, float width,
                           float intensity, bool debugMask);

    // Update animation time
    void Update(float deltaTime);

    // Cleanup resources
    void Shutdown();

    // Settings access
    WaterSettings& GetSettings() { return settings; }
    const WaterSettings& GetSettings() const { return settings; }

    // Debug flags
    void SetWireframe(bool enabled) { wireframeMode = enabled; }
    void SetDebugFlat(bool enabled) { debugFlatMode = enabled; }
    bool IsWireframe() const { return wireframeMode; }
    bool IsDebugFlat() const { return debugFlatMode; }

private:
    // Create UV sphere mesh
    Mesh* CreateSphereMesh(float radius, int segments, int rings);

    Shader* waterShader;
    Mesh* sphereMesh;

    GLuint normalMap1;
    GLuint normalMap2;

    WaterSettings settings;

    bool wireframeMode;
    bool debugFlatMode;
    bool initialized;

    // Boat foam state
    Vector3 boatWorldPos;
    float   foamRadius;
    float   foamWidth;
    float   foamIntensity;
    int     foamDebug;
};
