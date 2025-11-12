#include "Buoyancy.h"
#include <cmath>
#include <iostream>

Buoyancy::Buoyancy()
    : waterRadius(1.5f)
    , cubeSize(0.1f)
    , cubeDirection(0.0f, 1.0f, 0.0f)  // Start at north pole
    , cubePos(0.0f, 0.0f, 0.0f)
    , cubeOrientation(Quaternion::AxisAngleToQuaterion(Vector3(1, 0, 0), 0.0f))
    , springK(10.0f)
    , damping(2.0f)
    , radialVelocity(0.0f)
    , tiltSmoothRate(5.0f)
    , initialized(false)
{
    // Initialize wave parameters with different characteristics
    wave1 = WaveParams(0.02f, 1.5f, 1.0f, 0.5f);   // Faster, higher frequency
    wave2 = WaveParams(0.015f, 0.8f, -0.7f, 1.2f); // Slower, different phase
}

Buoyancy::~Buoyancy() {
}

void Buoyancy::Init(float sphereRadius, float cubeHalfExtent) {
    waterRadius = sphereRadius;
    cubeSize = cubeHalfExtent;

    // Initialize cube at north pole on water surface
    cubeDirection = Vector3(0.0f, 1.0f, 0.0f);
    cubeDirection.Normalise();

    // Calculate initial displacement
    float disp = CalculateWaveDisplacement(cubeDirection, 0.0f);
    float displacedRadius = waterRadius + disp;

    // Place cube on surface
    cubePos = cubeDirection * (displacedRadius + cubeSize);

    // Initialize orientation to match water normal
    Vector3 waterNormal = CalculateWaterNormal(cubeDirection, 0.0f);
    // Simple orientation: align up with water normal
    // For a more complete solution, we'd build a full rotation matrix
    cubeOrientation = Quaternion::AxisAngleToQuaterion(Vector3(1, 0, 0), 0.0f);

    initialized = true;

    std::cout << "[BUOY] Initialized: radius=" << waterRadius
              << ", cubeSize=" << cubeSize
              << ", wave1(A=" << wave1.amplitude << ", ω=" << wave1.frequency << ")"
              << ", wave2(A=" << wave2.amplitude << ", ω=" << wave2.frequency << ")\n";
}

void Buoyancy::DirectionToSpherical(const Vector3& dir, float& theta, float& phi) {
    // theta: azimuthal angle (longitude) in XZ plane
    // phi: polar angle (latitude) from +Y axis

    theta = atan2f(dir.z, dir.x);
    phi = acosf(std::max(-1.0f, std::min(1.0f, dir.y)));  // Clamp to avoid NaN
}

float Buoyancy::CalculateWaveDisplacement(const Vector3& direction, float time) {
    float theta, phi;
    DirectionToSpherical(direction, theta, phi);

    // Sum of two spherical waves
    float disp1 = wave1.amplitude * sinf(wave1.frequency * time + wave1.phaseU * theta + wave1.phaseV * phi);
    float disp2 = wave2.amplitude * sinf(wave2.frequency * time + wave2.phaseU * theta - wave2.phaseV * phi);

    return disp1 + disp2;
}

Vector3 Buoyancy::CalculateWaterNormal(const Vector3& direction, float time) {
    // Numerical gradient to approximate surface normal
    const float epsilon = 0.01f;

    // Sample displacement at current point
    float d0 = CalculateWaveDisplacement(direction, time);

    // Sample at theta + epsilon
    float theta, phi;
    DirectionToSpherical(direction, theta, phi);

    // Perturb theta
    float thetaPlus = theta + epsilon;
    float cosPhiSinThetaP = sinf(phi) * cosf(thetaPlus);
    float cosPhi = cosf(phi);
    float sinPhiSinThetaP = sinf(phi) * sinf(thetaPlus);
    Vector3 dirThetaPlus(cosPhiSinThetaP, cosPhi, sinPhiSinThetaP);
    dirThetaPlus.Normalise();
    float dTheta = CalculateWaveDisplacement(dirThetaPlus, time);

    // Perturb phi
    float phiPlus = phi + epsilon;
    float sinPhiP = sinf(phiPlus);
    float cosPhiP = cosf(phiPlus);
    float sinPhiPSinTheta = sinPhiP * sinf(theta);
    float sinPhiPCosTheta = sinPhiP * cosf(theta);
    Vector3 dirPhiPlus(sinPhiPCosTheta, cosPhiP, sinPhiPSinTheta);
    dirPhiPlus.Normalise();
    float dPhi = CalculateWaveDisplacement(dirPhiPlus, time);

    // Compute tangent vectors on the sphere
    // These are approximate; for a proper solution, compute exact tangent space
    Vector3 tangentTheta = (dirThetaPlus * (waterRadius + dTheta) - direction * (waterRadius + d0)) / epsilon;
    Vector3 tangentPhi = (dirPhiPlus * (waterRadius + dPhi) - direction * (waterRadius + d0)) / epsilon;

    // Normal is cross product of tangents
    Vector3 normal = Vector3::Cross(tangentTheta, tangentPhi);
    normal.Normalise();

    // Ensure normal points outward (should already be the case)
    if (Vector3::Dot(normal, direction) < 0.0f) {
        normal = normal * -1.0f;
    }

    return normal;
}

void Buoyancy::Update(float deltaTime, float currentTime) {
    if (!initialized) return;

    // Calculate target surface position
    float disp = CalculateWaveDisplacement(cubeDirection, currentTime);
    float displacedRadius = waterRadius + disp;
    Vector3 targetPos = cubeDirection * (displacedRadius + cubeSize);

    // Spring-damper for bobbing along radial direction
    Vector3 currentRadialPos = cubeDirection * cubePos.Length();
    float currentRadius = cubePos.Length();
    float targetRadius = displacedRadius + cubeSize;

    // Spring force
    float displacement = targetRadius - currentRadius;
    float springForce = springK * displacement;

    // Damping force
    float dampingForce = -damping * radialVelocity;

    // Update velocity and position (simple Euler integration)
    float totalForce = springForce + dampingForce;
    radialVelocity += totalForce * deltaTime;
    currentRadius += radialVelocity * deltaTime;

    // Update cube position
    cubePos = cubeDirection * currentRadius;

    // Calculate water normal for tilting
    Vector3 waterNormal = CalculateWaterNormal(cubeDirection, currentTime);

    // Create target orientation: align cube's up vector with water normal
    // Simple approach: use Quaternion::FromTo or build rotation matrix
    Vector3 currentUp(0.0f, 1.0f, 0.0f);
    Vector3 targetUp = waterNormal;

    // Slerp toward target orientation
    // For simplicity, use a basic lerp on the up vector
    Vector3 smoothedUp = currentUp + (targetUp - currentUp) * (tiltSmoothRate * deltaTime);
    smoothedUp.Normalise();

    // Build rotation matrix to align Y-axis with smoothedUp
    // This is a simplified approach; for full 3D, use quaternion slerp
    Vector3 right = Vector3::Cross(Vector3(0, 0, 1), smoothedUp);
    if (right.Length() < 0.001f) {
        right = Vector3::Cross(Vector3(1, 0, 0), smoothedUp);
    }
    right.Normalise();
    Vector3 forward = Vector3::Cross(smoothedUp, right);
    forward.Normalise();

    // Convert to quaternion (approximation)
    // For now, just store the up direction; proper quaternion construction is complex
    // We'll handle this in the transform matrix

    // Log occasionally
    static float logTimer = 0.0f;
    logTimer += deltaTime;
    if (logTimer > 2.0f) {
        logTimer = 0.0f;
        float tiltDeg = acosf(Vector3::Dot(currentUp, waterNormal)) * 180.0f / 3.14159265359f;
        std::cout << "[BUOY] rd=" << displacedRadius
                  << ", posR=" << currentRadius
                  << ", tilt=" << tiltDeg << " deg"
                  << ", A1=" << wave1.amplitude << ", A2=" << wave2.amplitude
                  << ", ω1=" << wave1.frequency << ", ω2=" << wave2.frequency << "\n";
    }
}

Matrix4 Buoyancy::GetCubeOrientation() const {
    // For now, return identity; proper implementation would build rotation from waterNormal
    // This requires quaternion or matrix construction from normal
    return Matrix4();
}

Matrix4 Buoyancy::GetCubeTransform() const {
    // Build transform: translate to position, then scale
    Matrix4 transform = Matrix4::Translation(cubePos);

    // Apply orientation (placeholder - would need proper rotation matrix)
    // transform = transform * GetCubeOrientation();

    // Scale to cube size
    transform = transform * Matrix4::Scale(Vector3(cubeSize * 2.0f, cubeSize * 2.0f, cubeSize * 2.0f));

    return transform;
}
