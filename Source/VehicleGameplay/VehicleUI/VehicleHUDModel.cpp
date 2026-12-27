#include "VehicleHUDModel.h"
#include <cstdio>

namespace ApexVehicle
{

std::string FVehicleHUDModel::FormatRaceTime(float TimeSec)
{
    if (TimeSec <= 0.0f) return "00:00.000";
    const int32_t TotalMs = static_cast<int32_t>(std::round(TimeSec * 1000.0f));
    const int32_t Minutes = TotalMs / 60000;
    const int32_t Seconds = (TotalMs / 1000) % 60;
    const int32_t Millis = TotalMs % 1000;
    char Buf[32];
    std::snprintf(Buf, sizeof(Buf), "%02d:%02d.%03d", Minutes, Seconds, Millis);
    return std::string(Buf);
}

std::string FVehicleHUDModel::FormatOrdinal(int32_t Position)
{
    const int32_t Mod100 = Position % 100;
    const char* Suffix = "th";
    if (Mod100 < 11 || Mod100 > 13)
    {
        switch (Position % 10)
        {
        case 1: Suffix = "st"; break;
        case 2: Suffix = "nd"; break;
        case 3: Suffix = "rd"; break;
        default: break;
        }
    }
    return std::to_string(Position) + Suffix;
}

FVehicleHUDState FVehicleHUDModel::BuildHUDState(
    const FVehicleDefinition& Spec,
    const FVehiclePhysicsState& P,
    const FRaceTelemetryInput& R) const
{
    FVehicleHUDState H;

    H.DisplaySpeed = static_cast<int32_t>(std::round(bUseMph ? MsToMph(P.SpeedMs) : P.SpeedKmh));
    H.SpeedUnit = bUseMph ? "MPH" : "KM/H";

    H.EngineRPM = P.EngineRPM;
    H.RedlineRPM = Spec.Engine.RedlineRPM;
    H.MaxRPM = Spec.Engine.RevLimiterRPM + 250.0f;
    H.RPMNormalized = Clamp(P.EngineRPM / std::max(1000.0f, H.MaxRPM), 0.0f, 1.0f);
    H.bShiftLightWarning = (P.EngineRPM >= Spec.Engine.RedlineRPM * 0.92f);

    if (P.CurrentGear == -1) H.GearText = "R";
    else if (P.CurrentGear == 0) H.GearText = "N";
    else H.GearText = std::to_string(P.CurrentGear);

    H.TransmissionBadge = (P.TransmissionMode == ETransmissionMode::Automatic) ? "AUTO" : "MANUAL";
    H.NitroNormalized = Clamp(P.NitroUnits / std::max(1.0f, Spec.Nitro.CapacityUnits), 0.0f, 1.0f);
    H.bNitroActive = P.bNitroActive;
    H.TurboBoostBar = P.TurboBoostBar;

    H.bABSActive = P.Wheels[0].bABSActive || P.Wheels[1].bABSActive;
    H.bTCSActive = P.Wheels[2].bTCSActive || P.Wheels[3].bTCSActive;
    H.bHeadlightsOn = P.Lighting.bHeadlightsLow;
    H.bLeftIndicatorBlink = (P.Lighting.bLeftIndicator || P.Lighting.bHazards) && P.Lighting.bIndicatorBlinkOn;
    H.bRightIndicatorBlink = (P.Lighting.bRightIndicator || P.Lighting.bHazards) && P.Lighting.bIndicatorBlinkOn;
    H.VehicleIntegrityPercent = P.Damage.OverallIntegrity * 100.0f;

    // Race HUD
    H.PositionText = FormatOrdinal(std::max(1, R.CurrentPosition)) + " / " + std::to_string(std::max(1, R.TotalRacers));
    H.LapText = "LAP " + std::to_string(std::max(1, R.CurrentLap)) + " / " + std::to_string(std::max(1, R.TotalLaps));
    H.CurrentLapTimeText = FormatRaceTime(R.CurrentLapTimeSec);
    H.BestLapTimeText = (R.BestLapTimeSec > 0.0f) ? FormatRaceTime(R.BestLapTimeSec) : "--:--.---";
    H.TotalRaceTimeText = FormatRaceTime(R.TotalRaceTimeSec);
    H.CheckpointText = "CP " + std::to_string(R.NextCheckpointIndex + 1) + " / " + std::to_string(std::max(1, R.TotalCheckpoints));

    const FVec3 ToCP = R.NextCheckpointWorldMeters - P.PositionMeters;
    H.DistanceToCheckpointMeters = ToCP.Size2D();
    const float TargetYaw = std::atan2(ToCP.Y, ToCP.X) * kRadToDeg;
    const float CarYaw = P.Rotation.ToRotator().Yaw;
    H.CheckpointBearingDeg = FRotator3::NormalizeAxis(TargetYaw - CarYaw);
    H.LastSplitDeltaSec = R.LastSplitDeltaSec;

    H.RaceProgressNormalized = Clamp(R.RaceProgressNormalized, 0.0f, 1.0f);
    H.RaceProgressText = std::to_string(static_cast<int32_t>(std::round(H.RaceProgressNormalized * 100.0f))) + "%";

    H.bIsDrifting = P.bIsDrifting;
    H.DriftAngleDeg = P.DriftAngleDeg;
    H.SessionDriftScore = static_cast<int32_t>(std::round(P.SessionDriftScore));

    // Mini-Map Integration Data
    H.MiniMap.PlayerPositionMeters = P.PositionMeters;
    H.MiniMap.PlayerHeadingYawDeg = CarYaw;
    H.MiniMap.OpponentBlips = R.Opponents;
    H.MiniMap.TrackOutlinePointsMeters = R.TrackOutlinePointsMeters;
    H.MiniMap.NextCheckpointPosMeters = R.NextCheckpointWorldMeters;
    return H;
}

} // namespace ApexVehicle
