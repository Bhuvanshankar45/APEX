#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ServerIntegration/WorldAndMultiplayerEvents.h"
#include "OnlineMatchmakingSubsystem.generated.h"

UENUM(BlueprintType)
enum class EMatchmakingStatus : uint8
{
    Idle,
    Searching,
    MatchFound,
    Connecting,
    Connected,
    Failed
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FMatchmakingRequest
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "Matchmaking")
    FString PlayerId;

    UPROPERTY(BlueprintReadWrite, Category = "Matchmaking")
    ERacingMode Mode = ERacingMode::CircuitRacing;

    UPROPERTY(BlueprintReadWrite, Category = "Matchmaking")
    FString Region = TEXT("na-east");

    UPROPERTY(BlueprintReadWrite, Category = "Matchmaking")
    int32 SkillRating = 1200;

    UPROPERTY(BlueprintReadWrite, Category = "Matchmaking")
    bool bRanked = false;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FPublicLobbyListing
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Matchmaking")
    FString RoomId;

    UPROPERTY(BlueprintReadOnly, Category = "Matchmaking")
    FString RoomName;

    UPROPERTY(BlueprintReadOnly, Category = "Matchmaking")
    FString HostPlayerName;

    UPROPERTY(BlueprintReadOnly, Category = "Matchmaking")
    ERacingMode Mode = ERacingMode::CircuitRacing;

    UPROPERTY(BlueprintReadOnly, Category = "Matchmaking")
    int32 CurrentPlayers = 1;

    UPROPERTY(BlueprintReadOnly, Category = "Matchmaking")
    int32 MaxPlayers = 16;

    UPROPERTY(BlueprintReadOnly, Category = "Matchmaking")
    int32 PingMs = 32;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMatchmakingStatusChangedSignature, EMatchmakingStatus, NewStatus, const FString&, ServerAddressOrError);

/**
 * Handles online matchmaking, public lobby discovery, private room codes,
 * and friend invitations / join-friend flows.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UOnlineMatchmakingSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Matchmaking")
    void StartMatchmaking(const FMatchmakingRequest& Request);

    UFUNCTION(BlueprintCallable, Category = "Matchmaking")
    void CancelMatchmaking();

    UFUNCTION(BlueprintCallable, Category = "Matchmaking")
    FString CreatePrivateRoom(const FString& HostPlayerId, ERacingMode Mode, int32 MaxPlayers = 16);

    UFUNCTION(BlueprintCallable, Category = "Matchmaking")
    bool JoinRoomByCode(const FString& PlayerId, const FString& RoomCode, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "Matchmaking")
    bool SendFriendInvite(const FString& FromPlayerId, const FString& ToFriendId, const FString& RoomCode);

    UFUNCTION(BlueprintCallable, Category = "Matchmaking")
    TArray<FPublicLobbyListing> QueryPublicLobbies(ERacingMode FilterMode) const;

    UPROPERTY(BlueprintAssignable, Category = "Matchmaking")
    FOnMatchmakingStatusChangedSignature OnMatchmakingStatusChanged;

private:
    EMatchmakingStatus Status = EMatchmakingStatus::Idle;
    TMap<FString, FPublicLobbyListing> ActiveRooms; // RoomCode -> Listing
};
