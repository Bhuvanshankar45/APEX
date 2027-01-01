#pragma once

#include "CoreMinimal.h"
#include "WorldAndMultiplayerEvents.generated.h"

UENUM(BlueprintType)
enum class ERacingMode : uint8
{
    StreetRacing     UMETA(DisplayName = "Street Racing"),
    CircuitRacing    UMETA(DisplayName = "Circuit Racing"),
    DragRacing       UMETA(DisplayName = "Drag Racing"),
    DriftBattle      UMETA(DisplayName = "Drift Battle"),
    SprintRacing     UMETA(DisplayName = "Sprint Racing"),
    TimeTrial        UMETA(DisplayName = "Time Trial"),
    Elimination      UMETA(DisplayName = "Elimination"),
    TeamRacing       UMETA(DisplayName = "Team Racing"),
    FreeRoam         UMETA(DisplayName = "Free Roam"),
    Tournament       UMETA(DisplayName = "Tournament"),
    Ranked           UMETA(DisplayName = "Ranked"),
    Custom           UMETA(DisplayName = "Custom")
};

UENUM(BlueprintType)
enum class ELeaveReason : uint8
{
    Voluntary        UMETA(DisplayName = "Voluntary"),
    Disconnected     UMETA(DisplayName = "Disconnected"),
    TimedOut         UMETA(DisplayName = "Timed Out"),
    KickedAntiCheat  UMETA(DisplayName = "Kicked (Anti-Cheat)"),
    Eliminated       UMETA(DisplayName = "Eliminated")
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FRaceStartInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    FString RaceId;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    ERacingMode Mode = ERacingMode::CircuitRacing;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    int32 TotalLaps = 3;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    int32 TotalCheckpoints = 10;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    int32 PlayerCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    double ServerStartTimestampMs = 0.0;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FRacePlayerResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    FString PlayerId;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    FString DisplayName;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    int32 FinalRank = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    float TotalTimeSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    float BestLapSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    int32 DriftScore = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    int32 XPAwarded = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    int32 CurrencyAwarded = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    bool bDisqualified = false;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FRaceResultSummary
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    FString RaceId;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    ERacingMode Mode = ERacingMode::CircuitRacing;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    FString WinnerPlayerId;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    TArray<FRacePlayerResult> Standings;

    UPROPERTY(BlueprintReadOnly, Category = "Race")
    bool bServerValidated = true;
};

// Required Integration Delegates (Vehicle Developer binds to these)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerJoinedRaceSignature, const FString&, PlayerId, int32, GridSlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerLeftRaceSignature, const FString&, PlayerId, ELeaveReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRaceStartedSignature, const FRaceStartInfo&, RaceInfo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnCheckpointReachedSignature, const FString&, PlayerId, int32, CheckpointIndex, int32, LapIndex, float, SplitTimeSeconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRaceFinishedSignature, const FRaceResultSummary&, Results);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnPlayerPositionUpdatedSignature, const FString&, PlayerId, int32, Rank, int32, Lap, float, ProgressNormalized);
