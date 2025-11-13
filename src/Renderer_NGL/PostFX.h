#pragma once
#include <glad/glad.h>

// Forward declarations
class Shader;

// Post-Processing Effects Subsystem (stub)
// Currently implements a passthrough, can be extended for bloom, DOF, etc.
class PostFX {
public:
    PostFX();
    ~PostFX();

    // Initialize post-FX system
    void Init(int screenWidth, int screenHeight);

    // Apply post-processing effects (passthrough for now)
    void Apply();

    // Shutdown and cleanup
    void Shutdown();

    // Accessors
    bool IsInitialized() const { return initialized; }
    bool IsEnabled() const { return enabled; }
    void SetEnabled(bool enable) { enabled = enable; }

private:
    Shader* postShader;
    bool initialized;
    bool enabled;
};
