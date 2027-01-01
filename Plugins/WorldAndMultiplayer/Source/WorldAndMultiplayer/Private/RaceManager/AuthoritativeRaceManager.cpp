#include "RaceManager/AuthoritativeRaceManager.h"
#include "CheckpointSystem/CheckpointTrackManager.h"
#include "ServerIntegration/ServerIntegrationSubsystem.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"

void UAuthoritativeRaceManager::InitializeRace(const FString& InRaceId, ERacingMode InMode, int32 InTotalLaps, const TArray<FString>& PlayerIds)
{
    RaceId = InRaceId;
    Mode = InMode;
    TotalLaps = (InMode == ERacingMode::SprintRacing || InMode == ERacingMode::DragRacing) ? 1 : FMath::Max(1, InTotalLaps);
    RegisteredPlayers = PlayerIds;
    FinishTimes.Empty();
    DriftScores.Empty();
    EliminatedPlayers.Empty();
    RaceElapsedSeconds = 0.0f;
    NextEliminationTime = 30.0f;
    Phase = ERaceLifecyclePhase::WaitingForGrid;

    if (UWorld* World = GetWorld())
    {
        if (UCheckpointTrackManager* CP = World->GetSubsystem<UCheckpointTrackManager>())
        {
            for (const FString& Pid : RegisteredPlayers)
            {
                CP->ResetPlayerProgress(Pid);
            }
        }
    }
}

void UAuthoritativeRaceManager::BeginStartingLightsCountdown(float CountdownSeconds)
{
    CountdownRemaining = FMath::Max(1.0f, CountdownSeconds);
    Phase = ERaceLifecyclePhase::StartingLightsCountdown;
}

void UAuthoritativeRaceManager::RecordDriftPoints(const FString& PlayerId, int32 DeltaPoints)
{
    if (Phase != ERaceLifecyclePhase::Racing || DeltaPoints <= 0) return;
    DriftScores.FindOrAdd(PlayerId) += DeltaPoints;
}

void UAuthoritativeRaceManager::TickRace(float DeltaSeconds, const TMap<FString, FVehicleNetworkState>& AuthoritativeStates)
{
    UWorld* World = GetWorld();
    UCheckpointTrackManager* CP = World ? World->GetSubsystem<UCheckpointTrackManager>() : nullptr;
    UServerIntegrationSubsystem* Integration = (World && World->GetGameInstance())
        ? World->GetGameInstance()->GetSubsystem<UServerIntegrationSubsystem>()
        : nullptr;

    if (Phase == ERaceLifecyclePhase::StartingLightsCountdown)
    {
        CountdownRemaining -= DeltaSeconds;
        if (CountdownRemaining <= 0.0f)
        {
            Phase = ERaceLifecyclePhase::Racing;
            if (Integration)
            {
                FRaceStartInfo Info;
                Info.RaceId = RaceId;
                Info.Mode = Mode;
                Info.TotalLaps = TotalLaps;
                Info.TotalCheckpoints = CP ? CP->GetCheckpointCount() : 0;
                Info.PlayerCount = RegisteredPlayers.Num();
                Info.ServerStartTimestampMs = FPlatformTime::Seconds() * 1000.0;
                Integration->NotifyRaceStarted(Info);
            }
        }
        return;
    }

    if (Phase != ERaceLifecyclePhase::Racing) return;
    RaceElapsedSeconds += DeltaSeconds;

    struct FProgressEntry { FString PlayerId; float Progress; };
    TArray<FProgressEntry> Standings;

    for (const FString& Pid : RegisteredPlayers)
    {
        if (EliminatedPlayers.Contains(Pid)) continue;
        const FVehicleNetworkState* State = AuthoritativeStates.Find(Pid);
        if (!State) continue;

        if (CP && !FinishTimes.Contains(Pid))
        {
            int32 ReachedCP = -1, Lap = 1;
            bool bJustFinished = false;
            if (CP->ValidateAndAdvancePlayer(Pid, State->Position, RaceElapsedSeconds, ReachedCP, Lap, bJustFinished))
            {
                if (Integration)
                {
                    Integration->NotifyCheckpointReached(Pid, ReachedCP, Lap, RaceElapsedSeconds);
                }
                if (bJustFinished)
                {
                    FinishTimes.Add(Pid, RaceElapsedSeconds);
                }
            }
        }

        const float Prog = CP ? CP->ComputeNormalizedProgress(Pid, State->Position) : 0.0f;
        Standings.Add({Pid, FinishTimes.Contains(Pid) ? 2.0f - (FinishTimes[Pid] * 0.0001f) : Prog});
    }

    Standings.Sort([](const FProgressEntry& A, const FProgressEntry& B) { return A.Progress > B.Progress; });

    for (int32 RankIdx = 0; RankIdx < Standings.Num(); ++RankIdx)
    {
        if (Integration)
        {
            Integration->NotifyPlayerPositionUpdated(Standings[RankIdx].PlayerId, RankIdx + 1, 1, FMath::Clamp(Standings[RankIdx].Progress, 0.0f, 1.0f));
        }
    }

    if (Mode == ERacingMode::Elimination && RaceElapsedSeconds >= NextEliminationTime && Standings.Num() > 1)
    {
        const FString LastPid = Standings.Last().PlayerId;
        EliminatedPlayers.Add(LastPid);
        if (Integration)
        {
            Integration->NotifyPlayerLeftRace(LastPid, ELeaveReason::Eliminated);
        }
        NextEliminationTime += 25.0f;
    }

    const int32 ActiveRemaining = RegisteredPlayers.Num() - EliminatedPlayers.Num();
    if (FinishTimes.Num() >= ActiveRemaining && ActiveRemaining > 0)
    {
        FinalizeRaceAndDistributeRewards();
    }
}

void UAuthoritativeRaceManager::FinalizeRaceAndDistributeRewards()
{
    Phase = ERaceLifecyclePhase::Finished;
    FinalResults = FRaceResultSummary();
    FinalResults.RaceId = RaceId;
    FinalResults.Mode = Mode;
    FinalResults.bServerValidated = true;

    TArray<FString> Sorted = RegisteredPlayers;
    Sorted.Sort([this](const FString& A, const FString& B)
    {
        const float* TA = FinishTimes.Find(A);
        const float* TB = FinishTimes.Find(B);
        if (TA && TB) return *TA < *TB;
        if (TA) return true;
        if (TB) return false;
        return DriftScores.FindRef(A) > DriftScores.FindRef(B);
    });

    for (int32 i = 0; i < Sorted.Num(); ++i)
    {
        FRacePlayerResult R;
        R.PlayerId = Sorted[i];
        R.DisplayName = Sorted[i];
        R.FinalRank = i + 1;
        R.TotalTimeSeconds = FinishTimes.FindRef(Sorted[i]);
        R.DriftScore = DriftScores.FindRef(Sorted[i]);
        R.bDisqualified = EliminatedPlayers.Contains(Sorted[i]);
        // Server-authoritative reward curve
        R.XPAwarded = R.bDisqualified ? 150 : FMath::Max(250, 2000 - i * 175);
        R.CurrencyAwarded = R.bDisqualified ? 500 : FMath::Max(1000, 10000 - i * 1000);
        FinalResults.Standings.Add(R);
    }

    if (FinalResults.Standings.Num() > 0)
    {
        FinalResults.WinnerPlayerId = FinalResults.Standings[0].PlayerId;
    }

    if (UWorld* World = GetWorld())
    {
        if (UServerIntegrationSubsystem* Integration = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UServerIntegrationSubsystem>() : nullptr)
        {
            Integration->NotifyRaceFinished(FinalResults);
        }
    }
}
