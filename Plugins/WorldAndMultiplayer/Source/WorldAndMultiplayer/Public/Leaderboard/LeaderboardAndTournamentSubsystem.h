#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ServerIntegration/WorldAndMultiplayerEvents.h"
#include "LeaderboardAndTournamentSubsystem.generated.h"

UENUM(BlueprintType)
enum class ELeaderboardScope : uint8
{
    Global,
    Regional,
    Friends
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FLeaderboardEntry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Leaderboard")
    int32 Rank = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Leaderboard")
    FString PlayerId;

    UPROPERTY(BlueprintReadOnly, Category = "Leaderboard")
    FString DisplayName;

    UPROPERTY(BlueprintReadOnly, Category = "Leaderboard")
    FString Region;

    UPROPERTY(BlueprintReadOnly, Category = "Leaderboard")
    float BestTimeSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Leaderboard")
    int32 RankedScore = 0;
};

/**
 * Authoritative Global, Regional, and Friends leaderboards + Seasonal Tournament brackets.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API ULeaderboardAndTournamentSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Leaderboard")
    void SubmitServerValidatedResult(const FString& EventId, const FRacePlayerResult& Result, const FString& Region);

    UFUNCTION(BlueprintCallable, Category = "Leaderboard")
    TArray<FLeaderboardEntry> QueryLeaderboard(const FString& EventId, ELeaderboardScope Scope, const FString& RegionFilter, const TArray<FString>& FriendIds) const;

private:
    TMap<FString, TArray<FLeaderboardEntry>> EventBoards;
};
