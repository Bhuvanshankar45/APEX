#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CheckpointTrackManager.generated.h"

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FRaceCheckpointDef
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoints")
    int32 Index = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoints")
    FVector Location = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoints")
    float GateRadiusCm = 1200.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoints")
    bool bIsFinishLine = false;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FPlayerCheckpointProgress
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Checkpoints")
    int32 CurrentLap = 1;

    UPROPERTY(BlueprintReadOnly, Category = "Checkpoints")
    int32 NextCheckpointIndex = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Checkpoints")
    float LapStartTimeSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Checkpoints")
    float BestLapSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Checkpoints")
    bool bFinished = false;
};

/**
 * Server-authoritative checkpoint, sector split, lap tracking, and finish line validator.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UCheckpointTrackManager : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Checkpoints")
    void ConfigureTrack(const TArray<FRaceCheckpointDef>& InCheckpoints, int32 InTotalLaps, bool bInIsCircuit);

    UFUNCTION(BlueprintCallable, Category = "Checkpoints")
    void ResetPlayerProgress(const FString& PlayerId);

    /** Server-side check: returns true if player legitimately crossed their expected next checkpoint. */
    UFUNCTION(BlueprintCallable, Category = "Checkpoints")
    bool ValidateAndAdvancePlayer(const FString& PlayerId, const FVector& PlayerPos, float RaceElapsedSeconds, int32& OutReachedCheckpoint, int32& OutLap, bool& bOutJustFinished);

    UFUNCTION(BlueprintPure, Category = "Checkpoints")
    float ComputeNormalizedProgress(const FString& PlayerId, const FVector& PlayerPos) const;

    UFUNCTION(BlueprintPure, Category = "Checkpoints")
    int32 GetCheckpointCount() const { return Checkpoints.Num(); }

private:
    TArray<FRaceCheckpointDef> Checkpoints;
    TMap<FString, FPlayerCheckpointProgress> PlayerProgress;
    int32 TotalLaps = 3;
    bool bIsCircuit = true;
};
