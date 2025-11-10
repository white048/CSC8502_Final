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

protected:
    void InitGL();
    void LoadAssets();

    Window& window;
    Camera* camera;
    Shader* shader;
    Mesh* mesh;

    Matrix4 projMatrix;
    Matrix4 viewMatrix;
    Matrix4 modelMatrix;

    float   rotation;
};
