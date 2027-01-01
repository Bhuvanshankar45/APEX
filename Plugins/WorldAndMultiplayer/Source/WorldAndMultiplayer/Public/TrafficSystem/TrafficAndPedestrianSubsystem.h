#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TrafficAndPedestrianSubsystem.generated.h"

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FTrafficAgentState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Traffic")
    int32 AgentId = -1;

    UPROPERTY(BlueprintReadOnly, Category = "Traffic")
    FVector Location = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Traffic")
    FRotator Rotation = FRotator::ZeroRotator;

    UPROPERTY(BlueprintReadOnly, Category = "Traffic")
    float SpeedKmh = 60.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Traffic")
    bool bIsPedestrian = false;
};

/**
 * Manages ambient dynamic traffic vehicles and sidewalk pedestrians.
 * Automatically suppresses traffic inside active competitive race corridors.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UTrafficAndPedestrianSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Traffic")
    void SetTrafficDensity(float Density01);

    UFUNCTION(BlueprintCallable, Category = "Traffic")
    void SetRaceCorridorSuppression(bool bSuppressInRaceCorridor, const FBox& CorridorBounds);

    UFUNCTION(BlueprintCallable, Category = "Traffic")
    void StepSimulation(float DeltaSeconds, const FVector& FocusPlayerLocation);

    UFUNCTION(BlueprintPure, Category = "Traffic")
    int32 GetActiveAgentCount() const { return Agents.Num(); }

private:
    TArray<FTrafficAgentState> Agents;
    float TrafficDensity = 0.65f;
    bool bSuppressCorridor = false;
    FBox ActiveCorridorBounds = FBox(ForceInit);
};
