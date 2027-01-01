#include "Networking/VehicleNetReplicationComponent.h"

UVehicleNetReplicationComponent::UVehicleNetReplicationComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UVehicleNetReplicationComponent::PushAuthoritativeSnapshot(const FVehicleNetworkState& Snapshot)
{
    if (SnapshotBuffer.Num() > 0 && Snapshot.ServerTimestampMs <= SnapshotBuffer.Last().ServerTimestampMs)
    {
        return; // Drop out-of-order stale packet
    }
    SnapshotBuffer.Add(Snapshot);
    if (SnapshotBuffer.Num() > MaxBufferedSnapshots)
    {
        SnapshotBuffer.RemoveAt(0);
    }
}

bool UVehicleNetReplicationComponent::SampleInterpolatedState(double RenderServerTimeMs, FVehicleNetworkState& OutState) const
{
    if (SnapshotBuffer.Num() == 0) return false;
    if (SnapshotBuffer.Num() == 1 || RenderServerTimeMs <= SnapshotBuffer[0].ServerTimestampMs)
    {
        OutState = SnapshotBuffer[0];
        return true;
    }

    const int32 LastIdx = SnapshotBuffer.Num() - 1;
    if (RenderServerTimeMs >= SnapshotBuffer[LastIdx].ServerTimestampMs)
    {
        // Bounded dead-reckoning extrapolation up to 150ms
        OutState = SnapshotBuffer[LastIdx];
        const double ExtrapSec = FMath::Min(0.15, (RenderServerTimeMs - OutState.ServerTimestampMs) / 1000.0);
        const float SpeedCmPerSec = (OutState.Speed / 3.6f) * 100.0f;
        OutState.Position += OutState.Rotation.Vector() * SpeedCmPerSec * static_cast<float>(ExtrapSec);
        return true;
    }

    for (int32 i = 0; i < LastIdx; ++i)
    {
        const FVehicleNetworkState& A = SnapshotBuffer[i];
        const FVehicleNetworkState& B = SnapshotBuffer[i + 1];
        if (RenderServerTimeMs >= A.ServerTimestampMs && RenderServerTimeMs <= B.ServerTimestampMs)
        {
            const double Span = FMath::Max(1.0, B.ServerTimestampMs - A.ServerTimestampMs);
            const float Alpha = static_cast<float>((RenderServerTimeMs - A.ServerTimestampMs) / Span);

            OutState = B;
            OutState.Position = FMath::Lerp(A.Position, B.Position, Alpha);
            OutState.Rotation = FQuat::Slerp(A.Rotation.Quaternion(), B.Rotation.Quaternion(), Alpha).Rotator();
            OutState.Speed = FMath::Lerp(A.Speed, B.Speed, Alpha);
            OutState.Steering = FMath::Lerp(A.Steering, B.Steering, Alpha);
            OutState.Throttle = FMath::Lerp(A.Throttle, B.Throttle, Alpha);
            OutState.Brake = FMath::Lerp(A.Brake, B.Brake, Alpha);
            OutState.NitroAmount = FMath::Lerp(A.NitroAmount, B.NitroAmount, Alpha);
            OutState.ServerTimestampMs = RenderServerTimeMs;
            return true;
        }
    }
    return false;
}

void UVehicleNetReplicationComponent::UpdateLatencySample(float RoundTripTimeMs)
{
    SmoothedRttMs = FMath::Lerp(SmoothedRttMs, FMath::Clamp(RoundTripTimeMs, 1.0f, 1000.0f), 0.2f);
    AdaptiveInterpDelayMs = FMath::Clamp(SmoothedRttMs * 0.65f + 45.0f, 60.0f, 220.0f);
}
