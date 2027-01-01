#include "PlayerProfiles/SocialAndProfileSubsystem.h"

void USocialAndProfileSubsystem::UpsertProfile(const FPlayerProfileData& Profile)
{
    Profiles.Add(Profile.PlayerId, Profile);
}

bool USocialAndProfileSubsystem::AddFriend(const FString& PlayerId, const FString& FriendId)
{
    if (PlayerId.IsEmpty() || FriendId.IsEmpty() || PlayerId == FriendId) return false;
    FriendsMap.FindOrAdd(PlayerId).AddUnique(FriendId);
    FriendsMap.FindOrAdd(FriendId).AddUnique(PlayerId);
    return true;
}

TArray<FPlayerProfileData> USocialAndProfileSubsystem::GetFriendsProfiles(const FString& PlayerId) const
{
    TArray<FPlayerProfileData> Out;
    if (const TArray<FString>* Friends = FriendsMap.Find(PlayerId))
    {
        for (const FString& Fid : *Friends)
        {
            if (const FPlayerProfileData* Prof = Profiles.Find(Fid))
            {
                Out.Add(*Prof);
            }
        }
    }
    return Out;
}

FString USocialAndProfileSubsystem::CreateRacingClub(const FString& OwnerPlayerId, const FString& ClubName, const FString& Tag)
{
    const FString ClubId = FString::Printf(TEXT("club_%d"), Clubs.Num() + 1);
    FRacingClubInfo Club;
    Club.ClubId = ClubId;
    Club.ClubName = ClubName;
    Club.Tag = Tag;
    Club.MemberIds.Add(OwnerPlayerId);
    Clubs.Add(ClubId, Club);

    if (FPlayerProfileData* Owner = Profiles.Find(OwnerPlayerId))
    {
        Owner->ClubId = ClubId;
    }
    return ClubId;
}

bool USocialAndProfileSubsystem::SetSpectatorTarget(const FString& SpectatorPlayerId, const FString& TargetRacersPlayerId)
{
    if (SpectatorPlayerId.IsEmpty() || TargetRacersPlayerId.IsEmpty()) return false;
    SpectatorTargets.Add(SpectatorPlayerId, TargetRacersPlayerId);
    return true;
}
