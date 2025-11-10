#include "Window.h"
#include "../Renderer_NGL/NclglRenderer.h" // 确保路径正确
#include <glad.h>
#include <iostream>
#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  include <GL/gl.h>      // 为了 wglGetProcAddress
#endif

int main() {
    std::cout << "[Step 1] Create Window...\n";
    Window w("CSC8502 Final - Iteration 2", 1280, 720, false);
    if (!w.HasInitialised()) {
        std::cerr << "[Fail] Window.HasInitialised() == false\n";
        system("pause");
        return -1;
    }

    // GLAD 初始化代码必须移动到 Renderer 构造之后

    std::cout << "[Step 3] Create Renderer (and GL context)...\n";

    try {
        // 3.1) 创建 Renderer。
        // 这一步会调用 OGLRenderer 基类构造函数，它会创建并激活 OpenGL 上下文
        NclglRenderer renderer(w);

        // 3.2) 告诉窗口它要使用哪个渲染器 (这是上次的修复)
        // (注意：在 nclgl/OGLRenderer.cpp 中，构造函数末尾可能
        //  已经调用了 window->SetRenderer(this)，但显式调用一次更安全)
        w.SetRenderer(&renderer);

        // 3.3) 在 OpenGL 上下文创建后，现在才能初始化 GLAD
        std::cout << "[Step 2-compat] Init GLAD...\n"; // 步骤编号已调整
        bool gladOK = false;
#if defined(GLAD_GL_VERSION_3_3) || defined(GLAD_GL_VERSION_4_5) || defined(GLAD_GL_VERSION_4_6)
        gladOK = gladLoadGL();
#endif
        if (!gladOK) {
#ifdef _WIN32
            gladOK = gladLoadGLLoader((GLADloadproc)wglGetProcAddress);
#else
            // 其他平台...
            extern void* yourGetProcAddress(const char* name);
            gladOK = gladLoadGLLoader((GLADloadproc)yourGetProcAddress);
#endif
        }

        if (!gladOK) {
            // 如果在这里失败，说明 OGLRenderer 没能成功创建上下文
            throw std::runtime_error("GLAD init failed (after renderer creation)!");
        }

        std::cout << "[OK] GLAD. GL_VERSION=" << (const char*)glGetString(GL_VERSION) << "\n";

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glClearColor(0.20f, 0.25f, 0.30f, 1.0f);

        // 3.4) 继续设置
        w.LockMouseToWindow(true);
        w.ShowOSPointer(false);

        // 3.5) 进入主循环
        std::cout << "[Step 4] Enter Main Loop...\n";
        while (w.UpdateWindow()) {
            float dt = w.GetTimer()->GetTimeDeltaMSec();
            renderer.UpdateScene(dt);
            renderer.RenderScene();
        }
    }
    catch (const std::exception& e) {
        std::cerr << "[Exception] " << e.what() << "\n";
        system("pause");
        return -3;
    }
    catch (...) {
        std::cerr << "[Exception] Unknown exception\n";
        system("pause");
        return -4;
    }

    std::cout << "[Exit] normal\n";
    return 0;
}