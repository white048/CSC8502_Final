#pragma once
#include "Window.h"
#include "Shader.h"
#include "Mesh.h"
#include "Camera.h"
#include "Matrix4.h"

// Helper macro for checking OpenGL errors
#define CHECK_GL_ERROR(stage) NclglRenderer::CheckGLError(__FILE__, __LINE__, stage)

// Shading mode enum
enum class ShadingMode {
    VertexColor = 0,
    Textured = 1,
    Lighting = 2
};

class NclglRenderer: public OGLRenderer {
public:
    NclglRenderer(Window& parent);
    virtual ~NclglRenderer(void);

    void UpdateScene(float msec);
    void RenderScene();

    // Must be called after GLAD is initialized
    void InitializeAssets();
    void CompletePostContextInit();  // Deprecated: use InitializeAssets() instead

    // Static helper for error checking
    static void CheckGLError(const char* file, int line, const char* stage);

protected:
    void InitGL();
    void LoadAssets();
    void InitMinimalTrianglePipeline();
    void DestroyMinimalTrianglePipeline();
    void RenderMinimalTriangle();
    void PerformRenderSelfCheck();

    // Input handling
    void HandleKeyboardInput(float msec);
    void HandleCameraMovement(float msec);
    void ResetCamera();

    // Coordinate axis rendering
    void RenderCoordinateAxes();
    void InitCoordinateAxes();
    void DestroyCoordinateAxes();

    // FPS display
    void UpdateFPSDisplay(float deltaTime);

    // Material system
    void CreateProceduralTexture();
    void LoadPBRTextures();
    void PrintActiveUniforms(GLuint program);
    void RenderCubeWithCurrentShader();
    void RenderSphere();

    // Post-processing
    void CreatePostProcessFBO();

    Window& window;
    Camera* camera;

    // Multiple shaders for different modes
    Shader* shader;              // Basic/VertexColor shader
    Shader* lightingShader;      // Phong lighting shader
    Shader* texturedShader;      // Textured shader
    Shader* postProcessShader;   // Post-process shader
    Shader* pbrShader;           // PBR shader (Cook-Torrance)

    Mesh* mesh;          // Cube mesh
    Mesh* sphereMesh;    // UV Sphere mesh
    Mesh* screenQuad;    // For post-processing

    Matrix4 projMatrix;
    Matrix4 viewMatrix;
    Matrix4 modelMatrix;

    float   rotation;

    bool    useMinimalPipeline;
    bool    minimalPipelineReady;
    bool    pendingPostInit;
    GLuint  minimalProgram;
    GLuint  minimalVAO;
    GLuint  minimalVBO;

    // Interactive state
    bool    wireframeMode;
    bool    depthTestEnabled;
    int     cullFaceMode;  // 0=off, 1=back, 2=front
    bool    showFpsInTitle;

    // FPS tracking
    float   fpsAccumulator;
    int     fpsFrameCount;
    float   lastFPS;

    // Camera control
    float   cameraYaw;
    float   cameraPitch;
    Vector3 cameraPosition;
    float   cameraSpeed;
    float   mouseSensitivity;

    // Coordinate axes
    GLuint  axesVAO;
    GLuint  axesVBO;
    Shader* axesShader;
    bool    axesReady;

    // Material & Lighting system
    ShadingMode currentShadingMode;
    bool    lightingEnabled;
    float   shininess;
    Vector3 lightPosition;
    Vector3 lightColor;

    // Texture system
    GLuint  proceduralTexture;
    bool    useTexture;
    int     textureFilterMode;  // 0=NEAREST, 1=LINEAR
    int     textureWrapMode;    // 0=REPEAT, 1=CLAMP

    // Post-processing
    bool    postProcessEnabled;
    bool    postProcessFBOReady;  // FBO completeness check
    int     postProcessMode;      // 0=none, 1=grayscale, 2=invert
    GLuint  postProcessFBO;
    GLuint  postProcessTexture;
    GLuint  postProcessDepthRBO;

    // PBR System
    bool    usePBR;              // Toggle between Phong and PBR
    bool    useNormalMap;        // Toggle normal mapping
    bool    useGammaCorrection;  // Toggle gamma correction
    bool    renderSphere;        // Toggle between Cube and Sphere

    // PBR Textures (Metal053B)
    GLuint  pbrAlbedoTex;        // sRGB Color map
    GLuint  pbrNormalTex;        // Tangent-space normal (OpenGL)
    GLuint  pbrMetalTex;         // Metalness [0,1]
    GLuint  pbrRoughTex;         // Roughness [0,1]
};
