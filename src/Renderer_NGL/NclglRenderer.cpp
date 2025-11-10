#include "NclglRenderer.h"

#include <stdexcept>
#include <algorithm>
#include <array>
#include <iostream>
#include <sstream>
#include <string>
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
    , rotation(0.0f)
    , useMinimalPipeline(true)
    , minimalPipelineReady(false)
    , pendingPostInit(true)
    , minimalProgram(0)
    , minimalVAO(0)
    , minimalVBO(0) {
}

NclglRenderer::~NclglRenderer(void) {
    DestroyMinimalTrianglePipeline();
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

namespace {

void LabelGLObject(GLenum type, GLuint name, const std::string& label) {
    if (glObjectLabel) {
        glObjectLabel(type, name, static_cast<GLsizei>(label.size()), label.c_str());
    }
}

GLuint CompileInlineShader(GLenum stage, const char* source, const std::string& label) {
    GLuint shader = glCreateShader(stage);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint status = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status != GL_TRUE) {
        GLint logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
        std::string info(std::max(logLength, 1), '\0');
        if (logLength > 0) {
            glGetShaderInfoLog(shader, logLength, nullptr, &info[0]);
        }
        std::stringstream ss;
        ss << "[MinimalShader] Compile failure in '" << label << "'\n" << info;
        std::cerr << ss.str() << std::endl;
        glDeleteShader(shader);
        throw std::runtime_error(ss.str());
    }

    LabelGLObject(GL_SHADER, shader, label);
    return shader;
}

GLuint LinkInlineProgram(GLuint vs, GLuint fs, const std::string& label) {
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint status = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (status != GL_TRUE) {
        GLint logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
        std::string info(std::max(logLength, 1), '\0');
        if (logLength > 0) {
            glGetProgramInfoLog(program, logLength, nullptr, &info[0]);
        }
        std::stringstream ss;
        ss << "[MinimalShader] Link failure for program '" << label << "'\n" << info;
        std::cerr << ss.str() << std::endl;
        glDeleteProgram(program);
        throw std::runtime_error(ss.str());
    }

    LabelGLObject(GL_PROGRAM, program, label);
    return program;
}

}

// 使用 Mesh::MeshFromVectors 构建一个立方体
static Mesh* BuildCubeWithMeshFromVectors() {
    // 立方体的8个顶点位置
    std::vector<Vector3> positions = {
        // 前面 (z = 1)
        Vector3(-1.0f, -1.0f,  1.0f), // 0
        Vector3( 1.0f, -1.0f,  1.0f), // 1
        Vector3( 1.0f,  1.0f,  1.0f), // 2
        Vector3(-1.0f,  1.0f,  1.0f), // 3
        // 后面 (z = -1)
        Vector3(-1.0f, -1.0f, -1.0f), // 4
        Vector3( 1.0f, -1.0f, -1.0f), // 5
        Vector3( 1.0f,  1.0f, -1.0f), // 6
        Vector3(-1.0f,  1.0f, -1.0f)  // 7
    };

    // 颜色（蓝色）
    std::vector<Vector4> colours(8, Vector4(0.0f, 0.0f, 1.0f, 1.0f));

    // UV（可选）
    std::vector<Vector2> tex(8, Vector2(0, 0));

    // 法线/切线/蒙皮数据（本例不用，传空）
    std::vector<Vector3> normals;
    std::vector<Vector4> tangents;
    std::vector<Vector4> skinWeights;
    std::vector<Vector4i> skinIndices;

    // 索引（12个三角形，每个面2个三角形）
    std::vector<unsigned int> indices = {
        // 前面
        0, 1, 2,  2, 3, 0,
        // 右面
        1, 5, 6,  6, 2, 1,
        // 后面
        5, 4, 7,  7, 6, 5,
        // 左面
        4, 0, 3,  3, 7, 4,
        // 上面
        3, 2, 6,  6, 7, 3,
        // 下面
        4, 5, 1,  1, 0, 4
    };

    // 一个子网格，绘制所有索引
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

    // 3) Mesh：用自建 Cube
    mesh = BuildCubeWithMeshFromVectors();

    // 4) 矩阵（用当前窗口大小计算纵横比）
    const int w = (int)window.GetScreenSize().x;
    const int h = std::max(1, (int)window.GetScreenSize().y);
    const float aspect = w / float(h);

    // 你的 Matrix4::Perspective 常见签名：(near, far, aspect, fovDeg)
    projMatrix = Matrix4::Perspective(0.1f, 1000.0f, aspect, 45.0f);
    viewMatrix = camera->BuildViewMatrix();
    modelMatrix = Matrix4(); // 单位矩阵
    rotation = 0.0f;

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glClearColor(0.12f, 0.12f, 0.12f, 1.0f);

    OGLRenderer::CheckAndLogGLErrors("NclglRenderer::LoadAssets");
}


void NclglRenderer::UpdateScene(float msec) {
    if (!camera) {
        return;
    }

    camera->UpdateCamera(msec);
    viewMatrix = camera->BuildViewMatrix();

    rotation += msec * 0.01f;
    modelMatrix = Matrix4::Rotation(rotation, Vector3(0, 1, 0));
}

void NclglRenderer::RenderScene() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(0.12f, 0.12f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const bool fullPipelineReady = !useMinimalPipeline && shader && mesh && shader->LoadSuccess();

    if (fullPipelineReady) {
        const GLuint prog = shader->GetProgram();
        glUseProgram(prog);

        const GLint locP = glGetUniformLocation(prog, "projMatrix");
        const GLint locV = glGetUniformLocation(prog, "viewMatrix");
        const GLint locM = glGetUniformLocation(prog, "modelMatrix");

        if (locP >= 0) {
            glUniformMatrix4fv(locP, 1, GL_FALSE, (float*)&projMatrix);
        }
        if (locV >= 0) {
            glUniformMatrix4fv(locV, 1, GL_FALSE, (float*)&viewMatrix);
        }
        if (locM >= 0) {
            glUniformMatrix4fv(locM, 1, GL_FALSE, (float*)&modelMatrix);
        }

        mesh->Draw();

        glUseProgram(0);
    }
    else {
        useMinimalPipeline = true;
        RenderMinimalTriangle();
    }

    SwapBuffers();
    // OGLRenderer::CheckAndLogGLErrors("NclglRenderer::RenderScene");  // Commented out to reduce console spam
}

void NclglRenderer::InitMinimalTrianglePipeline() {
    if (!glGenVertexArrays || !glCreateProgram) {
        throw std::runtime_error("OpenGL function pointers not initialised for minimal pipeline.");
    }
    static const char* kMinimalVS = R"(#version 330 core
layout(location = 0) in vec2 inPos;
layout(location = 1) in vec3 inColor;
out vec3 vColor;
void main() {
    gl_Position = vec4(inPos, 0.0, 1.0);
    vColor = inColor;
}
)";
    static const char* kMinimalFS = R"(#version 330 core
in vec3 vColor;
out vec4 fragColor;
void main() {
    fragColor = vec4(vColor, 1.0);
}
)";

    GLuint vs = CompileInlineShader(GL_VERTEX_SHADER, kMinimalVS, "MinimalTriangleVS");
    GLuint fs = CompileInlineShader(GL_FRAGMENT_SHADER, kMinimalFS, "MinimalTriangleFS");
    minimalProgram = LinkInlineProgram(vs, fs, "MinimalTriangleProgram");
    glDeleteShader(vs);
    glDeleteShader(fs);

    glGenVertexArrays(1, &minimalVAO);
    glGenBuffers(1, &minimalVBO);

    const std::array<float, 15> vertices = {
        -0.6f, -0.6f, 1.0f, 0.0f, 0.0f,
         0.6f, -0.6f, 0.0f, 1.0f, 0.0f,
         0.0f,  0.6f, 0.0f, 0.0f, 1.0f
    };

    glBindVertexArray(minimalVAO);
    glBindBuffer(GL_ARRAY_BUFFER, minimalVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    LabelGLObject(GL_VERTEX_ARRAY, minimalVAO, "MinimalTriangleVAO");
    LabelGLObject(GL_BUFFER, minimalVBO, "MinimalTriangleVBO");

    minimalPipelineReady = true;
    OGLRenderer::CheckAndLogGLErrors("NclglRenderer::InitMinimalTrianglePipeline");
}

void NclglRenderer::DestroyMinimalTrianglePipeline() {
    if (minimalVBO) {
        glDeleteBuffers(1, &minimalVBO);
        minimalVBO = 0;
    }
    if (minimalVAO) {
        glDeleteVertexArrays(1, &minimalVAO);
        minimalVAO = 0;
    }
    if (minimalProgram) {
        glDeleteProgram(minimalProgram);
        minimalProgram = 0;
    }
    minimalPipelineReady = false;
}

void NclglRenderer::RenderMinimalTriangle() {
    if (!minimalPipelineReady) {
        std::cerr << "[Renderer] Minimal pipeline requested but not initialised." << "\n";
        return;
    }
    glUseProgram(minimalProgram);
    glBindVertexArray(minimalVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glUseProgram(0);
}

void NclglRenderer::PerformRenderSelfCheck() {
    std::cout << "[Renderer::SelfCheck] ------------------------------" << std::endl;
    const GLubyte* version = glGetString(GL_VERSION);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* vendor = glGetString(GL_VENDOR);
    const GLubyte* glsl = glGetString(GL_SHADING_LANGUAGE_VERSION);
    if (version) {
        std::cout << "[Renderer::SelfCheck] GL_VERSION            : " << version << std::endl;
    }
    if (renderer) {
        std::cout << "[Renderer::SelfCheck] GL_RENDERER           : " << renderer << std::endl;
    }
    if (vendor) {
        std::cout << "[Renderer::SelfCheck] GL_VENDOR             : " << vendor << std::endl;
    }
    if (glsl) {
        std::cout << "[Renderer::SelfCheck] GLSL_VERSION          : " << glsl << std::endl;
    }

    GLint major = 0, minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    std::cout << "[Renderer::SelfCheck] GL_VERSION_MAJOR/MINOR : " << major << "." << minor << std::endl;

    GLint numExtensions = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &numExtensions);
    std::cout << "[Renderer::SelfCheck] GL_NUM_EXTENSIONS      : " << numExtensions << std::endl;

    const bool hasIsProgram = glIsProgram != nullptr;
    const bool hasIsVertexArray = glIsVertexArray != nullptr;
    const bool hasIsBuffer = glIsBuffer != nullptr;

    std::cout << "[Renderer::SelfCheck] Minimal pipeline ready : " << (minimalPipelineReady ? "YES" : "NO")
              << ", program=" << minimalProgram << ", isProgram=" << (minimalProgram && hasIsProgram ? glIsProgram(minimalProgram) : 0) << std::endl;
    std::cout << "[Renderer::SelfCheck] Minimal VAO/ VBO       : "
              << (minimalVAO && hasIsVertexArray ? glIsVertexArray(minimalVAO) : 0) << " / "
              << (minimalVBO && hasIsBuffer ? glIsBuffer(minimalVBO) : 0) << std::endl;

    if (shader) {
        const GLuint prog = shader->GetProgram();
        const bool programValid = hasIsProgram ? (glIsProgram(prog) == GL_TRUE) : false;
        std::cout << "[Renderer::SelfCheck] Main shader program    : " << prog
                  << ", LoadSuccess=" << shader->LoadSuccess()
                  << ", glIsProgram=" << programValid << std::endl;
        if (programValid) {
            const GLint locProj = glGetUniformLocation(prog, "projMatrix");
            const GLint locView = glGetUniformLocation(prog, "viewMatrix");
            const GLint locModel = glGetUniformLocation(prog, "modelMatrix");
            std::cout << "[Renderer::SelfCheck] Uniform locations    : proj=" << locProj
                      << ", view=" << locView << ", model=" << locModel << std::endl;
        }
    }
    else {
        std::cout << "[Renderer::SelfCheck] Main shader program    : (null)" << std::endl;
    }

    if (mesh) {
        std::cout << "[Renderer::SelfCheck] Mesh pointer          : valid" << std::endl;
    }
    else {
        std::cout << "[Renderer::SelfCheck] Mesh pointer          : null" << std::endl;
    }

    GLint drawFBO = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
    std::cout << "[Renderer::SelfCheck] Draw framebuffer       : " << drawFBO << std::endl;

    GLint viewport[4] = {};
    glGetIntegerv(GL_VIEWPORT, viewport);
    std::cout << "[Renderer::SelfCheck] Viewport               : "
              << viewport[0] << ", " << viewport[1] << " -> " << viewport[2] << "x" << viewport[3] << std::endl;

    GLfloat clearColor[4] = {};
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
    std::cout << "[Renderer::SelfCheck] ClearColor             : "
              << clearColor[0] << ", " << clearColor[1] << ", " << clearColor[2] << ", " << clearColor[3] << std::endl;

    const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean cullFace = glIsEnabled(GL_CULL_FACE);
    std::cout << "[Renderer::SelfCheck] DepthTest/CullFace     : "
              << (depthTest ? "ON" : "OFF") << " / " << (cullFace ? "ON" : "OFF") << std::endl;

    OGLRenderer::CheckAndLogGLErrors("NclglRenderer::PerformRenderSelfCheck");
}


void NclglRenderer::InitializeAssets() {
    CompletePostContextInit();
}

void NclglRenderer::CompletePostContextInit() {
    std::cout << "[Renderer] Starting post-context initialization...\n";

    if (!pendingPostInit) {
        std::cout << "[Renderer] Already initialized, skipping.\n";
        return;
    }

    // 初始化备用渲染管线（最小三角形）
    if (!minimalPipelineReady) {
        try {
            std::cout << "[Renderer] Initializing minimal triangle pipeline...\n";
            if (!glGenVertexArrays || !glCreateProgram) {
                throw std::runtime_error("OpenGL function pointers not initialised for minimal pipeline.");
            }
            InitMinimalTrianglePipeline();
            std::cout << "[Renderer] Minimal triangle pipeline ready.\n";
        }
        catch (const std::exception& e) {
            std::cerr << "[Renderer] Minimal triangle pipeline creation failed: " << e.what() << "\n";
            minimalPipelineReady = false;
            useMinimalPipeline = true;
            pendingPostInit = false;  // 标记为已完成，即使失败
            return;
        }
    }

    // 加载主要资源（着色器、网格、相机等）
    try {
        std::cout << "[Renderer] Loading assets (shader, mesh, camera)...\n";
        LoadAssets();
        useMinimalPipeline = false;
        std::cout << "[Renderer] Assets loaded successfully.\n";
    }
    catch (const std::exception& e) {
        std::cerr << "[Renderer] LoadAssets() failed: " << e.what() << "\n";
        std::cerr << "[Renderer] Falling back to minimal triangle pipeline.\n";
        useMinimalPipeline = true;
    }

    pendingPostInit = false;
    std::cout << "[Renderer] Post-context initialization complete.\n";
    PerformRenderSelfCheck();
}

