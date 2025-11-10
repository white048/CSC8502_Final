#include "Window.h"
#include "../Renderer_NGL/NclglRenderer.h" // ȷ·ȷ
#include <glad.h>
#include <iostream>
#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  include <GL/gl.h>      // Ϊ wglGetProcAddress
#endif

int main() {
    std::cout << "========================================\n";
    std::cout << "CSC8502 Final - Blue Rotating Cube\n";
    std::cout << "========================================\n";
    std::cout << "[Step 1] Creating Window...\n";
    std::cout.flush();

    Window w("CSC8502 Final - Blue Cube", 1280, 720, false);

    std::cout << "[Step 1a] Checking window initialization...\n";
    std::cout.flush();

    if (!w.HasInitialised()) {
        std::cerr << "[FAIL] Window initialization failed!\n";
        system("pause");
        return -1;
    }
    std::cout << "[OK] Window created successfully.\n";
    std::cout.flush();

    try {
        std::cout << "[Step 2] Creating Renderer (this creates OpenGL context)...\n";
        std::cout.flush();

        NclglRenderer renderer(w);

        std::cout << "[Step 2a] Setting renderer on window...\n";
        std::cout.flush();

        w.SetRenderer(&renderer);

        std::cout << "[OK] Renderer created and OpenGL context established.\n";
        std::cout.flush();

        std::cout << "[Step 3] Verifying GLAD and OpenGL are ready...\n";
        // GLAD is already initialized in OGLRenderer constructor
        // Just verify we can call OpenGL functions
        const char* glVersion = (const char*)glGetString(GL_VERSION);
        if (!glVersion) {
            throw std::runtime_error("OpenGL version query failed!");
        }

        std::cout << "[OK] GLAD already initialized. OpenGL Version: " << glVersion << "\n";

        std::cout << "[Step 4] Initialize renderer assets (shaders, mesh, camera)...\n";
        renderer.InitializeAssets();
        std::cout << "[OK] Renderer fully initialized.\n";

        // 设置输入
        w.LockMouseToWindow(true);
        w.ShowOSPointer(false);

        std::cout << "[Step 5] Entering main loop...\n";
        std::cout << "=========================================\n";
        std::cout << "RENDERING BLUE ROTATING CUBE\n";
        std::cout << "Press ESC to exit\n";
        std::cout << "=========================================\n";

        while (w.UpdateWindow()) {
            float dt = w.GetTimer()->GetTimeDeltaMSec();
            renderer.UpdateScene(dt);
            renderer.RenderScene();
        }

        std::cout << "[Exit] Main loop ended normally.\n";
    }
    catch (const std::exception& e) {
        std::cerr << "\n[EXCEPTION] " << e.what() << "\n";
        system("pause");
        return -3;
    }
    catch (...) {
        std::cerr << "\n[EXCEPTION] Unknown error occurred!\n";
        system("pause");
        return -4;
    }

    std::cout << "[Exit] Program terminated successfully.\n";
    return 0;
}