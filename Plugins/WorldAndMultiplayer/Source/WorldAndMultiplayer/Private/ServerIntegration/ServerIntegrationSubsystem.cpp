#include "ServerIntegration/ServerIntegrationSubsystem.h"
#include "WorldAndMultiplayerModule.h"

void UServerIntegrationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UE_LOG(LogWorldAndMultiplayer, Log, TEXT("ServerIntegrationSubsystem initialized."));
}

void UServerIntegrationSubsystem::Deinitialize()
{
    CachedRemoteStates.Empty();
    Super::Deinitialize();
}

void UServerIntegrationSubsystem::SubmitLocalVehicleState(const FVehicleNetworkState& State)
{
    LatestLocalState = State;
}

bool UServerIntegrationSubsystem::GetRemoteVehicleState(const FString& PlayerId, FVehicleNetworkState& OutState) const
{
    if (const FVehicleNetworkState* Found = CachedRemoteStates.Find(PlayerId))
    {
        OutState = *Found;
        return true;
    }
    return false;
}

void UServerIntegrationSubsystem::NotifyPlayerJoinedRace(const FString& PlayerId, int32 GridSlotIndex)
{
    OnPlayerJoinedRace.Broadcast(PlayerId, GridSlotIndex);
}

void UServerIntegrationSubsystem::NotifyPlayerLeftRace(const FString& PlayerId, ELeaveReason Reason)
{
    CachedRemoteStates.Remove(PlayerId);
    OnPlayerLeftRace.Broadcast(PlayerId, Reason);
}

void UServerIntegrationSubsystem::NotifyRaceStarted(const FRaceStartInfo& RaceInfo)
{
    OnRaceStarted.Broadcast(RaceInfo);
}

void UServerIntegrationSubsystem::NotifyCheckpointReached(const FString& PlayerId, int32 CheckpointIndex, int32 LapIndex, float SplitTimeSeconds)
{
    OnCheckpointReached.Broadcast(PlayerId, CheckpointIndex, LapIndex, SplitTimeSeconds);
}

void UServerIntegrationSubsystem::NotifyRaceFinished(const FRaceResultSummary& Results)
{
    OnRaceFinished.Broadcast(Results);
}

void UServerIntegrationSubsystem::NotifyPlayerPositionUpdated(const FString& PlayerId, int32 Rank, int32 Lap, float ProgressNormalized)
{
    OnPlayerPositionUpdated.Broadcast(PlayerId, Rank, Lap, ProgressNormalized);
}

void UServerIntegrationSubsystem::UpdateRemoteVehicleState(const FVehicleNetworkState& State)
{
    CachedRemoteStates.Add(State.PlayerId, State);
}
