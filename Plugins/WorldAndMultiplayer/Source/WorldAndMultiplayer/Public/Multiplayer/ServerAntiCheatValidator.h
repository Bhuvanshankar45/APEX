#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "ServerIntegration/VehicleNetworkState.h"
#include "ServerAntiCheatValidator.generated.h"

USTRUCT()
struct FPlayerValidationHistory
{
    GENERATED_BODY()

    FVector LastValidPosition = FVector::ZeroVector;
    double LastTimestampMs = 0.0;
    int64 LastSequenceNumber = -1;
    int32 ViolationCount = 0;
    int32 PacketsThisSecond = 0;
    double RateWindowStartMs = 0.0;
};

UENUM(BlueprintType)
enum class EAntiCheatVerdict : uint8
{
    Accepted,
    RejectedRateLimit,
    RejectedStaleSequence,
    CorrectedSpeedOrTeleport,
    KickThresholdExceeded
};

/**
 * Authoritative server-side anti-cheat validator:
 * enforces speed sanity, teleportation detection, sequence monotonicity, and packet rate limiting.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UServerAntiCheatValidator : public UObject
{
    GENERATED_BODY()

public:
    static constexpr float MaxPlausibleSpeedKmh = 460.0f;
    static constexpr int32 MaxPacketsPerSecond = 90;
    static constexpr int32 KickViolationThreshold = 8;

    UFUNCTION(BlueprintCallable, Category = "Security")
    EAntiCheatVerdict ValidateVehicleState(const FVehicleNetworkState& Incoming, FVehicleNetworkState& OutSanitized);

    UFUNCTION(BlueprintCallable, Category = "Security")
    void ResetPlayer(const FString& PlayerId);

private:
    TMap<FString, FPlayerValidationHistory> HistoryByPlayer;
};
