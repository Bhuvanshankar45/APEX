#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SocialAndProfileSubsystem.generated.h"

UENUM(BlueprintType)
enum class EPlayerOnlineStatus : uint8
{
    Offline,
    OnlineInMenu,
    InOpenWorld,
    InLobby,
    InRace
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FPlayerProfileData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "Profile")
    FString PlayerId;

    UPROPERTY(BlueprintReadWrite, Category = "Profile")
    FString DisplayName;

    UPROPERTY(BlueprintReadWrite, Category = "Profile")
    FString AvatarId;

    UPROPERTY(BlueprintReadWrite, Category = "Profile")
    FString Region = TEXT("na-east");

    UPROPERTY(BlueprintReadWrite, Category = "Profile")
    FString ClubId;

    UPROPERTY(BlueprintReadOnly, Category = "Profile")
    int32 TotalRaces = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Profile")
    int32 TotalWins = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Profile")
    int32 RankedMMR = 1200;

    UPROPERTY(BlueprintReadOnly, Category = "Profile")
    EPlayerOnlineStatus OnlineStatus = EPlayerOnlineStatus::OnlineInMenu;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FRacingClubInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Social")
    FString ClubId;

    UPROPERTY(BlueprintReadOnly, Category = "Social")
    FString ClubName;

    UPROPERTY(BlueprintReadOnly, Category = "Social")
    FString Tag;

    UPROPERTY(BlueprintReadOnly, Category = "Social")
    TArray<FString> MemberIds;
};

/**
 * Manages player profiles, friends list, online status, racing clubs/teams, and spectator mode.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API USocialAndProfileSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Social")
    void UpsertProfile(const FPlayerProfileData& Profile);

    UFUNCTION(BlueprintCallable, Category = "Social")
    bool AddFriend(const FString& PlayerId, const FString& FriendId);

    UFUNCTION(BlueprintCallable, Category = "Social")
    TArray<FPlayerProfileData> GetFriendsProfiles(const FString& PlayerId) const;

    UFUNCTION(BlueprintCallable, Category = "Social")
    FString CreateRacingClub(const FString& OwnerPlayerId, const FString& ClubName, const FString& Tag);

    UFUNCTION(BlueprintCallable, Category = "Social")
    bool SetSpectatorTarget(const FString& SpectatorPlayerId, const FString& TargetRacersPlayerId);

private:
    TMap<FString, FPlayerProfileData> Profiles;
    TMap<FString, TArray<FString>> FriendsMap;
    TMap<FString, FRacingClubInfo> Clubs;
    TMap<FString, FString> SpectatorTargets;
};
