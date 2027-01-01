#include "CheckpointSystem/CheckpointTrackManager.h"

void UCheckpointTrackManager::ConfigureTrack(const TArray<FRaceCheckpointDef>& InCheckpoints, int32 InTotalLaps, bool bInIsCircuit)
{
    Checkpoints = InCheckpoints;
    TotalLaps = FMath::Max(1, InTotalLaps);
    bIsCircuit = bInIsCircuit;
    PlayerProgress.Empty();
}

void UCheckpointTrackManager::ResetPlayerProgress(const FString& PlayerId)
{
    FPlayerCheckpointProgress Prog;
    Prog.CurrentLap = 1;
    Prog.NextCheckpointIndex = 0;
    Prog.LapStartTimeSeconds = 0.0f;
    Prog.BestLapSeconds = 0.0f;
    Prog.bFinished = false;
    PlayerProgress.Add(PlayerId, Prog);
}

bool UCheckpointTrackManager::ValidateAndAdvancePlayer(const FString& PlayerId, const FVector& PlayerPos, float RaceElapsedSeconds, int32& OutReachedCheckpoint, int32& OutLap, bool& bOutJustFinished)
{
    bOutJustFinished = false;
    if (Checkpoints.Num() == 0) return false;

    FPlayerCheckpointProgress& Prog = PlayerProgress.FindOrAdd(PlayerId);
    if (Prog.bFinished) return false;

    const FRaceCheckpointDef& ExpectedCP = Checkpoints[Prog.NextCheckpointIndex];
    const float Dist = FVector::Dist(PlayerPos, ExpectedCP.Location);
    if (Dist > ExpectedCP.GateRadiusCm)
    {
        return false;
    }

    OutReachedCheckpoint = Prog.NextCheckpointIndex;
    OutLap = Prog.CurrentLap;
    ++Prog.NextCheckpointIndex;

    if (Prog.NextCheckpointIndex >= Checkpoints.Num())
    {
        const float LapDuration = RaceElapsedSeconds - Prog.LapStartTimeSeconds;
        if (Prog.BestLapSeconds <= 0.0f || LapDuration < Prog.BestLapSeconds)
        {
            Prog.BestLapSeconds = LapDuration;
        }
        Prog.LapStartTimeSeconds = RaceElapsedSeconds;

        if (!bIsCircuit || Prog.CurrentLap >= TotalLaps)
        {
            Prog.bFinished = true;
            bOutJustFinished = true;
        }
        else
        {
            ++Prog.CurrentLap;
            Prog.NextCheckpointIndex = 0;
        }
    }
    return true;
}

float UCheckpointTrackManager::ComputeNormalizedProgress(const FString& PlayerId, const FVector& PlayerPos) const
{
    if (Checkpoints.Num() == 0) return 0.0f;
    const FPlayerCheckpointProgress* Prog = PlayerProgress.Find(PlayerId);
    if (!Prog) return 0.0f;
    if (Prog->bFinished) return 1.0f;

    const float TotalSteps = static_cast<float>(TotalLaps * Checkpoints.Num());
    const float CompletedSteps = static_cast<float>((Prog->CurrentLap - 1) * Checkpoints.Num() + Prog->NextCheckpointIndex);
    return FMath::Clamp(CompletedSteps / FMath::Max(1.0f, TotalSteps), 0.0f, 0.999f);
}
