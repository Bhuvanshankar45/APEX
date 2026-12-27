#pragma once

/**
 * VehicleHUDModel.h
 * Complete Racing HUD data model & Mini-Map integration interface:
 * - Digital Speedometer (km/h & mph)
 * - RPM Meter & Redline Shift Light
 * - Gear Indicator & Auto/Manual badge
 * - Nitro Meter
 * - Mini-Map Integration Interface (IMiniMapProvider / FMiniMapFrameData)
 * - Current Racing Position, Lap Counter, Race Timer, Checkpoint Indicators, Race Progress
 */

#include "../VehiclePhysics/VehiclePhysicsSolver.h"

namespace ApexVehicle
{

struct FMiniMapBlip
{
    uint32_t EntityId = 0;
    bool bIsLocalPlayer = false;
    FVec3 WorldPositionMeters = FVec3::Zero();
    float HeadingYawDeg = 0.0f;
    float SpeedKmh = 0.0f;
    FColor4 BlipColor = FColor4(0.1f, 0.85f, 1.0f, 1.0f);
};

struct FMiniMapFrameData
{
    FVec3 PlayerPositionMeters = FVec3::Zero();
    float PlayerHeadingYawDeg = 0.0f;
    std::vector<FMiniMapBlip> OpponentBlips;
    std::vector<FVec3> TrackOutlinePointsMeters;
    FVec3 NextCheckpointPosMeters = FVec3::Zero();
    float RadarRangeMeters = 220.0f;
};

/** External race/world telemetry fed by the multiplayer & race infrastructure developer */
struct FRaceTelemetryInput
{
    int32_t CurrentPosition = 1;
    int32_t TotalRacers = 1;
    int32_t CurrentLap = 1;
    int32_t TotalLaps = 3;
    float CurrentLapTimeSec = 0.0f;
    float BestLapTimeSec = 0.0f;
    float TotalRaceTimeSec = 0.0f;
    int32_t NextCheckpointIndex = 0;
    int32_t TotalCheckpoints = 10;
    FVec3 NextCheckpointWorldMeters = FVec3::Zero();
    float LastSplitDeltaSec = 0.0f;
    float RaceProgressNormalized = 0.0f; // [0..1]
    std::vector<FMiniMapBlip> Opponents;
    std::vector<FVec3> TrackOutlinePointsMeters;
};

struct FVehicleHUDState
{
    // Speed & RPM & Gear & Nitro
    int32_t DisplaySpeed = 0;
    std::string SpeedUnit = "KM/H";
    float EngineRPM = 900.0f;
    float RedlineRPM = 8200.0f;
    float MaxRPM = 9000.0f;
    float RPMNormalized = 0.1f;
    bool bShiftLightWarning = false;
    std::string GearText = "1";
    std::string TransmissionBadge = "AUTO";
    float NitroNormalized = 1.0f;
    bool bNitroActive = false;
    float TurboBoostBar = 0.0f;

    // Assists & Lighting Indicators
    bool bABSActive = false;
    bool bTCSActive = false;
    bool bHeadlightsOn = false;
    bool bLeftIndicatorBlink = false;
    bool bRightIndicatorBlink = false;
    float VehicleIntegrityPercent = 100.0f;

    // Race HUD Elements
    std::string PositionText = "1st / 1";
    std::string LapText = "LAP 1 / 3";
    std::string CurrentLapTimeText = "00:00.000";
    std::string BestLapTimeText = "--:--.---";
    std::string TotalRaceTimeText = "00:00.000";
    std::string CheckpointText = "CP 1 / 10";
    float DistanceToCheckpointMeters = 0.0f;
    float CheckpointBearingDeg = 0.0f; // Relative to vehicle forward [-180..180]
    float LastSplitDeltaSec = 0.0f;
    float RaceProgressNormalized = 0.0f;
    std::string RaceProgressText = "0%";

    // Drift display
    bool bIsDrifting = false;
    float DriftAngleDeg = 0.0f;
    int32_t SessionDriftScore = 0;

    // Mini-map
    FMiniMapFrameData MiniMap;
};

class VEH_API FVehicleHUDModel
{
public:
    void SetUseMph(bool bInUseMph) { bUseMph = bInUseMph; }
    bool GetUseMph() const { return bUseMph; }

    FVehicleHUDState BuildHUDState(
        const FVehicleDefinition& Spec,
        const FVehiclePhysicsState& Physics,
        const FRaceTelemetryInput& RaceData) const;

    static std::string FormatRaceTime(float TimeSec);
    static std::string FormatOrdinal(int32_t Position);

private:
    bool bUseMph = false;
};

} // namespace ApexVehicle
