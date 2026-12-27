#include "VehicleCameraSystem.h"

namespace ApexVehicle
{

void FVehicleCameraSystem::Initialize(const FVehicleDefinition& Def, const FVehiclePhysicsState& InitialPhysics)
{
    Spec = Def;
    CurrentMode = ECameraMode::ThirdPersonChase;
    TargetMode = ECameraMode::ThirdPersonChase;
    bTransitioning = false;
    TransitionTimer = 1.0f;
    SmoothedFOV = Config.ChaseBaseFOV;
    SmoothedYawDeg = InitialPhysics.Rotation.ToRotator().Yaw;
    const FVec3 Back = InitialPhysics.Rotation.GetForwardVector() * (-Config.ChaseDistanceMeters);
    SmoothedChasePos = InitialPhysics.PositionMeters + Back + FVec3(0.0f, 0.0f, Config.ChaseHeightMeters);
}

void FVehicleCameraSystem::SetCameraMode(ECameraMode NewMode, bool bInstant)
{
    if (NewMode == TargetMode && !bInstant) return;

    if (bInstant)
    {
        CurrentMode = NewMode;
        TargetMode = NewMode;
        bTransitioning = false;
        TransitionTimer = 1.0f;
    }
    else
    {
        CurrentMode = TargetMode;
        TargetMode = NewMode;
        bTransitioning = true;
        TransitionTimer = 0.0f;
    }
}

ECameraMode FVehicleCameraSystem::CycleCameraMode()
{
    const int NextIdx = (static_cast<int>(TargetMode) + 1) % 5;
    SetCameraMode(static_cast<ECameraMode>(NextIdx), false);
    return TargetMode;
}

void FVehicleCameraSystem::SetLookInput(float YawOffsetDeg, float PitchOffsetDeg)
{
    UserLookYawDeg = Clamp(YawOffsetDeg, -140.0f, 140.0f);
    UserLookPitchDeg = Clamp(PitchOffsetDeg, -35.0f, 45.0f);
}

FCameraOutputState FVehicleCameraSystem::ComputePoseForMode(ECameraMode Mode, float Dt, const FVehiclePhysicsState& P)
{
    FCameraOutputState Out;
    Out.ActiveMode = Mode;

    const float SpeedNorm = Clamp(P.SpeedKmh / 340.0f, 0.0f, 1.0f);
    const float SpeedFOVBonus = SpeedNorm * Config.MaxSpeedFOVBonusDeg + (P.bNitroActive ? Config.NitroFOVBonusDeg : 0.0f);
    Out.SpeedEffectsIntensity = Clamp(SpeedNorm + (P.bNitroActive ? 0.25f : 0.0f), 0.0f, 1.0f);

    const FRotator3 CarRot = P.Rotation.ToRotator();
    const FVec3 CarPos = P.PositionMeters;

    switch (Mode)
    {
    case ECameraMode::ThirdPersonChase:
    {
        // Velocity-blended chase yaw so drifting feels dramatic and readable
        float DesiredYaw = CarRot.Yaw;
        if (P.SpeedMs > 5.0f)
        {
            const float VelYaw = std::atan2(P.LinearVelocityMs.Y, P.LinearVelocityMs.X) * kRadToDeg;
            float Delta = FRotator3::NormalizeAxis(VelYaw - CarRot.Yaw);
            if (P.ForwardSpeedMs < -1.0f) Delta = 0.0f; // Keep behind car when reversing
            DesiredYaw = CarRot.Yaw + Clamp(Delta * 0.42f, -32.0f, 32.0f);
        }
        const float YawDiff = FRotator3::NormalizeAxis(DesiredYaw + UserLookYawDeg - SmoothedYawDeg);
        SmoothedYawDeg += YawDiff * Clamp(Dt * 8.5f, 0.0f, 1.0f);

        const FQuat4 OrbitQ = FQuat4::FromRotator(FRotator3(-8.5f + UserLookPitchDeg, SmoothedYawDeg, 0.0f));
        const float DynamicDist = Config.ChaseDistanceMeters + SpeedNorm * 0.95f + (P.bNitroActive ? 0.45f : 0.0f);
        const FVec3 LookTarget = CarPos + FVec3(0.0f, 0.0f, 1.05f);
        FVec3 IdealCamPos = LookTarget - OrbitQ.GetForwardVector() * DynamicDist + FVec3(0.0f, 0.0f, Config.ChaseHeightMeters * 0.38f);

        if (CollisionProbe)
        {
            FVec3 HitPos;
            if (CollisionProbe(LookTarget, IdealCamPos, HitPos))
            {
                IdealCamPos = HitPos + (LookTarget - HitPos).Normalized() * 0.25f;
            }
        }

        SmoothedChasePos = FVec3::Lerp(SmoothedChasePos, IdealCamPos, Clamp(Dt * 14.0f, 0.0f, 1.0f));
        Out.WorldPositionMeters = SmoothedChasePos;
        const FVec3 AimDir = (LookTarget - Out.WorldPositionMeters).Normalized();
        const float AimYaw = std::atan2(AimDir.Y, AimDir.X) * kRadToDeg;
        const float AimPitch = std::atan2(AimDir.Z, AimDir.Size2D()) * kRadToDeg;
        Out.WorldRotation = FQuat4::FromRotator(FRotator3(AimPitch, AimYaw, CarRot.Roll * 0.18f));
        Out.FieldOfViewDeg = Config.ChaseBaseFOV + SpeedFOVBonus;
        break;
    }
    case ECameraMode::FirstPersonCockpit:
    {
        // Driver eye position with subtle G-force head lean and acceleration/braking bob
        const FVec3 HeadBobLocal(
            Clamp(-P.LocalAccelerationMs2.X * 0.004f, -0.045f, 0.045f),
            Clamp(P.LocalAccelerationMs2.Y * 0.0045f, -0.055f, 0.055f),
            0.0f);
        Out.WorldPositionMeters = CarPos + P.Rotation.RotateVector(Spec.Visuals.CockpitCameraOffset + HeadBobLocal);
        const float HeadRoll = Clamp(-P.LocalAccelerationMs2.Y * 0.15f, -3.5f, 3.5f);
        const FQuat4 LocalLook = FQuat4::FromRotator(FRotator3(UserLookPitchDeg, UserLookYawDeg, HeadRoll));
        Out.WorldRotation = (P.Rotation * LocalLook).Normalized();
        Out.FieldOfViewDeg = Config.CockpitBaseFOV + SpeedFOVBonus * 0.55f;
        break;
    }
    case ECameraMode::Hood:
    {
        Out.WorldPositionMeters = CarPos + P.Rotation.RotateVector(Spec.Visuals.HoodCameraOffset);
        Out.WorldRotation = P.Rotation;
        Out.FieldOfViewDeg = Config.HoodBaseFOV + SpeedFOVBonus * 0.80f;
        break;
    }
    case ECameraMode::Bumper:
    {
        Out.WorldPositionMeters = CarPos + P.Rotation.RotateVector(Spec.Visuals.BumperCameraOffset);
        Out.WorldRotation = P.Rotation;
        Out.FieldOfViewDeg = Config.BumperBaseFOV + SpeedFOVBonus * 0.90f;
        break;
    }
    case ECameraMode::Cinematic:
    {
        CinematicAngleRad += Dt * 0.35f;
        const float Radius = 6.2f + std::sin(CinematicAngleRad * 0.7f) * 1.4f;
        const float Height = 1.45f + std::cos(CinematicAngleRad * 0.5f) * 0.55f;
        const FVec3 LocalOffset(std::cos(CinematicAngleRad) * Radius, std::sin(CinematicAngleRad) * Radius, Height);
        Out.WorldPositionMeters = CarPos + P.Rotation.RotateVector(LocalOffset);
        const FVec3 LookTarget = CarPos + FVec3(0.0f, 0.0f, 0.65f);
        const FVec3 Dir = (LookTarget - Out.WorldPositionMeters).Normalized();
        const float Yaw = std::atan2(Dir.Y, Dir.X) * kRadToDeg;
        const float Pitch = std::atan2(Dir.Z, Dir.Size2D()) * kRadToDeg;
        Out.WorldRotation = FQuat4::FromRotator(FRotator3(Pitch, Yaw, 4.0f * std::sin(CinematicAngleRad)));
        Out.FieldOfViewDeg = Config.CinematicBaseFOV + SpeedFOVBonus * 0.45f;
        break;
    }
    }

    return Out;
}

FCameraOutputState FVehicleCameraSystem::Update(float DeltaTimeSec, const FVehiclePhysicsState& Physics)
{
    const float Dt = Clamp(DeltaTimeSec, 0.0001f, 0.1f);
    ShakeClockSec += Dt;

    if (Physics.Events.bCollisionThisFrame)
    {
        CollisionShakeDecay = std::max(CollisionShakeDecay, Physics.Events.LastCollisionSeverity);
    }
    CollisionShakeDecay = std::max(0.0f, CollisionShakeDecay - Dt * 3.2f);

    FCameraOutputState TargetPose = ComputePoseForMode(TargetMode, Dt, Physics);

    if (bTransitioning)
    {
        TransitionTimer += Dt / std::max(0.05f, Config.TransitionDurationSec);
        const float Alpha = SmootherStep(TransitionTimer);
        if (TransitionTimer >= 1.0f)
        {
            bTransitioning = false;
            CurrentMode = TargetMode;
        }
        else
        {
            FCameraOutputState Blended = TargetPose;
            Blended.WorldPositionMeters = FVec3::Lerp(PrevPoseSnapshot.WorldPositionMeters, TargetPose.WorldPositionMeters, Alpha);
            Blended.WorldRotation = FQuat4::Slerp(PrevPoseSnapshot.WorldRotation, TargetPose.WorldRotation, Alpha);
            Blended.FieldOfViewDeg = Lerp(PrevPoseSnapshot.FieldOfViewDeg, TargetPose.FieldOfViewDeg, Alpha);
            Blended.bIsTransitioning = true;
            Blended.TransitionAlpha = Alpha;
            TargetPose = Blended;
        }
    }
    else
    {
        PrevPoseSnapshot = TargetPose;
    }

    // Apply speed-sensitive chassis vibration + collision impact shake
    const float SpeedShake = Clamp((Physics.SpeedKmh - 140.0f) / 240.0f, 0.0f, 1.0f) * 0.012f;
    const float NitroShake = Physics.bNitroActive ? 0.010f : 0.0f;
    const float TotalShake = (SpeedShake + NitroShake + CollisionShakeDecay * 0.09f) * Config.ShakeIntensityScale;
    if (TotalShake > 1e-4f)
    {
        const float T = static_cast<float>(ShakeClockSec);
        const FVec3 ShakeLocal(
            std::sin(T * 53.0f) * TotalShake * 0.4f,
            std::cos(T * 67.0f) * TotalShake,
            std::sin(T * 79.0f) * TotalShake);
        TargetPose.WorldPositionMeters += TargetPose.WorldRotation.RotateVector(ShakeLocal);
    }

    SmoothedFOV = Lerp(SmoothedFOV, TargetPose.FieldOfViewDeg, Clamp(Dt * 10.0f, 0.0f, 1.0f));
    TargetPose.FieldOfViewDeg = SmoothedFOV;
    return TargetPose;
}

} // namespace ApexVehicle
