#include "Leaderboard/LeaderboardAndTournamentSubsystem.h"

void ULeaderboardAndTournamentSubsystem::SubmitServerValidatedResult(const FString& EventId, const FRacePlayerResult& Result, const FString& Region)
{
    if (Result.bDisqualified) return;

    TArray<FLeaderboardEntry>& Board = EventBoards.FindOrAdd(EventId);
    FLeaderboardEntry* Existing = Board.FindByPredicate([&Result](const FLeaderboardEntry& E) { return E.PlayerId == Result.PlayerId; });
    if (Existing)
    {
        if (Result.TotalTimeSeconds > 0.0f && (Existing->BestTimeSeconds <= 0.0f || Result.TotalTimeSeconds < Existing->BestTimeSeconds))
        {
            Existing->BestTimeSeconds = Result.TotalTimeSeconds;
        }
        Existing->RankedScore += (Result.FinalRank == 1 ? 35 : FMath::Max(5, 25 - Result.FinalRank * 3));
    }
    else
    {
        FLeaderboardEntry Entry;
        Entry.PlayerId = Result.PlayerId;
        Entry.DisplayName = Result.DisplayName;
        Entry.Region = Region;
        Entry.BestTimeSeconds = Result.TotalTimeSeconds;
        Entry.RankedScore = 1200 + (Result.FinalRank == 1 ? 35 : 10);
        Board.Add(Entry);
    }

    Board.Sort([](const FLeaderboardEntry& A, const FLeaderboardEntry& B)
    {
        if (A.BestTimeSeconds > 0.0f && B.BestTimeSeconds > 0.0f) return A.BestTimeSeconds < B.BestTimeSeconds;
        return A.RankedScore > B.RankedScore;
    });

    for (int32 i = 0; i < Board.Num(); ++i)
    {
        Board[i].Rank = i + 1;
    }
}

TArray<FLeaderboardEntry> ULeaderboardAndTournamentSubsystem::QueryLeaderboard(const FString& EventId, ELeaderboardScope Scope, const FString& RegionFilter, const TArray<FString>& FriendIds) const
{
    TArray<FLeaderboardEntry> Out;
    const TArray<FLeaderboardEntry>* Board = EventBoards.Find(EventId);
    if (!Board) return Out;

    for (const FLeaderboardEntry& Entry : *Board)
    {
        if (Scope == ELeaderboardScope::Regional && Entry.Region != RegionFilter) continue;
        if (Scope == ELeaderboardScope::Friends && !FriendIds.Contains(Entry.PlayerId)) continue;
        Out.Add(Entry);
    }
    return Out;
}
