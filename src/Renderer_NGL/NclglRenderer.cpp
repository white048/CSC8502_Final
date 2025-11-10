#include "NclglRenderer.h"

#include <stdexcept>
#include <algorithm>
#include <array>
#include <iostream>
#include <sstream>
#include <iomanip>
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
    , minimalVBO(0)
    , wireframeMode(false)
    , depthTestEnabled(true)
    , cullFaceMode(1)  // Start with backface culling
    , showFpsInTitle(true)
    , fpsAccumulator(0.0f)
    , fpsFrameCount(0)
    , lastFPS(0.0f)
    , cameraYaw(0.0f)
    , cameraPitch(0.0f)
    , cameraPosition(0, 0, 10)
    , cameraSpeed(10.0f)
    , mouseSensitivity(0.1f)
    , axesVAO(0)
    , axesVBO(0)
    , axesShader(nullptr)
    , axesReady(false) {
}

NclglRenderer::~NclglRenderer(void) {
    DestroyMinimalTrianglePipeline();
    DestroyCoordinateAxes();
    delete mesh;
    delete shader;
    delete camera;
    delete axesShader;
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

    // Handle all keyboard input (F1-F4, WASD, R, etc.)
    HandleKeyboardInput(msec);

    // Update FPS display
    UpdateFPSDisplay(msec);

    // Update camera (now controlled by HandleCameraMovement)
    camera->UpdateCamera(msec);
    viewMatrix = camera->BuildViewMatrix();

    // Rotate cube animation
    rotation += msec * 0.01f;
    modelMatrix = Matrix4::Rotation(rotation, Vector3(0, 1, 0)) *
                  Matrix4::Rotation(rotation * 0.7f, Vector3(1, 0, 0));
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

        // Render coordinate axes for reference
        RenderCoordinateAxes();
    }
    else {
        useMinimalPipeline = true;
        RenderMinimalTriangle();
    }

    SwapBuffers();

    // Check for GL errors in debug/verbose mode
    // CHECK_GL_ERROR("RenderScene");  // Uncomment for detailed error checking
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

    // Initialize coordinate axes for visualization
    InitCoordinateAxes();

    std::cout << "[Renderer] Post-context initialization complete.\n";
    PerformRenderSelfCheck();
}

// ============================================================================
// ERROR CHECKING
// ============================================================================

void NclglRenderer::CheckGLError(const char* file, int line, const char* stage) {
    GLenum err;
    bool hasError = false;
    while ((err = glGetError()) != GL_NO_ERROR) {
        hasError = true;
        const char* errorStr = "UNKNOWN";
        switch (err) {
            case GL_INVALID_ENUM:                  errorStr = "INVALID_ENUM"; break;
            case GL_INVALID_VALUE:                 errorStr = "INVALID_VALUE"; break;
            case GL_INVALID_OPERATION:             errorStr = "INVALID_OPERATION"; break;
            case GL_STACK_OVERFLOW:                errorStr = "STACK_OVERFLOW"; break;
            case GL_STACK_UNDERFLOW:               errorStr = "STACK_UNDERFLOW"; break;
            case GL_OUT_OF_MEMORY:                 errorStr = "OUT_OF_MEMORY"; break;
            case GL_INVALID_FRAMEBUFFER_OPERATION: errorStr = "INVALID_FRAMEBUFFER_OPERATION"; break;
        }
        std::cerr << "[GL_ERROR] " << errorStr << " (0x" << std::hex << err << std::dec
                  << ") at " << file << ":" << line << " in " << stage << std::endl;
    }
}

// ============================================================================
// FPS DISPLAY
// ============================================================================

void NclglRenderer::UpdateFPSDisplay(float deltaTime) {
    fpsAccumulator += deltaTime;
    fpsFrameCount++;

    // Update FPS every 0.5 seconds
    if (fpsAccumulator >= 500.0f) {
        lastFPS = (fpsFrameCount * 1000.0f) / fpsAccumulator;

        if (showFpsInTitle) {
            std::ostringstream titleStream;
            titleStream << "CSC8502 Blue Cube | FPS: " << std::fixed << std::setprecision(1) << lastFPS
                       << " | Frame: " << std::setprecision(2) << (fpsAccumulator / fpsFrameCount) << "ms"
                       << " | [F1]Wire [F2]Depth [F3]Cull [R]Reset";
            window.SetTitle(titleStream.str());
        }

        fpsAccumulator = 0.0f;
        fpsFrameCount = 0;
    }
}

// ============================================================================
// KEYBOARD INPUT HANDLING
// ============================================================================

void NclglRenderer::HandleKeyboardInput(float msec) {
    Keyboard* kb = Window::GetKeyboard();
    if (!kb) return;

    // F1: Toggle wireframe mode
    if (kb->KeyTriggered(KEYBOARD_F1)) {
        wireframeMode = !wireframeMode;
        glPolygonMode(GL_FRONT_AND_BACK, wireframeMode ? GL_LINE : GL_FILL);
        std::cout << "[Input] Wireframe mode: " << (wireframeMode ? "ON" : "OFF") << std::endl;
        CHECK_GL_ERROR("Toggle wireframe");
    }

    // F2: Toggle depth test
    if (kb->KeyTriggered(KEYBOARD_F2)) {
        depthTestEnabled = !depthTestEnabled;
        if (depthTestEnabled) {
            glEnable(GL_DEPTH_TEST);
        } else {
            glDisable(GL_DEPTH_TEST);
            // When depth test is off, disable culling to see all faces
            glDisable(GL_CULL_FACE);
        }
        std::cout << "[Input] Depth test: " << (depthTestEnabled ? "ON" : "OFF");
        if (!depthTestEnabled) {
            std::cout << " (culling also disabled for visibility)";
        }
        std::cout << std::endl;
        CHECK_GL_ERROR("Toggle depth test");
    }

    // F3: Cycle cull face mode (off -> back -> front -> off)
    if (kb->KeyTriggered(KEYBOARD_F3)) {
        cullFaceMode = (cullFaceMode + 1) % 3;

        switch (cullFaceMode) {
            case 0:  // Off
                glDisable(GL_CULL_FACE);
                std::cout << "[Input] Face culling: OFF" << std::endl;
                break;
            case 1:  // Back face culling (normal)
                glEnable(GL_CULL_FACE);
                glCullFace(GL_BACK);
                glFrontFace(GL_CCW);  // Counter-clockwise is front
                std::cout << "[Input] Face culling: BACK (CCW=front)" << std::endl;
                break;
            case 2:  // Front face culling
                glEnable(GL_CULL_FACE);
                glCullFace(GL_FRONT);
                glFrontFace(GL_CCW);
                std::cout << "[Input] Face culling: FRONT (CCW=front, showing back faces)" << std::endl;
                break;
        }
        CHECK_GL_ERROR("Toggle cull face");
    }

    // F4: Toggle FPS display in title
    if (kb->KeyTriggered(KEYBOARD_F4)) {
        showFpsInTitle = !showFpsInTitle;
        if (!showFpsInTitle) {
            window.SetTitle("CSC8502 Blue Cube");
        }
        std::cout << "[Input] FPS overlay in title: " << (showFpsInTitle ? "ON" : "OFF") << std::endl;
    }

    // R: Reset camera
    if (kb->KeyTriggered(KEYBOARD_R)) {
        ResetCamera();
        std::cout << "[Input] Camera reset to default position" << std::endl;
    }

    // Handle camera movement
    HandleCameraMovement(msec);
}

// ============================================================================
// CAMERA CONTROL
// ============================================================================

void NclglRenderer::HandleCameraMovement(float msec) {
    if (!camera) return;

    Keyboard* kb = Window::GetKeyboard();
    Mouse* mouse = Window::GetMouse();
    if (!kb) return;

    float deltaTime = msec / 1000.0f;  // Convert to seconds
    float moveSpeed = cameraSpeed * deltaTime;

    // Get camera forward and right vectors
    Matrix4 cameraRotation = Matrix4::Rotation(cameraYaw, Vector3(0, 1, 0)) *
                             Matrix4::Rotation(cameraPitch, Vector3(1, 0, 0));

    Vector3 forward(cameraRotation.values[2], cameraRotation.values[6], cameraRotation.values[10]);
    Vector3 right(cameraRotation.values[0], cameraRotation.values[4], cameraRotation.values[8]);
    forward.Normalise();
    right.Normalise();

    // WASD movement
    if (kb->KeyDown(KEYBOARD_W)) {
        cameraPosition = cameraPosition - (forward * moveSpeed);
    }
    if (kb->KeyDown(KEYBOARD_S)) {
        cameraPosition = cameraPosition + (forward * moveSpeed);
    }
    if (kb->KeyDown(KEYBOARD_A)) {
        cameraPosition = cameraPosition - (right * moveSpeed);
    }
    if (kb->KeyDown(KEYBOARD_D)) {
        cameraPosition = cameraPosition + (right * moveSpeed);
    }

    // Up/Down movement
    if (kb->KeyDown(KEYBOARD_SPACE)) {
        cameraPosition.y += moveSpeed;
    }
    if (kb->KeyDown(KEYBOARD_CONTROL)) {
        cameraPosition.y -= moveSpeed;
    }

    // Mouse look (if mouse available)
    if (mouse) {
        Vector2 mouseDelta = mouse->GetRelativePosition();
        cameraYaw -= mouseDelta.x * mouseSensitivity;
        cameraPitch -= mouseDelta.y * mouseSensitivity;

        // Clamp pitch to avoid gimbal lock
        if (cameraPitch > 89.0f) cameraPitch = 89.0f;
        if (cameraPitch < -89.0f) cameraPitch = -89.0f;
    }

    // Arrow keys as alternative rotation
    if (kb->KeyDown(KEYBOARD_LEFT)) {
        cameraYaw += 50.0f * deltaTime;
    }
    if (kb->KeyDown(KEYBOARD_RIGHT)) {
        cameraYaw -= 50.0f * deltaTime;
    }
    if (kb->KeyDown(KEYBOARD_UP)) {
        cameraPitch += 50.0f * deltaTime;
        if (cameraPitch > 89.0f) cameraPitch = 89.0f;
    }
    if (kb->KeyDown(KEYBOARD_DOWN)) {
        cameraPitch -= 50.0f * deltaTime;
        if (cameraPitch < -89.0f) cameraPitch = -89.0f;
    }

    // Update camera position and orientation
    camera->SetPosition(cameraPosition);
    camera->SetYaw(cameraYaw);
    camera->SetPitch(cameraPitch);
}

void NclglRenderer::ResetCamera() {
    cameraPosition = Vector3(0, 0, 10);
    cameraYaw = 0.0f;
    cameraPitch = 0.0f;

    if (camera) {
        camera->SetPosition(cameraPosition);
        camera->SetYaw(cameraYaw);
        camera->SetPitch(cameraPitch);
    }
}

// ============================================================================
// COORDINATE AXES RENDERING
// ============================================================================

void NclglRenderer::InitCoordinateAxes() {
    if (axesReady) return;

    std::cout << "[Axes] Initializing coordinate axes...\n";

    // Vertex data: position (3 floats) + color (3 floats) for each vertex
    // X-axis: Red, Y-axis: Green, Z-axis: Blue
    float axesData[] = {
        // X-axis (red)
        0.0f, 0.0f, 0.0f,  1.0f, 0.0f, 0.0f,
        5.0f, 0.0f, 0.0f,  1.0f, 0.0f, 0.0f,
        // Y-axis (green)
        0.0f, 0.0f, 0.0f,  0.0f, 1.0f, 0.0f,
        0.0f, 5.0f, 0.0f,  0.0f, 1.0f, 0.0f,
        // Z-axis (blue)
        0.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f,
        0.0f, 0.0f, 5.0f,  0.0f, 0.0f, 1.0f,
    };

    glGenVertexArrays(1, &axesVAO);
    glGenBuffers(1, &axesVBO);

    glBindVertexArray(axesVAO);
    glBindBuffer(GL_ARRAY_BUFFER, axesVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(axesData), axesData, GL_STATIC_DRAW);

    // Position attribute
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Color attribute
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    // Try to load axes shader (simple vertex color shader)
    // We'll reuse the basic shader if available, or work without axes rendering
    axesShader = new Shader("AxisVert.glsl", "AxisFrag.glsl");
    if (!axesShader->LoadSuccess()) {
        std::cout << "[Axes] Warning: Could not load axis shaders, trying basic shaders...\n";
        delete axesShader;
        axesShader = new Shader("BasicVert.glsl", "BasicFrag.glsl");
        if (!axesShader->LoadSuccess()) {
            std::cout << "[Axes] Warning: No suitable shader found, axes will not render\n";
            delete axesShader;
            axesShader = nullptr;
            axesReady = false;
            glDeleteVertexArrays(1, &axesVAO);
            glDeleteBuffers(1, &axesVBO);
            axesVAO = 0;
            axesVBO = 0;
            return;
        } else {
            // BasicShader loaded, but verify it has the right attributes
            std::cout << "[Axes] Using BasicShader for axes (may have different attribute layout)\n";
        }
    }

    axesReady = true;
    std::cout << "[Axes] Coordinate axes initialized successfully\n";
    CHECK_GL_ERROR("Init coordinate axes");
}

void NclglRenderer::DestroyCoordinateAxes() {
    if (axesVAO) {
        glDeleteVertexArrays(1, &axesVAO);
        axesVAO = 0;
    }
    if (axesVBO) {
        glDeleteBuffers(1, &axesVBO);
        axesVBO = 0;
    }
    axesReady = false;
}

void NclglRenderer::RenderCoordinateAxes() {
    if (!axesReady || !axesShader || axesVAO == 0) return;

    // Save current state
    GLint oldProgram;
    glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);

    GLfloat oldLineWidth;
    glGetFloatv(GL_LINE_WIDTH, &oldLineWidth);

    // Set line width for axes
    glLineWidth(2.0f);

    // Use shader and set uniforms
    BindShader(axesShader);
    glUniformMatrix4fv(glGetUniformLocation(axesShader->GetProgram(), "projMatrix"), 1, false, (float*)&projMatrix);
    glUniformMatrix4fv(glGetUniformLocation(axesShader->GetProgram(), "viewMatrix"), 1, false, (float*)&viewMatrix);

    Matrix4 axesModel;  // Identity matrix at origin
    glUniformMatrix4fv(glGetUniformLocation(axesShader->GetProgram(), "modelMatrix"), 1, false, (float*)&axesModel);

    // Draw axes
    glBindVertexArray(axesVAO);
    glDrawArrays(GL_LINES, 0, 6);  // 3 axes * 2 vertices each
    glBindVertexArray(0);

    // Restore line width
    glLineWidth(oldLineWidth);

    // Restore previous program (if we want to be extra safe)
    if (oldProgram) {
        glUseProgram(oldProgram);
    }

    CHECK_GL_ERROR("Render coordinate axes");
}

