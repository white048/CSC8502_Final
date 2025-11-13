#include "Materials.h"
#include <iostream>
#include <glad/glad.h>

MaterialManager::MaterialManager()
    : currentPresetIndex(0)
    , currentMaterial(MaterialPresets::Gold())  // Start with Gold
{
    std::cout << "[MATERIAL] Initialized with preset: " << GetCurrentPresetName() << "\n";
}

MaterialManager::~MaterialManager() {
}

void MaterialManager::NextPreset() {
    currentPresetIndex = (currentPresetIndex + 1) % PRESET_COUNT;

    // Update material based on index
    switch (currentPresetIndex) {
        case 0: currentMaterial = MaterialPresets::Gold(); break;
        case 1: currentMaterial = MaterialPresets::Plastic(); break;
        case 2: currentMaterial = MaterialPresets::RoughMetal(); break;
        case 3: currentMaterial = MaterialPresets::SmoothPlastic(); break;
    }

    std::cout << "[MATERIAL] Switched to: " << GetCurrentPresetName()
              << " (albedo=" << currentMaterial.albedo.x << "," << currentMaterial.albedo.y << "," << currentMaterial.albedo.z
              << ", metal=" << currentMaterial.metallic
              << ", rough=" << currentMaterial.roughness << ")\n";
}

void MaterialManager::PreviousPreset() {
    currentPresetIndex = (currentPresetIndex - 1 + PRESET_COUNT) % PRESET_COUNT;

    // Update material based on index
    switch (currentPresetIndex) {
        case 0: currentMaterial = MaterialPresets::Gold(); break;
        case 1: currentMaterial = MaterialPresets::Plastic(); break;
        case 2: currentMaterial = MaterialPresets::RoughMetal(); break;
        case 3: currentMaterial = MaterialPresets::SmoothPlastic(); break;
    }

    std::cout << "[MATERIAL] Switched to: " << GetCurrentPresetName()
              << " (albedo=" << currentMaterial.albedo.x << "," << currentMaterial.albedo.y << "," << currentMaterial.albedo.z
              << ", metal=" << currentMaterial.metallic
              << ", rough=" << currentMaterial.roughness << ")\n";
}

void MaterialManager::UploadToShader(GLuint shaderProgram) {
    // Upload material properties as uniforms
    GLint locAlbedo = glGetUniformLocation(shaderProgram, "uMaterialAlbedo");
    GLint locMetallic = glGetUniformLocation(shaderProgram, "uMaterialMetallic");
    GLint locRoughness = glGetUniformLocation(shaderProgram, "uMaterialRoughness");
    GLint locAO = glGetUniformLocation(shaderProgram, "uMaterialAO");

    if (locAlbedo != -1) {
        glUniform3f(locAlbedo, currentMaterial.albedo.x, currentMaterial.albedo.y, currentMaterial.albedo.z);
    }
    if (locMetallic != -1) {
        glUniform1f(locMetallic, currentMaterial.metallic);
    }
    if (locRoughness != -1) {
        glUniform1f(locRoughness, currentMaterial.roughness);
    }
    if (locAO != -1) {
        glUniform1f(locAO, currentMaterial.ao);
    }
}

const char* MaterialManager::GetCurrentPresetName() const {
    switch (currentPresetIndex) {
        case 0: return "Gold";
        case 1: return "Plastic";
        case 2: return "RoughMetal";
        case 3: return "SmoothPlastic";
        default: return "Unknown";
    }
}
