#pragma once
#include <glad/glad.h>
#include "Matrix4.h"

// Forward declarations
class Shader;
class UnitCube;

// IBL Precompute System
// Generates irradiance, prefiltered specular, and BRDF LUT from a 6-face cubemap source
class IBLPrecompute {
public:
    IBLPrecompute();
    ~IBLPrecompute();

    // Initialize FBO and capture views
    void Init();

    // Perform IBL precomputation from a 6-face cubemap texture
    // sourceCubemap: existing 6-face cubemap (GL_TEXTURE_CUBE_MAP)
    void PrecomputeFromCubemap(GLuint sourceCubemap);

    // Shutdown and cleanup
    void Shutdown();

    // Accessors for generated textures
    GLuint GetIrradianceMap() const { return irradianceCube; }
    GLuint GetPrefilterMap() const { return prefilterCube; }
    GLuint GetBRDFLUT() const { return brdfLUT; }

    // Check if IBL textures are ready
    bool IsReady() const { return iblReady; }

private:
    // Capture FBO for rendering to cubemap faces
    GLuint captureFBO;
    GLuint captureRBO;

    // Generated IBL textures
    GLuint irradianceCube;    // 32x32 RGB16F
    GLuint prefilterCube;     // 128x128 RGB16F + mips
    GLuint brdfLUT;           // 512x512 RG16F

    // Capture view matrices (6 faces: +X, -X, +Y, -Y, +Z, -Z)
    Matrix4 captureViews[6];
    Matrix4 captureProj;

    // Shaders for IBL generation
    Shader* shIrradiance;
    Shader* shPrefilter;
    Shader* shBRDF;

    // Unit cube for rendering
    UnitCube* unitCube;

    // State
    bool initialized;
    bool iblReady;

    // FBO binding optimization
    GLuint currentBoundFBO;
    void BindFBO(GLenum target, GLuint fbo);

    // Helper methods
    void CreateCaptureFBO();
    void SetupCaptureViews();
    void GenerateIrradianceMap(GLuint sourceCubemap);
    void GeneratePrefilterMap(GLuint sourceCubemap);
    void GenerateBRDFLUT();
    void CaptureToCubemap(Shader* shader, GLuint targetCubemap, int resolution, int mipLevel = 0);
};
