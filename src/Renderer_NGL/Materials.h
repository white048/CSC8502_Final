#pragma once
#include "Vector3.h"
#include <glad/glad.h>

// PBR Material structure
struct Material {
    Vector3 albedo;
    float metallic;
    float roughness;
    float ao;  // Ambient occlusion

    // Constructor with sane defaults
    Material(
        Vector3 albedo = Vector3(1.0f, 1.0f, 1.0f),
        float metallic = 0.0f,
        float roughness = 0.5f,
        float ao = 1.0f
    ) : albedo(albedo), metallic(metallic), roughness(roughness), ao(ao) {}
};

// Material presets
namespace MaterialPresets {
    // Gold preset: high metallic, low roughness, warm albedo
    inline Material Gold() {
        return Material(
            Vector3(1.0f, 0.765557f, 0.336057f),  // Gold color
            1.0f,   // Fully metallic
            0.2f,   // Low roughness (shiny)
            1.0f    // Full AO
        );
    }

    // Plastic preset: non-metallic, medium roughness, white albedo
    inline Material Plastic() {
        return Material(
            Vector3(0.8f, 0.1f, 0.1f),  // Red plastic
            0.0f,   // Non-metallic
            0.5f,   // Medium roughness
            1.0f    // Full AO
        );
    }

    // Additional presets for testing
    inline Material RoughMetal() {
        return Material(
            Vector3(0.7f, 0.7f, 0.7f),  // Gray metal
            1.0f,   // Fully metallic
            0.8f,   // High roughness
            1.0f
        );
    }

    inline Material SmoothPlastic() {
        return Material(
            Vector3(0.1f, 0.5f, 0.9f),  // Blue plastic
            0.0f,   // Non-metallic
            0.1f,   // Very smooth
            1.0f
        );
    }
}

// Material manager class
class MaterialManager {
public:
    MaterialManager();
    ~MaterialManager();

    // Get current material
    const Material& GetCurrentMaterial() const { return currentMaterial; }

    // Switch to next/previous preset
    void NextPreset();
    void PreviousPreset();

    // Upload material to shader
    void UploadToShader(GLuint shaderProgram);

    // Get preset name for UI
    const char* GetCurrentPresetName() const;

private:
    Material currentMaterial;
    int currentPresetIndex;
    static const int PRESET_COUNT = 4;
};
