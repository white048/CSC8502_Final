#include "PostFX.h"
#include "Shader.h"
#include <iostream>

PostFX::PostFX()
    : postShader(nullptr)
    , initialized(false)
    , enabled(false)  // Disabled by default (passthrough)
{
}

PostFX::~PostFX() {
    Shutdown();
}

void PostFX::Init(int screenWidth, int screenHeight) {
    if (initialized) {
        std::cout << "[POSTFX][WARN] Already initialized\n";
        return;
    }

    std::cout << "[POSTFX] Initializing post-FX subsystem (stub)\n";

    // Load post-processing shader (optional, currently not used)
    // postShader = new Shader("PostProcessVert.glsl", "PostProcessFrag.glsl");
    // if (!postShader->LoadSuccess()) {
    //     std::cerr << "[POSTFX][ERROR] Failed to load post-processing shader\n";
    // }

    initialized = true;
    std::cout << "[POSTFX] Initialization complete (passthrough mode)\n";
}

void PostFX::Shutdown() {
    if (!initialized) return;

    delete postShader;
    initialized = false;
}

void PostFX::Apply() {
    if (!initialized || !enabled) {
        // Passthrough - no post-processing
        return;
    }

    // TODO: Implement post-processing effects (bloom, tone mapping, etc.)
    // For now, this is a stub that does nothing
}
