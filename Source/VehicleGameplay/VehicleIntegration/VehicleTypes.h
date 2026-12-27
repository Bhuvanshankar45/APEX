#pragma once

/**
 * VehicleTypes.h
 * Core enumerations and engine-agnostic data structures shared across all 10 vehicle modules
 * and exposed to the multiplayer / open-world / race infrastructure developer.
 */

#include "VehicleEngineCompat.h"

namespace ApexVehicle
{

enum class EVehicleClass : uint8_t
{
    Supercar = 0,
    Hypercar,
    SportsCar,
    MuscleCar,
    DriftCar,
    RacingCar
};

enum class EDrivetrainType : uint8_t
{
    RWD = 0,
    FWD,
    AWD
};

enum class ETransmissionMode : uint8_t
{
    Automatic = 0,
    Manual
};

enum class ECameraMode : uint8_t
{
    ThirdPersonChase = 0,
    FirstPersonCockpit,
    Hood,
    Bumper,
    Cinematic
};

enum class ESurfaceType : uint8_t
{
    Asphalt = 0,
    WetAsphalt,
    Curb,
    Gravel,
    Dirt,
    Ice
};

enum class EControlSource : uint8_t
{
    Keyboard = 0,
    Gamepad,
    SteeringWheel,
    TouchButtons,
    TiltSteering
};

enum class EVehicleControlAuthority : uint8_t
{
    /** Vehicle runs local physics simulation and responds to local player inputs */
    LocalSimulated = 0,
    /** Vehicle is driven purely by network snapshots via interpolation (no competing local physics) */
    RemoteInterpolated
};

enum class EDamageZone : uint8_t
{
    Front = 0,
    Rear,
    Left,
    Right,
    Engine,
    Suspension,
    Transmission,
    Count
};

enum class EPaintFinish : uint8_t
{
    GlossMetallic = 0,
    Matte,
    Satin,
    Pearlescent,
    CarbonChrome
};

enum class EBodyKitType : uint8_t
{
    Stock = 0,
    StreetAero,
    WidebodyGT,
    TrackCarbon
};

enum class ESpoilerType : uint8_t
{
    None = 0,
    LipSpoiler,
    GTWing,
    SwanNeckTrackWing
};

enum class ERimStyle : uint8_t
{
    StockFiveSpoke = 0,
    MultiSpokeMesh,
    DeepDishDrift,
    ForgedMonoblock,
    AeroDisc,
    CenterLockRace
};

enum class ETireCompound : uint8_t
{
    Street = 0,
    Sport,
    SemiSlick,
    RacingSlick,
    DriftCompound,
    AllWeather
};

enum class EExhaustType : uint8_t
{
    StockSingle = 0,
    DualSport,
    QuadTitanium,
    CenterExitRace
};

enum class EDecalStyle : uint8_t
{
    None = 0,
    RacingStripes,
    SideNumberPlate,
    CarbonHood,
    SponsorLivery,
    DriftTribal
};

enum class EUpgradeStage : uint8_t
{
    Stock = 0,
    Stage1,
    Stage2,
    Stage3
};

/** Normalized driver input fed into the vehicle physics solver */
struct FVehicleInputState
{
    float Throttle = 0.0f;       // [0, 1]
    float Brake = 0.0f;          // [0, 1]
    float Steering = 0.0f;       // [-1 (Left), +1 (Right)]
    bool bHandbrake = false;
    bool bNitro = false;
    bool bShiftUpRequested = false;
    bool bShiftDownRequested = false;
    bool bToggleTransmissionRequested = false;
    bool bToggleHeadlightsRequested = false;
    bool bToggleHighBeamRequested = false;
    bool bLeftIndicatorRequested = false;
    bool bRightIndicatorRequested = false;
    bool bHazardLightsRequested = false;
    bool bCameraCycleRequested = false;
};

/** Functional vehicle lighting state */
struct FVehicleLightingState
{
    bool bHeadlightsLow = false;
    bool bHeadlightsHigh = false;
    bool bBrakeLights = false;
    float BrakeLightIntensity = 0.0f; // 0..1
    bool bReverseLights = false;
    bool bLeftIndicator = false;
    bool bRightIndicator = false;
    bool bHazards = false;
    bool bIndicatorBlinkOn = false;
    float IndicatorTimer = 0.0f;
    bool bInteriorDashLights = true;
    bool bNeonEnabled = false;
    FColor4 NeonColor = FColor4(0.0f, 0.85f, 1.0f, 1.0f);
    float NeonIntensity = 1.0f;
};

/** Per-wheel physics & visual telemetry (FL=0, FR=1, RL=2, RR=3) */
struct FWheelTelemetry
{
    bool bGrounded = true;
    ESurfaceType Surface = ESurfaceType::Asphalt;
    float Compression = 0.5f;         // [0 (droop), 1 (full bump)]
    float SuspensionOffsetMeters = 0.0f;
    float SteerAngleDeg = 0.0f;
    float SpinAngleRad = 0.0f;
    float AngularVelocityRadPerSec = 0.0f;
    float NormalLoadNewtons = 3500.0f;
    float LongitudinalSlip = 0.0f;
    float LateralSlipAngleDeg = 0.0f;
    float LongitudinalForceN = 0.0f;
    float LateralForceN = 0.0f;
    float BrakeTemperature = 0.0f;    // [0..1 normalized glow]
    float TireTemperature = 0.3f;     // [0..1]
    bool bABSActive = false;
    bool bTCSActive = false;
    FVec3 WorldContactPoint = FVec3::Zero();
};

/** Localized collision damage state */
struct FVehicleDamageState
{
    std::array<float, static_cast<size_t>(EDamageZone::Count)> ZoneDamage = {}; // [0 (intact) .. 1 (destroyed)]
    float OverallIntegrity = 1.0f; // [1 = pristine, 0 = wrecked]
    float SteeringPullBias = 0.0f; // [-0.15 .. +0.15] caused by suspension damage
    FVec3 LastImpactPointLocal = FVec3::Zero();
    FVec3 LastImpactNormal = FVec3::Up();
    float LastImpactImpulse = 0.0f;
    uint32_t CollisionCounter = 0;

    void Reset()
    {
        ZoneDamage.fill(0.0f);
        OverallIntegrity = 1.0f;
        SteeringPullBias = 0.0f;
        LastImpactImpulse = 0.0f;
    }

    float GetZone(EDamageZone Zone) const
    {
        return ZoneDamage[static_cast<size_t>(Zone)];
    }
};

/**
 * Engine-agnostic vehicle network snapshot for multiplayer synchronization.
 * Designed so the multiplayer developer can serialize/replicate this struct directly
 * over UE5 Replication, Iris, UDP, or WebSockets without conflicting physics controllers.
 */
struct FVehicleNetworkSnapshot
{
    uint32_t VehicleNetworkId = 0;
    uint32_t SequenceNumber = 0;
    double ServerTimestampSec = 0.0;

    FVec3 PositionMeters = FVec3::Zero();
    FQuat4 Rotation = FQuat4::Identity();
    FVec3 LinearVelocityMs = FVec3::Zero();
    FVec3 AngularVelocityRadSec = FVec3::Zero();

    float SteeringInput = 0.0f;
    float ThrottleInput = 0.0f;
    float BrakeInput = 0.0f;
    bool bHandbrake = false;
    bool bNitroActive = false;

    int32_t Gear = 1;            // -1=Reverse, 0=Neutral, 1..N=Forward
    float EngineRPM = 900.0f;
    float TurboBoostBar = 0.0f;
    float NitroRemaining = 1.0f; // [0..1]
    float SpeedMs = 0.0f;
    float DriftAngleDeg = 0.0f;
    bool bIsDrifting = false;

    std::array<float, 4> WheelSteerDeg = {0.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, 4> WheelSpinRad = {0.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, 4> WheelSuspensionOffsetM = {0.0f, 0.0f, 0.0f, 0.0f};

    bool bHeadlightsOn = false;
    bool bBrakeLightsOn = false;
    bool bLeftIndicator = false;
    bool bRightIndicator = false;
    bool bHazards = false;

    float OverallIntegrity = 1.0f;
    uint64_t CustomizationHash = 0;
};

/** Dynamically computed vehicle statistics shown in Garage & Comparison UI */
struct FVehiclePerformanceStats
{
    float Horsepower = 0.0f;
    float PeakTorqueNm = 0.0f;
    float CurbWeightKg = 0.0f;
    float EstimatedTopSpeedKmh = 0.0f;
    float EstimatedZeroToHundredSec = 0.0f;
    float BrakingRating = 0.0f;    // 0..100
    float HandlingRating = 0.0f;   // 0..100
    float AccelerationRating = 0.0f; // 0..100
    float TopSpeedRating = 0.0f;   // 0..100
    int32_t PerformanceIndex = 0;  // Overall PI score (e.g. 300..999)
};

} // namespace ApexVehicle
