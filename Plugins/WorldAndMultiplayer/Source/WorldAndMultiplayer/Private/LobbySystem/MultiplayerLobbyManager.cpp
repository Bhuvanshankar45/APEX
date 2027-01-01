#include "LobbySystem/MultiplayerLobbyManager.h"

bool UMultiplayerLobbyManager::JoinLobby(const FLobbyPlayerSlot& PlayerInfo, FString& OutError)
{
    if (Players.Num() >= RaceSettings.MaxPlayers)
    {
        OutError = TEXT("Lobby is full.");
        return false;
    }
    for (const FLobbyPlayerSlot& Existing : Players)
    {
        if (Existing.PlayerId == PlayerInfo.PlayerId)
        {
            OutError = TEXT("Player already in lobby.");
            return false;
        }
    }
    FLobbyPlayerSlot NewSlot = PlayerInfo;
    NewSlot.bIsHost = (Players.Num() == 0);
    Players.Add(NewSlot);
    return true;
}

void UMultiplayerLobbyManager::LeaveLobby(const FString& PlayerId)
{
    Players.RemoveAll([&PlayerId](const FLobbyPlayerSlot& S) { return S.PlayerId == PlayerId; });
    if (Players.Num() > 0 && !Players.ContainsByPredicate([](const FLobbyPlayerSlot& S) { return S.bIsHost; }))
    {
        Players[0].bIsHost = true; // Host migration
    }
}

bool UMultiplayerLobbyManager::SetPlayerReady(const FString& PlayerId, bool bReady)
{
    for (FLobbyPlayerSlot& S : Players)
    {
        if (S.PlayerId == PlayerId)
        {
            S.bIsReady = bReady;
            return true;
        }
    }
    return false;
}

bool UMultiplayerLobbyManager::UpdateSelectedVehicle(const FString& PlayerId, const FString& VehicleId)
{
    for (FLobbyPlayerSlot& S : Players)
    {
        if (S.PlayerId == PlayerId)
        {
            S.SelectedVehicleId = VehicleId;
            return true;
        }
    }
    return false;
}

bool UMultiplayerLobbyManager::UpdateRaceSettings(const FString& RequestingPlayerId, const FLobbyRaceSettings& NewSettings)
{
    for (const FLobbyPlayerSlot& S : Players)
    {
        if (S.PlayerId == RequestingPlayerId && S.bIsHost)
        {
            RaceSettings = NewSettings;
            RaceSettings.MaxPlayers = FMath::Clamp(RaceSettings.MaxPlayers, 2, 16);
            return true;
        }
    }
    return false;
}

bool UMultiplayerLobbyManager::PostChatMessage(const FString& PlayerId, const FString& RawMessage, FString& OutError)
{
    const FString Trimmed = RawMessage.TrimStartAndEnd();
    if (Trimmed.IsEmpty() || Trimmed.Len() > 240)
    {
        OutError = TEXT("Message must be between 1 and 240 characters.");
        return false;
    }

    const double NowMs = FPlatformTime::Seconds() * 1000.0;
    if (const double* LastMs = LastChatTimestampByPlayer.Find(PlayerId))
    {
        if ((NowMs - *LastMs) < 750.0)
        {
            OutError = TEXT("Chat rate limit exceeded.");
            return false;
        }
    }

    FString SenderName = PlayerId;
    for (const FLobbyPlayerSlot& S : Players)
    {
        if (S.PlayerId == PlayerId) { SenderName = S.PlayerName; break; }
    }

    FLobbyChatMessage Msg;
    Msg.SenderPlayerId = PlayerId;
    Msg.SenderName = SenderName;
    Msg.MessageText = Trimmed;
    Msg.TimestampMs = NowMs;
    ChatHistory.Add(Msg);
    LastChatTimestampByPlayer.Add(PlayerId, NowMs);
    return true;
}

bool UMultiplayerLobbyManager::CanStartCountdown() const
{
    if (Players.Num() == 0) return false;
    for (const FLobbyPlayerSlot& S : Players)
    {
        if (!S.bIsReady) return false;
    }
    return true;
}
