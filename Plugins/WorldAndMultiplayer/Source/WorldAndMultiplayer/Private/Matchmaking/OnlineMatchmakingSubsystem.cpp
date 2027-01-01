#include "Matchmaking/OnlineMatchmakingSubsystem.h"

void UOnlineMatchmakingSubsystem::StartMatchmaking(const FMatchmakingRequest& Request)
{
    Status = EMatchmakingStatus::Searching;
    OnMatchmakingStatusChanged.Broadcast(Status, TEXT("Searching for dedicated server..."));
}

void UOnlineMatchmakingSubsystem::CancelMatchmaking()
{
    Status = EMatchmakingStatus::Idle;
    OnMatchmakingStatusChanged.Broadcast(Status, TEXT("Matchmaking cancelled."));
}

FString UOnlineMatchmakingSubsystem::CreatePrivateRoom(const FString& HostPlayerId, ERacingMode Mode, int32 MaxPlayers)
{
    const FString Alphabet = TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
    FString Code;
    for (int32 i = 0; i < 6; ++i)
    {
        Code.AppendChar(Alphabet[FMath::RandRange(0, Alphabet.Len() - 1)]);
    }

    FPublicLobbyListing Room;
    Room.RoomId = Code;
    Room.RoomName = FString::Printf(TEXT("%s's Private Room"), *HostPlayerId);
    Room.HostPlayerName = HostPlayerId;
    Room.Mode = Mode;
    Room.CurrentPlayers = 1;
    Room.MaxPlayers = FMath::Clamp(MaxPlayers, 2, 16);
    ActiveRooms.Add(Code, Room);
    return Code;
}

bool UOnlineMatchmakingSubsystem::JoinRoomByCode(const FString& PlayerId, const FString& RoomCode, FString& OutError)
{
    FPublicLobbyListing* Room = ActiveRooms.Find(RoomCode.ToUpper());
    if (!Room)
    {
        OutError = TEXT("Room code not found.");
        return false;
    }
    if (Room->CurrentPlayers >= Room->MaxPlayers)
    {
        OutError = TEXT("Room is full.");
        return false;
    }
    ++Room->CurrentPlayers;
    Status = EMatchmakingStatus::Connected;
    OnMatchmakingStatusChanged.Broadcast(Status, Room->RoomId);
    return true;
}

bool UOnlineMatchmakingSubsystem::SendFriendInvite(const FString& FromPlayerId, const FString& ToFriendId, const FString& RoomCode)
{
    return !FromPlayerId.IsEmpty() && !ToFriendId.IsEmpty() && ActiveRooms.Contains(RoomCode);
}

TArray<FPublicLobbyListing> UOnlineMatchmakingSubsystem::QueryPublicLobbies(ERacingMode FilterMode) const
{
    TArray<FPublicLobbyListing> Out;
    for (const auto& Pair : ActiveRooms)
    {
        if (Pair.Value.Mode == FilterMode || FilterMode == ERacingMode::FreeRoam)
        {
            Out.Add(Pair.Value);
        }
    }
    return Out;
}
