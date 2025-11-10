#pragma once
#include "Window.h"
#include "Shader.h"
#include "Mesh.h"
#include "Camera.h"
#include "Matrix4.h"

class NclglRenderer: public OGLRenderer {
public:
    NclglRenderer(Window& parent);
    virtual ~NclglRenderer(void);

    void UpdateScene(float msec);
    void RenderScene();

    // Must be called after GLAD is initialized
    void InitializeAssets();
    void CompletePostContextInit();  // Deprecated: use InitializeAssets() instead

protected:
    void InitGL();
    void LoadAssets();
    void InitMinimalTrianglePipeline();
    void DestroyMinimalTrianglePipeline();
    void RenderMinimalTriangle();
    void PerformRenderSelfCheck();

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
};
