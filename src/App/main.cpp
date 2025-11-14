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
        std::cout << "CSC8502 FINAL - MATERIAL SYSTEM DEMO\n";
        std::cout << "=========================================\n";
        std::cout << "RENDERING CONTROLS:\n";
        std::cout << "  [F1] Toggle Wireframe/Solid mode\n";
        std::cout << "  [F2] Toggle Depth Test ON/OFF\n";
        std::cout << "  [F3] Cycle Cull Face (OFF/BACK/FRONT)\n";
        std::cout << "  [F4] Toggle FPS display in title\n";
        std::cout << "\n";
        std::cout << "SHADING MODES:\n";
        std::cout << "  [1] Vertex Color Mode\n";
        std::cout << "  [2] Textured Mode\n";
        std::cout << "  [3] Lighting Mode (Phong)\n";
        std::cout << "\n";
        std::cout << "LIGHTING CONTROLS:\n";
        std::cout << "  [L] Toggle lighting ON/OFF\n";
        std::cout << "  [ / ] Adjust shininess (hold)\n";
        std::cout << "\n";
        std::cout << "TEXTURE CONTROLS:\n";
        std::cout << "  [T] Toggle filter (NEAREST/LINEAR)\n";
        std::cout << "  [Y] Toggle wrap (REPEAT/CLAMP)\n";
        std::cout << "\n";
        std::cout << "POST-PROCESSING:\n";
        std::cout << "  [P] Toggle post-process effect\n";
        std::cout << "\n";
        std::cout << "PBR MATERIAL SYSTEM:\n";
        std::cout << "  [4] Toggle Cube/Sphere geometry\n";
        std::cout << "  [M] Toggle Phong/PBR shading\n";
        std::cout << "  [N] Toggle normal mapping\n";
        std::cout << "  [G] Toggle gamma correction\n";
        std::cout << "\n";
        std::cout << "WINDOW / DISPLAY:\n";
        std::cout << "  [F11] Toggle fullscreen / windowed mode\n";
        std::cout << "\n";
        std::cout << "CAMERA CONTROLS:\n";
        std::cout << "  [W/A/S/D] Camera movement\n";
        std::cout << "  [Space/Ctrl] Camera up/down\n";
        std::cout << "  [Arrow Keys] Camera rotation\n";
        std::cout << "  [R] Reset camera position\n";
        std::cout << "  [ESC] Exit program\n";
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
