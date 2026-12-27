#pragma once

/**
 * VehicleEffectsSystem.h
 * Computes real-time visual effect parameters for UE5 Niagara/Particles & Materials:
 * - Drifting tire smoke per wheel
 * - Nitro exhaust flames & backfire flashes
 * - Collision spark bursts
 * - Off-road dust plumes
 * - Skidmark / tire-mark ribbon segments & glowing brake rotors
 * - High-speed motion lines & radial blur envelope
 */

#include "../VehiclePhysics/VehiclePhysicsSolver.h"

namespace ApexVehicle
{

struct FWheelVFXState
{
    float DriftSmokeEmissionRate = 0.0f; // Particles/sec
    float DriftSmokeOpacity = 0.0f;
    float DustEmissionRate = 0.0f;
    float BrakeRotorGlow = 0.0f;         // [0..1] emissive orange-red heat
    bool bEmitSkidmark = false;
    float SkidmarkOpacity = 0.0f;
};

struct FSkidmarkSegment
{
    int32_t WheelIndex = 0;
    FVec3 StartWorldMeters = FVec3::Zero();
    FVec3 EndWorldMeters = FVec3::Zero();
    float WidthMeters = 0.28f;
    float Opacity = 0.65f;
};

struct FCollisionSparkBurst
{
    FVec3 WorldPointMeters = FVec3::Zero();
    FVec3 WorldNormal = FVec3::Up();
    int32_t SparkCount = 24;
    float Intensity = 1.0f;
};

struct FVehicleEffectsFrameState
{
    std::array<FWheelVFXState, 4> Wheels;
    float NitroFlameLengthMeters = 0.0f;
    float NitroFlameIntensity = 0.0f;
    float ExhaustBackfireFlash = 0.0f;
    float SpeedLinesIntensity = 0.0f;
    std::vector<FSkidmarkSegment> NewSkidmarks;
    std::vector<FCollisionSparkBurst> NewSparkBursts;
};

class VEH_API FVehicleEffectsSystem
{
public:
    void Initialize(const FVehicleDefinition& InSpec);
    void UpdateSpec(const FVehicleDefinition& NewSpec) { Spec = NewSpec; }

    FVehicleEffectsFrameState Update(float DeltaTimeSec, const FVehiclePhysicsState& Physics);
    const FVehicleEffectsFrameState& GetFrameState() const { return CurrentState; }

private:
    FVehicleDefinition Spec;
    FVehicleEffectsFrameState CurrentState;
    std::array<bool, 4> bHasPrevSkidPoint = {false, false, false, false};
    std::array<FVec3, 4> PrevSkidPoints;
    float BackfireFlashTimer = 0.0f;
};

} // namespace ApexVehicle
