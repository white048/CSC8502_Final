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
    std::cout << "[Step 1] Create Window...\n";
    Window w("CSC8502 Final - Iteration 2", 1280, 720, false);
    if (!w.HasInitialised()) {
        std::cerr << "[Fail] Window.HasInitialised() == false\n";
        system("pause");
        return -1;
    }

    // GLAD ʼƶ Renderer ֮

    std::cout << "[Step 3] Create Renderer (and GL context)...\n";

    try {
        // 3.1)  Renderer
        // һ OGLRenderer ๹캯ᴴ OpenGL 
        NclglRenderer renderer(w);

        // 3.2) ߴҪʹĸȾ (ϴε޸)
        // (ע⣺ nclgl/OGLRenderer.cpp У캯ĩβ
        //  Ѿ window->SetRenderer(this)ʽһθȫ)
        w.SetRenderer(&renderer);

        // 3.3)  OpenGL Ĵڲܳʼ GLAD
        std::cout << "[Step 2-compat] Init GLAD...\n"; // ѵ
        bool gladOK = false;
#if defined(GLAD_GL_VERSION_3_3) || defined(GLAD_GL_VERSION_4_5) || defined(GLAD_GL_VERSION_4_6)
        gladOK = gladLoadGL();
#endif
        if (!gladOK) {
#ifdef _WIN32
            gladOK = gladLoadGLLoader((GLADloadproc)wglGetProcAddress);
#else
            // ƽ̨...
            extern void* yourGetProcAddress(const char* name);
            gladOK = gladLoadGLLoader((GLADloadproc)yourGetProcAddress);
#endif
        }

        if (!gladOK) {
            // ʧܣ˵ OGLRenderer ûܳɹ
            throw std::runtime_error("GLAD init failed (after renderer creation)!");
        }

        std::cout << "[OK] GLAD. GL_VERSION=" << (const char*)glGetString(GL_VERSION) << "\n";

        renderer.CompletePostContextInit();


        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glClearColor(0.20f, 0.25f, 0.30f, 1.0f);

        // 3.4) 
        w.LockMouseToWindow(true);
        w.ShowOSPointer(false);

        // 3.5) ѭ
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