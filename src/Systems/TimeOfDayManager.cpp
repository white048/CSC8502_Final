#include "TimeOfDayManager.h"
#include <iostream>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

TimeOfDayManager::TimeOfDayManager()
    : timeOfDay(0.5f)  // Start at noon
    , timeScale(TimeScale::Paused)
    , lightColor(1.0f, 1.0f, 1.0f)
    , lightIntensity(12.0f)
    , lightDirection(0.0f, -1.0f, 0.0f)
{
    UpdateLightProperties();
}

TimeOfDayManager::~TimeOfDayManager() {
}

void TimeOfDayManager::Update(float deltaTime) {
    if (timeScale == TimeScale::Paused) {
        return;
    }

    // Time progression rate (seconds per in-game day)
    float timeSpeed = 0.0f;
    switch (timeScale) {
        case TimeScale::Normal: timeSpeed = 0.01f; break;   // 100 seconds per day
        case TimeScale::Fast:   timeSpeed = 0.1f; break;    // 10 seconds per day
        default: break;
    }

    timeOfDay += deltaTime * timeSpeed;
    if (timeOfDay >= 1.0f) {
        timeOfDay -= 1.0f;
    }

    UpdateLightProperties();
}

void TimeOfDayManager::UpdateLightProperties() {
    // Map timeOfDay to sun angle
    // 0.0 = midnight, 0.25 = sunrise, 0.5 = noon, 0.75 = sunset, 1.0 = midnight
    float sunAngle = (timeOfDay - 0.5f) * 2.0f * static_cast<float>(M_PI);  // -PI to PI

    // Calculate sun direction (rotate around X axis)
    lightDirection.x = 0.0f;
    lightDirection.y = -std::sin(sunAngle);
    lightDirection.z = -std::cos(sunAngle);

    // Calculate light color based on sun height
    float sunHeight = std::sin(sunAngle);  // -1 (below horizon) to 1 (zenith)

    if (sunHeight > 0.0f) {
        // Daytime: white to slightly warm
        float warmth = 1.0f - sunHeight * 0.2f;
        lightColor = Vector3(1.0f, 1.0f - warmth * 0.1f, 1.0f - warmth * 0.3f);
        lightIntensity = 12.0f + sunHeight * 8.0f;  // 12 to 20
    } else {
        // Nighttime: cool blue, very dim
        float darkness = -sunHeight;  // 0 (horizon) to 1 (nadir)
        lightColor = Vector3(0.3f, 0.4f, 0.6f);
        lightIntensity = 2.0f * (1.0f - darkness * 0.8f);  // 2.0 to 0.4
    }

    // Sunrise/sunset warm glow (when sun is near horizon)
    if (std::abs(sunHeight) < 0.3f) {
        float sunsetFactor = 1.0f - std::abs(sunHeight) / 0.3f;
        lightColor.x = lightColor.x * (1.0f - sunsetFactor) + 1.0f * sunsetFactor;
        lightColor.y = lightColor.y * (1.0f - sunsetFactor) + 0.6f * sunsetFactor;
        lightColor.z = lightColor.z * (1.0f - sunsetFactor) + 0.3f * sunsetFactor;
    }
}

void TimeOfDayManager::CycleTimeScale() {
    switch (timeScale) {
        case TimeScale::Paused:
            timeScale = TimeScale::Normal;
            break;
        case TimeScale::Normal:
            timeScale = TimeScale::Fast;
            break;
        case TimeScale::Fast:
            timeScale = TimeScale::Paused;
            break;
    }

    std::cout << "[TIME] Time scale: " << GetTimeScaleName() << "\n";
}

const char* TimeOfDayManager::GetTimeScaleName() const {
    switch (timeScale) {
        case TimeScale::Paused: return "Paused";
        case TimeScale::Normal: return "1x";
        case TimeScale::Fast:   return "10x";
        default: return "Unknown";
    }
}
