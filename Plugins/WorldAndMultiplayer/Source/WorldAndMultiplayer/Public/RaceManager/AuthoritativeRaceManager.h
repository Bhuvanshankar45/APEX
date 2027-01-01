#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ServerIntegration/WorldAndMultiplayerEvents.h"
#include "ServerIntegration/VehicleNetworkState.h"
#include "AuthoritativeRaceManager.generated.h"

UENUM(BlueprintType)
enum class ERaceLifecyclePhase : uint8
{
    WaitingForGrid,
    StartingLightsCountdown,
    Racing,
    Finished
};

/**
 * Authoritative Race Manager supporting all 12 racing modes, starting grid & lights,
 * live position ranking, elimination, podium determination, and server-validated rewards.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UAuthoritativeRaceManager : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "RaceManager")
    void InitializeRace(const FString& InRaceId, ERacingMode InMode, int32 InTotalLaps, const TArray<FString>& PlayerIds);

    UFUNCTION(BlueprintCallable, Category = "RaceManager")
    void BeginStartingLightsCountdown(float CountdownSeconds = 3.0f);

    UFUNCTION(BlueprintCallable, Category = "RaceManager")
    void TickRace(float DeltaSeconds, const TMap<FString, FVehicleNetworkState>& AuthoritativeStates);

    UFUNCTION(BlueprintCallable, Category = "RaceManager")
    void RecordDriftPoints(const FString& PlayerId, int32 DeltaPoints);

    UFUNCTION(BlueprintPure, Category = "RaceManager")
    ERaceLifecyclePhase GetRacePhase() const { return Phase; }

    UFUNCTION(BlueprintPure, Category = "RaceManager")
    float GetRaceElapsedSeconds() const { return RaceElapsedSeconds; }

    UFUNCTION(BlueprintPure, Category = "RaceManager")
    FRaceResultSummary GetFinalResults() const { return FinalResults; }

private:
    void FinalizeRaceAndDistributeRewards();

    FString RaceId;
    ERacingMode Mode = ERacingMode::CircuitRacing;
    ERaceLifecyclePhase Phase = ERaceLifecyclePhase::WaitingForGrid;
    int32 TotalLaps = 3;
    float CountdownRemaining = 0.0f;
    float RaceElapsedSeconds = 0.0f;
    TArray<FString> RegisteredPlayers;
    TMap<FString, float> FinishTimes;
    TMap<FString, int32> DriftScores;
    TSet<FString> EliminatedPlayers;
    float NextEliminationTime = 30.0f;
    FRaceResultSummary FinalResults;
};
