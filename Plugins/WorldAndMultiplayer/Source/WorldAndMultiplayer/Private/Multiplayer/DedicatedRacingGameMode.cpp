#include "Multiplayer/DedicatedRacingGameMode.h"
#include "ServerIntegration/ServerIntegrationSubsystem.h"
#include "Engine/GameInstance.h"
#include "Misc/Guid.h"

ADedicatedRacingGameMode::ADedicatedRacingGameMode()
{
    bUseSeamlessTravel = true;
}

bool ADedicatedRacingGameMode::AuthenticateAndRegisterPlayer(const FString& PlayerId, const FString& AuthToken, FString& OutError)
{
    if (PlayerId.IsEmpty() || AuthToken.Len() < 16)
    {
        OutError = TEXT("Invalid authentication credentials.");
        return false;
    }

    if (Sessions.Contains(PlayerId))
    {
        OutError = TEXT("Player already registered; use reconnect flow.");
        return false;
    }

    if (GetActivePlayerCount() >= MaxPlayersPerRace)
    {
        OutError = TEXT("Race server is at maximum capacity (16 players).");
        return false;
    }

    FConnectedPlayerSession Session;
    Session.PlayerId = PlayerId;
    Session.SessionToken = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Session.GridSlotIndex = NextGridSlot++;
    Session.bIsConnected = true;
    Session.LastHeartbeatMs = FPlatformTime::Seconds() * 1000.0;
    Sessions.Add(PlayerId, Session);

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UServerIntegrationSubsystem* Integration = GI->GetSubsystem<UServerIntegrationSubsystem>())
        {
            Integration->NotifyPlayerJoinedRace(PlayerId, Session.GridSlotIndex);
        }
    }
    return true;
}

bool ADedicatedRacingGameMode::HandlePlayerDisconnect(const FString& PlayerId, bool bIntentionalLeave)
{
    FConnectedPlayerSession* Session = Sessions.Find(PlayerId);
    if (!Session) return false;

    Session->bIsConnected = false;
    Session->DisconnectTimestampMs = FPlatformTime::Seconds() * 1000.0;

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UServerIntegrationSubsystem* Integration = GI->GetSubsystem<UServerIntegrationSubsystem>())
        {
            Integration->NotifyPlayerLeftRace(PlayerId, bIntentionalLeave ? ELeaveReason::Voluntary : ELeaveReason::Disconnected);
        }
    }

    if (bIntentionalLeave)
    {
        Sessions.Remove(PlayerId);
    }
    return true;
}

bool ADedicatedRacingGameMode::HandlePlayerReconnect(const FString& PlayerId, const FString& SessionToken, FString& OutError)
{
    FConnectedPlayerSession* Session = Sessions.Find(PlayerId);
    if (!Session)
    {
        OutError = TEXT("No active session found for player.");
        return false;
    }
    if (Session->SessionToken != SessionToken)
    {
        OutError = TEXT("Session token mismatch.");
        return false;
    }
    const double NowMs = FPlatformTime::Seconds() * 1000.0;
    if (!Session->bIsConnected && (NowMs - Session->DisconnectTimestampMs) > ReconnectGraceWindowMs)
    {
        Sessions.Remove(PlayerId);
        OutError = TEXT("Reconnection grace window expired.");
        return false;
    }

    Session->bIsConnected = true;
    Session->LastHeartbeatMs = NowMs;
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UServerIntegrationSubsystem* Integration = GI->GetSubsystem<UServerIntegrationSubsystem>())
        {
            Integration->NotifyPlayerJoinedRace(PlayerId, Session->GridSlotIndex);
        }
    }
    return true;
}

void ADedicatedRacingGameMode::ProcessIncomingVehicleState(const FVehicleNetworkState& ClientState)
{
    FConnectedPlayerSession* Session = Sessions.Find(ClientState.PlayerId);
    if (!Session || !Session->bIsConnected) return;

    Session->LastHeartbeatMs = FPlatformTime::Seconds() * 1000.0;

    FVehicleNetworkState AuthoritativeState = ClientState;
    AuthoritativeState.ServerTimestampMs = Session->LastHeartbeatMs;

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UServerIntegrationSubsystem* Integration = GI->GetSubsystem<UServerIntegrationSubsystem>())
        {
            Integration->UpdateRemoteVehicleState(AuthoritativeState);
        }
    }
}

int32 ADedicatedRacingGameMode::GetActivePlayerCount() const
{
    int32 Count = 0;
    for (const auto& Pair : Sessions)
    {
        if (Pair.Value.bIsConnected) ++Count;
    }
    return Count;
}
