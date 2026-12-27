#pragma once

/**
 * VehicleDefinition.h
 * Complete vehicle physical, visual, audio, and interior/exterior specification.
 */

#include "../VehicleIntegration/VehicleTypes.h"

namespace ApexVehicle
{

struct FTorqueCurvePoint
{
    float RPM = 1000.0f;
    float TorqueNm = 200.0f;
};

struct FVehicleEngineSpec
{
    std::vector<FTorqueCurvePoint> TorqueCurve;
    float IdleRPM = 900.0f;
    float PeakPowerRPM = 7500.0f;
    float RedlineRPM = 8200.0f;
    float RevLimiterRPM = 8500.0f;
    float EngineInertia = 0.25f;      // kg*m^2
    float EngineBrakingNm = 65.0f;
    int32_t CylinderCount = 8;

    float SampleTorqueNm(float RPM) const
    {
        if (TorqueCurve.empty()) return 0.0f;
        if (RPM <= TorqueCurve.front().RPM) return TorqueCurve.front().TorqueNm;
        if (RPM >= TorqueCurve.back().RPM) return TorqueCurve.back().TorqueNm;
        for (size_t i = 0; i + 1 < TorqueCurve.size(); ++i)
        {
            const auto& A = TorqueCurve[i];
            const auto& B = TorqueCurve[i + 1];
            if (RPM >= A.RPM && RPM <= B.RPM)
            {
                const float T = (RPM - A.RPM) / std::max(1.0f, B.RPM - A.RPM);
                return Lerp(A.TorqueNm, B.TorqueNm, T);
            }
        }
        return TorqueCurve.back().TorqueNm;
    }
};

struct FVehicleTransmissionSpec
{
    std::vector<float> ForwardGearRatios; // 1..N
    float ReverseGearRatio = -3.4f;
    float FinalDriveRatio = 3.7f;
    float DrivetrainEfficiency = 0.88f;
    float ShiftTimeSec = 0.16f;
    float AutoUpshiftRPMRatio = 0.93f;
    float AutoDownshiftRPMRatio = 0.42f;
    float DifferentialLock = 0.45f; // 0 = open, 1 = welded/locked
};

struct FVehicleTurboSpec
{
    bool bEquipped = false;
    float MaxBoostBar = 1.2f;
    float SpoolRatePerSec = 2.4f;
    float MinSpoolRPM = 2400.0f;
    float BoostTorqueScale = 0.38f; // Extra torque multiplier per bar of boost
};

struct FVehicleNitroSpec
{
    bool bEquipped = true;
    float CapacityUnits = 100.0f;
    float ConsumptionPerSec = 22.0f;
    float RechargePerSec = 4.5f;
    float PowerMultiplier = 1.38f;
    float DirectThrustNewtons = 2200.0f;
};

struct FVehicleSuspensionSpec
{
    float FrontSpringStiffness = 58000.0f; // N/m
    float RearSpringStiffness = 54000.0f;
    float FrontDamperBump = 4200.0f;       // N*s/m
    float FrontDamperRebound = 5200.0f;
    float RearDamperBump = 4000.0f;
    float RearDamperRebound = 5000.0f;
    float AntiRollFront = 18000.0f;        // N/m
    float AntiRollRear = 15000.0f;
    float RestLengthMeters = 0.24f;
    float MaxTravelMeters = 0.14f;
};

struct FVehicleTireSpec
{
    float RadiusMeters = 0.34f;
    float WidthMeters = 0.275f;
    float PeakGripMu = 1.18f;
    float OptimalLongSlip = 0.12f;
    float OptimalLatSlipDeg = 8.5f;
    float DriftGripRetention = 0.72f; // Grip kept at high slip angles (>18 deg)
    float LoadSensitivity = 0.08f;    // Mu reduction under heavy normal load
    float RollingResistanceCoeff = 0.014f;
};

struct FVehicleBrakeSpec
{
    float MaxBrakeTorqueNm = 4400.0f; // Per wheel peak
    float FrontBrakeBias = 0.64f;     // [0.4..0.8]
    float HandbrakeTorqueNm = 3800.0f;
    bool bABSSupported = true;
    bool bTCSSupported = true;
};

struct FVehicleChassisSpec
{
    float MassKg = 1420.0f;
    float LengthMeters = 4.52f;
    float WidthMeters = 1.94f;
    float HeightMeters = 1.21f;
    float WheelbaseMeters = 2.68f;
    float TrackWidthMeters = 1.64f;
    float CoMHeightMeters = 0.44f;
    float FrontWeightBias = 0.48f; // 0.48 front / 0.52 rear
    float DragCoefficient = 0.31f;
    float FrontalAreaSqM = 2.12f;
    float DownforceCoefficient = 0.45f;
    float MaxSteeringAngleDeg = 34.0f;
    float AckermannFactor = 0.65f;
};

struct FVehicleVisualAnchors
{
    FVec3 CockpitCameraOffset = FVec3(-0.18f, -0.36f, 0.94f);
    FVec3 HoodCameraOffset = FVec3(0.45f, 0.0f, 1.06f);
    FVec3 BumperCameraOffset = FVec3(2.15f, 0.0f, 0.44f);
    FVec3 SteeringWheelCenter = FVec3(0.32f, -0.36f, 0.74f);
    float SteeringWheelRadius = 0.175f;
    float CabinHeightScale = 1.0f;
    float NoseSlope = 0.35f;
    float RearDeckHeight = 0.86f;
    FColor4 DefaultPaint = FColor4(0.85f, 0.12f, 0.14f, 1.0f);
    EPaintFinish DefaultFinish = EPaintFinish::GlossMetallic;
};

struct FVehicleAudioProfile
{
    float BasePitchHz = 42.0f;
    float ExhaustBassGain = 0.85f;
    float IntakeSnarlGain = 0.65f;
    float TurboWhineGain = 0.35f;
    float ExhaustCrackleTendency = 0.55f;
};

/** Master blueprint for any vehicle in the catalog */
struct FVehicleDefinition
{
    std::string Id;
    std::string DisplayName;
    std::string Manufacturer;
    std::string Description;
    EVehicleClass VehicleClass = EVehicleClass::Supercar;
    EDrivetrainType Drivetrain = EDrivetrainType::RWD;
    int32_t PurchasePriceCredits = 100000;
    bool bUnlockedByDefault = false;

    FVehicleChassisSpec Chassis;
    FVehicleEngineSpec Engine;
    FVehicleTransmissionSpec Transmission;
    FVehicleTurboSpec Turbo;
    FVehicleNitroSpec Nitro;
    FVehicleSuspensionSpec Suspension;
    FVehicleTireSpec Tires;
    FVehicleBrakeSpec Brakes;
    FVehicleVisualAnchors Visuals;
    FVehicleAudioProfile Audio;
};

} // namespace ApexVehicle
