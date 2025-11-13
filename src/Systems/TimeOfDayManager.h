#pragma once
#include "Vector3.h"

// Time-of-Day Manager (optional)
// Provides simple directional light color/intensity cycling
class TimeOfDayManager {
public:
    enum class TimeScale {
        Paused = 0,
        Normal = 1,
        Fast = 2
    };

    TimeOfDayManager();
    ~TimeOfDayManager();

    // Update time-of-day (call every frame)
    void Update(float deltaTime);

    // Get current light properties
    Vector3 GetLightColor() const { return lightColor; }
    float GetLightIntensity() const { return lightIntensity; }
    Vector3 GetLightDirection() const { return lightDirection; }

    // Time scale control
    void CycleTimeScale();
    TimeScale GetTimeScale() const { return timeScale; }
    const char* GetTimeScaleName() const;

    // Accessors
    float GetTimeOfDay() const { return timeOfDay; }  // 0.0 = midnight, 0.5 = noon, 1.0 = midnight

private:
    float timeOfDay;  // 0.0 to 1.0 (wraps around)
    TimeScale timeScale;

    Vector3 lightColor;
    float lightIntensity;
    Vector3 lightDirection;

    void UpdateLightProperties();
};
