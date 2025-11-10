#pragma once
#include "Window.h"
#include "Shader.h"
#include "Mesh.h"
#include "Camera.h"
#include "Matrix4.h"

// Helper macro for checking OpenGL errors
#define CHECK_GL_ERROR(stage) NclglRenderer::CheckGLError(__FILE__, __LINE__, stage)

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

    Window& window;
    Camera* camera;
    Shader* shader;
    Mesh* mesh;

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
};
