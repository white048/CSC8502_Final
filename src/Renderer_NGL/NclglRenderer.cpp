#include "NclglRenderer.h"

#include <stdexcept>
#include <algorithm>
#include <vector>
#include <glad.h>

// 说明：按你这套 nclgl 的真实接口：
// - Mesh: MeshFromVectors(...) / LoadFromMeshFile(...)
// - Shader: LoadSuccess(), GetProgram()
// - Window::GetScreenSize() -> 用 .x/.y 直接取宽高
// - Matrix4: 默认构造是单位矩阵
// - 统一 uniform: projMatrix / viewMatrix / modelMatrix

NclglRenderer::NclglRenderer(Window& parent)
    : OGLRenderer(parent)
    , window(parent)
    , camera(nullptr)
    , shader(nullptr)
    , mesh(nullptr)
    , projMatrix()
    , viewMatrix()
    , modelMatrix()
    , rotation(0.0f) {
    //InitGL();
    LoadAssets();
}

NclglRenderer::~NclglRenderer(void) {
    delete mesh;
    delete shader;
    delete camera;
    mesh = nullptr;
    shader = nullptr;
    camera = nullptr;
}

//void NclglRenderer::InitGL() {
//    glEnable(GL_DEPTH_TEST);
//    glDepthFunc(GL_LESS);
//
//    glEnable(GL_CULL_FACE);
//    glCullFace(GL_BACK);
//
//    glClearColor(0.20f, 0.25f, 0.30f, 1.0f);
//}

// 使用 Mesh::MeshFromVectors 构建一个最小的双三角形四边形
static Mesh* BuildQuadWithMeshFromVectors() {
    // 顶点位置（Z=0 的单位方形，居中）
    std::vector<Vector3> positions = {
        Vector3(-1.0f, -1.0f, 0.0f), // 0
        Vector3(1.0f, -1.0f, 0.0f), // 1
        Vector3(1.0f,  1.0f, 0.0f), // 2
        Vector3(-1.0f,  1.0f, 0.0f)  // 3
    };

    // 颜色（可选，不需要可以给空；但很多同学喜欢给个可视颜色）
    std::vector<Vector4> colours = {
        Vector4(1,0,0,1), Vector4(0,1,0,1),
        Vector4(0,0,1,1), Vector4(1,1,0,1)
    };

    // UV（可选）
    std::vector<Vector2> tex = {
        Vector2(0,0), Vector2(1,0), Vector2(1,1), Vector2(0,1)
    };

    // 法线/切线/蒙皮数据（本例不用，传空）
    std::vector<Vector3> normals;
    std::vector<Vector4> tangents;
    std::vector<Vector4> skinWeights;
    std::vector<Vector4i> skinIndices;

    // 索引（两个三角形）
    std::vector<unsigned int> indices = {
        0,1,2,  2,3,0
    };

    // 一个子网格，绘制 6 个索引，从 base=0 开始
    Mesh::SubMesh sm;
    sm.start = 0; sm.count = (int)indices.size(); sm.base = 0;
    std::vector<Mesh::SubMesh> layers = { sm };

    // 构建 Mesh
    return Mesh::MeshFromVectors(
        positions, colours, tex, normals, tangents, skinWeights, skinIndices,
        indices, layers
    );
}

void NclglRenderer::LoadAssets() {
    // 1) 相机
    camera = new Camera(0.0f, 0.0f, Vector3(0, 0, 8));
    window.LockMouseToWindow(true);
    window.ShowOSPointer(false);

    // 2) Shader
    const char* vertPath = "BasicVert.glsl";
    const char* fragPath = "BasicFrag.glsl";

    shader = new Shader(vertPath, fragPath);

    if (!shader->LoadSuccess()) {
        // 我们可以添加更多调试信息
        std::string errorMsg = "Shader load failed!\nVert: ";
        errorMsg += vertPath;
        errorMsg += "\nFrag: ";
        errorMsg += fragPath;
        throw std::runtime_error(errorMsg);
    }

    // 3) Mesh：用自建 Quad（也可以换成 LoadFromMeshFile("assets/models/xxx.mesh")）
    mesh = BuildQuadWithMeshFromVectors();

    // 4) 矩阵（用当前窗口大小计算纵横比）
    const int w = (int)window.GetScreenSize().x;
    const int h = std::max(1, (int)window.GetScreenSize().y);
    const float aspect = w / float(h);

    // 你的 Matrix4::Perspective 常见签名：(near, far, aspect, fovDeg)
    projMatrix = Matrix4::Perspective(0.1f, 1000.0f, aspect, 45.0f);
    viewMatrix = camera->BuildViewMatrix();
    modelMatrix = Matrix4(); // 单位矩阵
    rotation = 0.0f;
}

void NclglRenderer::UpdateScene(float msec) {
    camera->UpdateCamera(msec);
    viewMatrix = camera->BuildViewMatrix();

    rotation += msec * 0.01f;
    modelMatrix = Matrix4::Rotation(rotation, Vector3(0, 1, 0));
}

void NclglRenderer::RenderScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const GLuint prog = shader->GetProgram();
    glUseProgram(prog);

    const GLint locP = glGetUniformLocation(prog, "projMatrix");
    const GLint locV = glGetUniformLocation(prog, "viewMatrix");
    const GLint locM = glGetUniformLocation(prog, "modelMatrix");

    glUniformMatrix4fv(locP, 1, GL_FALSE, (float*)&projMatrix);
    glUniformMatrix4fv(locV, 1, GL_FALSE, (float*)&viewMatrix);
    glUniformMatrix4fv(locM, 1, GL_FALSE, (float*)&modelMatrix);

    mesh->Draw();

    glUseProgram(0);
    SwapBuffers();
}
