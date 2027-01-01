#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PlayerProgressionSubsystem.generated.h"

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FPlayerProgressionState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    int32 Level = 1;

    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    int32 CurrentXP = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    int32 Currency = 15000;

    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    int32 DailyLoginStreak = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    TArray<FString> UnlockedAchievements;

    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    TArray<FString> UnlockedEvents;
};

/**
 * Server-authoritative progression: XP, levels, currency, daily/weekly missions,
 * achievements, seasonal rewards, and cloud save JSON serialization.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UPlayerProgressionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Progression")
    void AwardServerValidatedRewards(const FString& PlayerId, int32 XP, int32 Currency);

    UFUNCTION(BlueprintCallable, Category = "Progression")
    bool ClaimDailyReward(const FString& PlayerId);

    UFUNCTION(BlueprintCallable, Category = "Progression")
    bool UnlockAchievement(const FString& PlayerId, const FString& AchievementId);

    UFUNCTION(BlueprintCallable, Category = "Progression")
    FString SerializeCloudSaveJson(const FString& PlayerId) const;

    UFUNCTION(BlueprintPure, Category = "Progression")
    FPlayerProgressionState GetProgression(const FString& PlayerId) const;

private:
    TMap<FString, FPlayerProgressionState> ProgressionByPlayer;
};
