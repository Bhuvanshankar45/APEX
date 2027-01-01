#include "Progression/PlayerProgressionSubsystem.h"

void UPlayerProgressionSubsystem::AwardServerValidatedRewards(const FString& PlayerId, int32 XP, int32 Currency)
{
    if (XP < 0 || Currency < 0) return;

    FPlayerProgressionState& State = ProgressionByPlayer.FindOrAdd(PlayerId);
    State.CurrentXP += XP;
    State.Currency += Currency;

    while (State.CurrentXP >= State.Level * 1000)
    {
        State.CurrentXP -= State.Level * 1000;
        ++State.Level;
        if (State.Level == 5) State.UnlockedEvents.AddUnique(TEXT("evt_underground_midnight"));
        if (State.Level == 10) State.UnlockedEvents.AddUnique(TEXT("evt_apex_gp_pro"));
    }
}

bool UPlayerProgressionSubsystem::ClaimDailyReward(const FString& PlayerId)
{
    FPlayerProgressionState& State = ProgressionByPlayer.FindOrAdd(PlayerId);
    ++State.DailyLoginStreak;
    const int32 Bonus = 2500 + FMath::Min(State.DailyLoginStreak, 7) * 500;
    State.Currency += Bonus;
    return true;
}

bool UPlayerProgressionSubsystem::UnlockAchievement(const FString& PlayerId, const FString& AchievementId)
{
    FPlayerProgressionState& State = ProgressionByPlayer.FindOrAdd(PlayerId);
    if (State.UnlockedAchievements.Contains(AchievementId)) return false;
    State.UnlockedAchievements.Add(AchievementId);
    AwardServerValidatedRewards(PlayerId, 500, 2000);
    return true;
}

FString UPlayerProgressionSubsystem::SerializeCloudSaveJson(const FString& PlayerId) const
{
    const FPlayerProgressionState State = GetProgression(PlayerId);
    return FString::Printf(
        TEXT("{\"playerId\":\"%s\",\"level\":%d,\"xp\":%d,\"currency\":%d,\"streak\":%d,\"achievements\":%d}"),
        *PlayerId, State.Level, State.CurrentXP, State.Currency, State.DailyLoginStreak, State.UnlockedAchievements.Num());
}

FPlayerProgressionState UPlayerProgressionSubsystem::GetProgression(const FString& PlayerId) const
{
    if (const FPlayerProgressionState* Found = ProgressionByPlayer.Find(PlayerId))
    {
        return *Found;
    }
    return FPlayerProgressionState();
}
