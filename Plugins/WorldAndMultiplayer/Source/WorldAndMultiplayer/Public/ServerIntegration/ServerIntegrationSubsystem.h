#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ServerIntegration/VehicleNetworkState.h"
#include "ServerIntegration/WorldAndMultiplayerEvents.h"
#include "ServerIntegrationSubsystem.generated.h"

/**
 * Central integration hub exposed to the Vehicle Developer.
 * Broadcasts all required race lifecycle events and accepts local vehicle telemetry.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UServerIntegrationSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // --- Required Integration Events ---
    UPROPERTY(BlueprintAssignable, Category = "Integration|Events")
    FOnPlayerJoinedRaceSignature OnPlayerJoinedRace;

    UPROPERTY(BlueprintAssignable, Category = "Integration|Events")
    FOnPlayerLeftRaceSignature OnPlayerLeftRace;

    UPROPERTY(BlueprintAssignable, Category = "Integration|Events")
    FOnRaceStartedSignature OnRaceStarted;

    UPROPERTY(BlueprintAssignable, Category = "Integration|Events")
    FOnCheckpointReachedSignature OnCheckpointReached;

    UPROPERTY(BlueprintAssignable, Category = "Integration|Events")
    FOnRaceFinishedSignature OnRaceFinished;

    UPROPERTY(BlueprintAssignable, Category = "Integration|Events")
    FOnPlayerPositionUpdatedSignature OnPlayerPositionUpdated;

    /** Called by the Vehicle Developer's local pawn each network tick to submit telemetry. */
    UFUNCTION(BlueprintCallable, Category = "Integration|Vehicle")
    void SubmitLocalVehicleState(const FVehicleNetworkState& State);

    /** Returns the latest interpolated state for a remote player's vehicle. */
    UFUNCTION(BlueprintCallable, Category = "Integration|Vehicle")
    bool GetRemoteVehicleState(const FString& PlayerId, FVehicleNetworkState& OutState) const;

    // Internal dispatchers called by RaceManager / Multiplayer subsystems
    void NotifyPlayerJoinedRace(const FString& PlayerId, int32 GridSlotIndex);
    void NotifyPlayerLeftRace(const FString& PlayerId, ELeaveReason Reason);
    void NotifyRaceStarted(const FRaceStartInfo& RaceInfo);
    void NotifyCheckpointReached(const FString& PlayerId, int32 CheckpointIndex, int32 LapIndex, float SplitTimeSeconds);
    void NotifyRaceFinished(const FRaceResultSummary& Results);
    void NotifyPlayerPositionUpdated(const FString& PlayerId, int32 Rank, int32 Lap, float ProgressNormalized);
    void UpdateRemoteVehicleState(const FVehicleNetworkState& State);

private:
    TMap<FString, FVehicleNetworkState> CachedRemoteStates;
    FVehicleNetworkState LatestLocalState;
};
