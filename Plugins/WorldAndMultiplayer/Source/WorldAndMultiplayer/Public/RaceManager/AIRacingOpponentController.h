#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "ServerIntegration/VehicleNetworkState.h"
#include "AIRacingOpponentController.generated.h"

UENUM(BlueprintType)
enum class EAIDifficulty : uint8
{
    Rookie,
    Pro,
    Expert,
    Legend,
    Adaptive
};

/**
 * Intelligent AI racing opponent controller with racing line awareness,
 * cornering/braking speed modulation, overtaking, collision avoidance, and adaptive difficulty.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API AAIRacingOpponentController : public AAIController
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "AI")
    void SetDifficulty(EAIDifficulty InDifficulty);

    UFUNCTION(BlueprintCallable, Category = "AI")
    void SetRacingLineWaypoints(const TArray<FVector>& InWaypoints);

    UFUNCTION(BlueprintCallable, Category = "AI")
    FVehicleNetworkState ComputeAISteeringAndThrottle(
        const FVector& CurrentPos,
        const FRotator& CurrentRot,
        float CurrentSpeedKmh,
        const TArray<FVector>& NearbyOpponentPositions,
        float PlayerGapMeters);

private:
    EAIDifficulty Difficulty = EAIDifficulty::Pro;
    TArray<FVector> RacingLine;
    int32 CurrentWaypointIdx = 0;
    float BaseSkillMultiplier = 0.90f;
};
