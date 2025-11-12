#pragma once
#include "Vector3.h"
#include "Matrix4.h"
#include "Quaternion.h"

// Spherical wave parameters for water surface displacement
struct WaveParams {
    float amplitude;    // Wave amplitude (A)
    float frequency;    // Angular frequency (ω)
    float phaseU;       // Phase coefficient for theta (longitude)
    float phaseV;       // Phase coefficient for phi (latitude)

    WaveParams()
        : amplitude(0.02f), frequency(1.0f), phaseU(1.0f), phaseV(0.5f) {}

    WaveParams(float a, float f, float pu, float pv)
        : amplitude(a), frequency(f), phaseU(pu), phaseV(pv) {}
};

class Buoyancy {
public:
    Buoyancy();
    ~Buoyancy();

    // Initialize buoyancy system
    void Init(float sphereRadius, float cubeHalfExtent);

    // Update cube position and orientation based on water surface
    void Update(float deltaTime, float currentTime);

    // Get cube transform matrix
    Matrix4 GetCubeTransform() const;

    // Get cube position
    Vector3 GetCubePosition() const { return cubePos; }

    // Get cube orientation (as rotation matrix)
    Matrix4 GetCubeOrientation() const;

    // Settings
    void SetCubeDirection(const Vector3& dir) { cubeDirection = dir; }
    Vector3 GetCubeDirection() const { return cubeDirection; }

    // Wave parameters access
    WaveParams& GetWave1() { return wave1; }
    WaveParams& GetWave2() { return wave2; }
    const WaveParams& GetWave1() const { return wave1; }
    const WaveParams& GetWave2() const { return wave2; }

    // Spring-damper parameters
    void SetSpringStiffness(float k) { springK = k; }
    void SetDamping(float d) { damping = d; }
    float GetSpringStiffness() const { return springK; }
    float GetDamping() const { return damping; }

private:
    // Calculate wave displacement at a given direction on sphere
    float CalculateWaveDisplacement(const Vector3& direction, float time);

    // Calculate water surface normal at a given direction
    Vector3 CalculateWaterNormal(const Vector3& direction, float time);

    // Convert direction to spherical coordinates
    void DirectionToSpherical(const Vector3& dir, float& theta, float& phi);

    float waterRadius;          // Water sphere radius
    float cubeSize;             // Cube half-extent
    Vector3 cubeDirection;      // Direction from sphere center (normalized)
    Vector3 cubePos;            // Current cube position
    Quaternion cubeOrientation; // Current cube orientation

    // Wave parameters
    WaveParams wave1;
    WaveParams wave2;

    // Spring-damper for bobbing
    float springK;              // Spring stiffness
    float damping;              // Damping coefficient
    float radialVelocity;       // Velocity along radial direction

    // Tilt smoothing
    float tiltSmoothRate;       // Rate of slerp toward target orientation

    bool initialized;
};
