#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ServerIntegration/VehicleNetworkState.h"
#include "VehicleNetReplicationComponent.generated.h"

/**
 * Handles high-frequency vehicle state buffering, cubic/linear network interpolation,
 * adaptive jitter compensation, and latency tracking for up to 16 networked vehicles.
 */
UCLASS(ClassGroup=(Networking), meta=(BlueprintSpawnableComponent))
class WORLDANDMULTIPLAYER_API UVehicleNetReplicationComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UVehicleNetReplicationComponent();

    UFUNCTION(BlueprintCallable, Category = "Networking")
    void PushAuthoritativeSnapshot(const FVehicleNetworkState& Snapshot);

    UFUNCTION(BlueprintCallable, Category = "Networking")
    bool SampleInterpolatedState(double RenderServerTimeMs, FVehicleNetworkState& OutState) const;

    UFUNCTION(BlueprintCallable, Category = "Networking")
    void UpdateLatencySample(float RoundTripTimeMs);

    UFUNCTION(BlueprintPure, Category = "Networking")
    float GetAdaptiveInterpDelayMs() const { return AdaptiveInterpDelayMs; }

    UFUNCTION(BlueprintPure, Category = "Networking")
    float GetSmoothedRttMs() const { return SmoothedRttMs; }

private:
    static constexpr int32 MaxBufferedSnapshots = 32;
    TArray<FVehicleNetworkState> SnapshotBuffer;
    float SmoothedRttMs = 50.0f;
    float AdaptiveInterpDelayMs = 90.0f;
};
