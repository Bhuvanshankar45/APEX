#pragma once

/**
 * VehicleCameraSystem.h
 * Multi-mode camera rig supporting Third-Person Chase, First-Person Cockpit,
 * Hood, Bumper, and Cinematic cameras with smooth Hermite transitions,
 * speed-sensitive FOV, nitro kick, collision avoidance, and chassis vibration shake.
 */

#include "../VehiclePhysics/VehiclePhysicsSolver.h"

namespace ApexVehicle
{

struct FCameraOutputState
{
    FVec3 WorldPositionMeters = FVec3::Zero();
    FQuat4 WorldRotation = FQuat4::Identity();
    float FieldOfViewDeg = 72.0f;
    ECameraMode ActiveMode = ECameraMode::ThirdPersonChase;
    bool bIsTransitioning = false;
    float TransitionAlpha = 1.0f;
    float SpeedEffectsIntensity = 0.0f; // [0..1]
};

struct FCameraConfig
{
    float ChaseDistanceMeters = 5.4f;
    float ChaseHeightMeters = 1.85f;
    float ChaseBaseFOV = 70.0f;
    float CockpitBaseFOV = 78.0f;
    float HoodBaseFOV = 76.0f;
    float BumperBaseFOV = 86.0f;
    float CinematicBaseFOV = 58.0f;
    float MaxSpeedFOVBonusDeg = 18.0f;
    float NitroFOVBonusDeg = 8.0f;
    float TransitionDurationSec = 0.45f;
    float ShakeIntensityScale = 1.0f;
};

using FCameraTraceFn = std::function<bool(const FVec3& StartMeters, const FVec3& EndMeters, FVec3& OutHitMeters)>;

class VEH_API FVehicleCameraSystem
{
public:
    void Initialize(const FVehicleDefinition& Def, const FVehiclePhysicsState& InitialPhysics);
    void SetConfig(const FCameraConfig& InConfig) { Config = InConfig; }
    const FCameraConfig& GetConfig() const { return Config; }

    void SetCameraMode(ECameraMode NewMode, bool bInstant = false);
    ECameraMode CycleCameraMode();
    ECameraMode GetTargetMode() const { return TargetMode; }

    void SetLookInput(float YawOffsetDeg, float PitchOffsetDeg);
    void SetCollisionProbe(FCameraTraceFn ProbeFn) { CollisionProbe = std::move(ProbeFn); }

    FCameraOutputState Update(float DeltaTimeSec, const FVehiclePhysicsState& Physics);

private:
    FCameraOutputState ComputePoseForMode(ECameraMode Mode, float Dt, const FVehiclePhysicsState& Physics);

    FVehicleDefinition Spec;
    FCameraConfig Config;
    FCameraTraceFn CollisionProbe;

    ECameraMode CurrentMode = ECameraMode::ThirdPersonChase;
    ECameraMode TargetMode = ECameraMode::ThirdPersonChase;
    FCameraOutputState PrevPoseSnapshot;
    float TransitionTimer = 1.0f;
    bool bTransitioning = false;

    FVec3 SmoothedChasePos = FVec3::Zero();
    float SmoothedYawDeg = 0.0f;
    float SmoothedFOV = 70.0f;
    float CinematicAngleRad = 0.3f;
    float UserLookYawDeg = 0.0f;
    float UserLookPitchDeg = 0.0f;
    float CollisionShakeDecay = 0.0f;
    double ShakeClockSec = 0.0;
};

} // namespace ApexVehicle
