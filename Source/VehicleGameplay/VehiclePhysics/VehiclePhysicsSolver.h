
#pragma once

/**
 * VehiclePhysicsSolver.h
 * Sub-stepped 4-wheel Pacejka-style vehicle dynamics, powertrain, turbo, nitro,
 * suspension, weight transfer, ABS/TCS, drifting, collision & damage solver.
 */

#include "../Vehicles/VehicleDefinition.h"

namespace ApexVehicle
{

struct FGroundContactSample
{
    bool bHit = true;
    float GroundHeightMeters = 0.0f;
    FVec3 GroundNormal = FVec3::Up();
    ESurfaceType Surface = ESurfaceType::Asphalt;
};

using FGroundQueryFn = std::function<FGroundContactSample(const FVec3& WorldPosMeters)>;

struct FVehicleAssistsConfig
{
    bool bABSEnabled = true;
    bool bTCSEnabled = true;
    bool bDriftStabilityAssist = true;
    float SpeedSensitiveSteering = 0.68f; // [0..1] keeps steering planted & realistic at high speed
};

struct FVehiclePhysicsEvents
{
    bool bGearShifted = false;
    int32_t NewGear = 1;
    bool bShiftWasUpshift = true;
    bool bBlowOffValveTriggered = false;
    bool bExhaustBackfireTriggered = false;
    bool bCollisionThisFrame = false;
    float LastCollisionSeverity = 0.0f; // 0..1
    FVec3 LastCollisionPoint = FVec3::Zero();
    FVec3 LastCollisionNormal = FVec3::Up();
};

struct FVehiclePhysicsState
{
    // Transform & Rigid Body Kinematics (SI: meters, seconds, radians)
    FVec3 PositionMeters = FVec3::Zero();
    FQuat4 Rotation = FQuat4::Identity();
    FVec3 LinearVelocityMs = FVec3::Zero();
    FVec3 AngularVelocityRadSec = FVec3::Zero();
    FVec3 LocalAccelerationMs2 = FVec3::Zero();

    // Derived speed & orientation telemetry
    float ForwardSpeedMs = 0.0f;
    float LateralSpeedMs = 0.0f;
    float SpeedMs = 0.0f;
    float SpeedKmh = 0.0f;
    float ChassisPitchDeg = 0.0f;
    float ChassisRollDeg = 0.0f;
    float VisualSteerWheelAngleDeg = 0.0f;

    // Powertrain & Boost
    float EngineRPM = 900.0f;
    float CurrentEngineTorqueNm = 0.0f;
    int32_t CurrentGear = 1; // -1=R, 0=N, 1..N
    ETransmissionMode TransmissionMode = ETransmissionMode::Automatic;
    bool bIsShifting = false;
    float ShiftTimerSec = 0.0f;
    float TurboBoostBar = 0.0f;
    float NitroUnits = 100.0f;
    bool bNitroActive = false;

    // Drift Telemetry
    float DriftAngleDeg = 0.0f;
    bool bIsDrifting = false;
    float CurrentDriftDurationSec = 0.0f;
    float SessionDriftScore = 0.0f;

    // Subsystems
    std::array<FWheelTelemetry, 4> Wheels;
    FVehicleLightingState Lighting;
    FVehicleDamageState Damage;
    FVehiclePhysicsEvents Events;

    // Input mirror for snapshots & HUD
    FVehicleInputState LastInput;
    double SimulationTimeSec = 0.0;
};

class VEH_API FVehiclePhysicsSolver
{
public:
    void Initialize(const FVehicleDefinition& InSpec, const FVec3& StartPosMeters, const FQuat4& StartRot);
    void UpdateSpecPreservingState(const FVehicleDefinition& NewSpec);
    void ResetAtTransform(const FVec3& PosMeters, const FQuat4& Rot);
    void RepairAllDamage();

    void SetAssists(const FVehicleAssistsConfig& InAssists) { Assists = InAssists; }
    const FVehicleAssistsConfig& GetAssists() const { return Assists; }

    void SetTransmissionMode(ETransmissionMode Mode) { State.TransmissionMode = Mode; }
    void SetGroundQuery(FGroundQueryFn QueryFn) { GroundQuery = std::move(QueryFn); }

    /** Advance physics with fixed internal substeps (120 Hz) */
    void Step(float DeltaTimeSec, const FVehicleInputState& Input);

    /** Apply collision impulse & localized zone damage */
    void ApplyCollisionImpact(
        const FVec3& ContactPointWorldMeters,
        const FVec3& ContactNormalWorld,
        float PenetrationDepthMeters,
        const FVec3& ObstacleVelocityMs = FVec3::Zero(),
        float ObstacleRestitution = 0.35f);

    const FVehicleDefinition& GetSpec() const { return Spec; }
    const FVehiclePhysicsState& GetState() const { return State; }
    FVehiclePhysicsState& GetMutableState() { return State; }

    static float GetSurfaceFrictionMultiplier(ESurfaceType Surface);
    static float GetSurfaceRollingResistanceMultiplier(ESurfaceType Surface);

private:
    void StepSubstep(float Dt, const FVehicleInputState& Input);
    void ProcessTransmission(float Dt, const FVehicleInputState& Input, float WheelSpeedMs);
    void UpdateLighting(float Dt, const FVehicleInputState& Input);

    FVehicleDefinition Spec;
    FVehicleAssistsConfig Assists;
    FVehiclePhysicsState State;
    FGroundQueryFn GroundQuery;

    float SmoothedSteerInput = 0.0f;
    float PreviousThrottle = 0.0f;
    float PreviousTurboBoost = 0.0f;
    float PrevForwardVelMs = 0.0f;
    float PrevLateralVelMs = 0.0f;
    float ABSPhaseTimer = 0.0f;
    float BackfireCooldownSec = 0.0f;
    bool bPrevShiftUp = false;
    bool bPrevShiftDown = false;
    bool bPrevToggleTrans = false;
    bool bPrevToggleHead = false;
    bool bPrevToggleHigh = false;
    bool bPrevLeftInd = false;
    bool bPrevRightInd = false;
    bool bPrevHazard = false;
};

} // namespace ApexVehicle
