#pragma once

/**
 * VehicleTestTrack.h
 * Built-in standalone 3D test track circuit with:
 * - Closed racing loop (straights, sweepers, hairpin, chicane)
 * - Surface zones (Asphalt, Curb, Gravel shoulder, Wet skidpad)
 * - Outer/inner safety barriers with collision normal/penetration queries
 * - Checkpoints, lap timer, best lap tracking, and mini-map spline points
 */

#include "../VehicleUI/VehicleHUDModel.h"

namespace ApexVehicle
{

struct FTrackCheckpoint
{
    int32_t Index = 0;
    FVec3 CenterMeters = FVec3::Zero();
    FVec3 ForwardDir = FVec3::Forward();
    float GateHalfWidthMeters = 14.0f;
};

struct FBarrierHitResult
{
    bool bCollided = false;
    FVec3 ContactPointMeters = FVec3::Zero();
    FVec3 ContactNormal = FVec3::Up();
    float PenetrationMeters = 0.0f;
};

class VEH_API FVehicleTestTrack
{
public:
    FVehicleTestTrack();

    void ResetRace(int32_t InTotalLaps = 3);
    void UpdateProgress(float DeltaTimeSec, const FVec3& VehiclePosMeters);

    /** Ground height + surface query for VehiclePhysicsSolver */
    FGroundContactSample QueryGround(const FVec3& WorldPosMeters) const;

    /** Barrier collision detection along track boundaries */
    FBarrierHitResult CheckBarrierCollision(const FVec3& VehiclePosMeters, float VehicleRadiusMeters = 1.15f) const;

    FVec3 GetStartGridPosition() const;
    FQuat4 GetStartGridRotation() const;
    FVec3 GetNextTargetDirection(const FVec3& FromPosMeters) const;

    const std::vector<FVec3>& GetCenterlinePoints() const { return Centerline; }
    const std::vector<FTrackCheckpoint>& GetCheckpoints() const { return Checkpoints; }
    FRaceTelemetryInput BuildRaceTelemetry() const;

    int32_t GetCompletedLaps() const { return CompletedLaps; }
    bool IsRaceFinished() const { return bRaceFinished; }
    float GetTrackHalfWidthMeters() const { return TrackHalfWidthMeters; }

private:
    float ComputeDistanceToTrackCenterline(const FVec3& Pos, size_t& OutClosestIdx) const;

    std::vector<FVec3> Centerline;
    std::vector<FTrackCheckpoint> Checkpoints;
    float TrackHalfWidthMeters = 10.5f;
    float CurbWidthMeters = 1.4f;
    float GravelShoulderWidthMeters = 5.0f;

    int32_t TotalLaps = 3;
    int32_t CurrentLap = 1;
    int32_t CompletedLaps = 0;
    int32_t NextCheckpointIdx = 1;
    bool bRaceFinished = false;

    float CurrentLapTimeSec = 0.0f;
    float BestLapTimeSec = 0.0f;
    float TotalRaceTimeSec = 0.0f;
    float LastSplitDeltaSec = 0.0f;
    std::vector<float> BestSectorTimes;
};

} // namespace ApexVehicle
