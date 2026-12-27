#include "VehicleTestTrack.h"

namespace ApexVehicle
{

FVehicleTestTrack::FVehicleTestTrack()
{
    // Generate a smooth closed-loop circuit (~1,650m) with straights, high-speed sweepers, and a chicane
    constexpr int NumSamples = 160;
    Centerline.reserve(NumSamples);

    for (int i = 0; i < NumSamples; ++i)
    {
        const float T = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(NumSamples);
        // Parametric closed track curve (elongated circuit with gentle S-bend)
        const float X = 260.0f * std::sin(T) + 45.0f * std::sin(2.0f * T);
        const float Y = 175.0f * (1.0f - std::cos(T)) + 32.0f * std::sin(3.0f * T);
        Centerline.emplace_back(X, Y, 0.0f);
    }

    // Place 10 evenly spaced checkpoints around the circuit
    constexpr int NumCP = 10;
    Checkpoints.reserve(NumCP);
    for (int c = 0; c < NumCP; ++c)
    {
        const size_t Idx = (c * Centerline.size()) / NumCP;
        const size_t NextIdx = (Idx + 1) % Centerline.size();
        const FVec3 Dir = (Centerline[NextIdx] - Centerline[Idx]).Normalized();
        Checkpoints.push_back({c, Centerline[Idx], Dir, TrackHalfWidthMeters + 4.0f});
    }

    BestSectorTimes.assign(NumCP, 0.0f);
    ResetRace(3);
}

void FVehicleTestTrack::ResetRace(int32_t InTotalLaps)
{
    TotalLaps = std::max(1, InTotalLaps);
    CurrentLap = 1;
    CompletedLaps = 0;
    NextCheckpointIdx = 1 % static_cast<int32_t>(Checkpoints.size());
    bRaceFinished = false;
    CurrentLapTimeSec = 0.0f;
    BestLapTimeSec = 0.0f;
    TotalRaceTimeSec = 0.0f;
    LastSplitDeltaSec = 0.0f;
    std::fill(BestSectorTimes.begin(), BestSectorTimes.end(), 0.0f);
}

FVec3 FVehicleTestTrack::GetStartGridPosition() const
{
    return Centerline.empty() ? FVec3::Zero() : Centerline[0];
}

FQuat4 FVehicleTestTrack::GetStartGridRotation() const
{
    if (Centerline.size() < 2) return FQuat4::Identity();
    const FVec3 Dir = (Centerline[1] - Centerline[0]).Normalized();
    const float YawDeg = std::atan2(Dir.Y, Dir.X) * kRadToDeg;
    return FQuat4::FromRotator(FRotator3(0.0f, YawDeg, 0.0f));
}

float FVehicleTestTrack::ComputeDistanceToTrackCenterline(const FVec3& Pos, size_t& OutClosestIdx) const
{
    float MinDistSq = 1e12f;
    OutClosestIdx = 0;
    for (size_t i = 0; i < Centerline.size(); ++i)
    {
        const FVec3 D = Pos - Centerline[i];
        const float DSq = D.X * D.X + D.Y * D.Y;
        if (DSq < MinDistSq)
        {
            MinDistSq = DSq;
            OutClosestIdx = i;
        }
    }
    return std::sqrt(MinDistSq);
}

FGroundContactSample FVehicleTestTrack::QueryGround(const FVec3& WorldPosMeters) const
{
    FGroundContactSample Sample;
    Sample.bHit = true;
    Sample.GroundHeightMeters = 0.0f;
    Sample.GroundNormal = FVec3::Up();

    size_t ClosestIdx = 0;
    const float DistFromCenter = ComputeDistanceToTrackCenterline(WorldPosMeters, ClosestIdx);

    // Wet skidpad test section on backstretch (indices 70..85)
    const bool bWetZone = (ClosestIdx >= 70 && ClosestIdx <= 85);

    if (DistFromCenter <= TrackHalfWidthMeters - CurbWidthMeters)
    {
        Sample.Surface = bWetZone ? ESurfaceType::WetAsphalt : ESurfaceType::Asphalt;
    }
    else if (DistFromCenter <= TrackHalfWidthMeters)
    {
        Sample.Surface = ESurfaceType::Curb;
        Sample.GroundHeightMeters = 0.025f;
    }
    else
    {
        Sample.Surface = ESurfaceType::Gravel;
    }
    return Sample;
}

FBarrierHitResult FVehicleTestTrack::CheckBarrierCollision(const FVec3& VehiclePosMeters, float VehicleRadiusMeters) const
{
    FBarrierHitResult Hit;
    size_t ClosestIdx = 0;
    const float DistFromCenter = ComputeDistanceToTrackCenterline(VehiclePosMeters, ClosestIdx);
    const float BarrierRadius = TrackHalfWidthMeters + GravelShoulderWidthMeters;

    if (DistFromCenter + VehicleRadiusMeters > BarrierRadius)
    {
        const FVec3 ToCenter = (Centerline[ClosestIdx] - VehiclePosMeters);
        const FVec3 Normal2D = FVec3(ToCenter.X, ToCenter.Y, 0.0f).Normalized();
        Hit.bCollided = true;
        Hit.ContactNormal = Normal2D;
        Hit.PenetrationMeters = (DistFromCenter + VehicleRadiusMeters) - BarrierRadius;
        Hit.ContactPointMeters = VehiclePosMeters - Normal2D * VehicleRadiusMeters;
    }
    return Hit;
}

FVec3 FVehicleTestTrack::GetNextTargetDirection(const FVec3& FromPosMeters) const
{
    size_t ClosestIdx = 0;
    ComputeDistanceToTrackCenterline(FromPosMeters, ClosestIdx);
    const size_t LookAheadIdx = (ClosestIdx + 4) % Centerline.size();
    return (Centerline[LookAheadIdx] - FromPosMeters).Normalized();
}

void FVehicleTestTrack::UpdateProgress(float DeltaTimeSec, const FVec3& VehiclePosMeters)
{
    if (bRaceFinished || Checkpoints.empty()) return;

    CurrentLapTimeSec += DeltaTimeSec;
    TotalRaceTimeSec += DeltaTimeSec;

    const FTrackCheckpoint& CP = Checkpoints[NextCheckpointIdx];
    const float DistToCP = (VehiclePosMeters - CP.CenterMeters).Size2D();
    if (DistToCP <= CP.GateHalfWidthMeters)
    {
        if (BestSectorTimes[NextCheckpointIdx] <= 0.0f)
        {
            BestSectorTimes[NextCheckpointIdx] = CurrentLapTimeSec;
            LastSplitDeltaSec = 0.0f;
        }
        else
        {
            LastSplitDeltaSec = CurrentLapTimeSec - BestSectorTimes[NextCheckpointIdx];
            if (CurrentLapTimeSec < BestSectorTimes[NextCheckpointIdx])
            {
                BestSectorTimes[NextCheckpointIdx] = CurrentLapTimeSec;
            }
        }

        if (NextCheckpointIdx == 0)
        {
            // Crossed start/finish line completing a lap
            ++CompletedLaps;
            if (BestLapTimeSec <= 0.0f || CurrentLapTimeSec < BestLapTimeSec)
            {
                BestLapTimeSec = CurrentLapTimeSec;
            }
            CurrentLapTimeSec = 0.0f;
            if (CompletedLaps >= TotalLaps)
            {
                bRaceFinished = true;
            }
            else
            {
                ++CurrentLap;
            }
        }

        NextCheckpointIdx = (NextCheckpointIdx + 1) % static_cast<int32_t>(Checkpoints.size());
    }
}

FRaceTelemetryInput FVehicleTestTrack::BuildRaceTelemetry() const
{
    FRaceTelemetryInput Out;
    Out.CurrentPosition = 1;
    Out.TotalRacers = 1;
    Out.CurrentLap = CurrentLap;
    Out.TotalLaps = TotalLaps;
    Out.CurrentLapTimeSec = CurrentLapTimeSec;
    Out.BestLapTimeSec = BestLapTimeSec;
    Out.TotalRaceTimeSec = TotalRaceTimeSec;
    Out.NextCheckpointIndex = NextCheckpointIdx;
    Out.TotalCheckpoints = static_cast<int32_t>(Checkpoints.size());
    Out.NextCheckpointWorldMeters = Checkpoints[NextCheckpointIdx].CenterMeters;
    Out.LastSplitDeltaSec = LastSplitDeltaSec;
    Out.TrackOutlinePointsMeters = Centerline;

    const int32_t NumCP = static_cast<int32_t>(Checkpoints.size());
    const int32_t CompletedCPsThisLap = (NextCheckpointIdx == 0) ? NumCP : (NextCheckpointIdx - 1);
    const float TotalProgress = (static_cast<float>(CompletedLaps * NumCP + CompletedCPsThisLap)) /
                                static_cast<float>(std::max(1, TotalLaps * NumCP));
    Out.RaceProgressNormalized = bRaceFinished ? 1.0f : Clamp(TotalProgress, 0.0f, 1.0f);
    return Out;
}

} // namespace ApexVehicle
