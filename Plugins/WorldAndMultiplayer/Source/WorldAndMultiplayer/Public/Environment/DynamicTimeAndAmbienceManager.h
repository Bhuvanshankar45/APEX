#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DynamicTimeAndAmbienceManager.generated.h"

UENUM(BlueprintType)
enum class ETimeOfDayPhase : uint8
{
    Night,
    Sunrise,
    Morning,
    Afternoon,
    Sunset,
    Dusk
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FDynamicLightingState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Environment")
    float TimeOfDayHours = 12.0f; // 0.0 - 24.0

    UPROPERTY(BlueprintReadOnly, Category = "Environment")
    ETimeOfDayPhase Phase = ETimeOfDayPhase::Afternoon;

    UPROPERTY(BlueprintReadOnly, Category = "Environment")
    FRotator SunRotation = FRotator(-45.0f, 0.0f, 0.0f);

    UPROPERTY(BlueprintReadOnly, Category = "Environment")
    FLinearColor SunColor = FLinearColor::White;

    UPROPERTY(BlueprintReadOnly, Category = "Environment")
    float SunIntensity = 10.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Environment")
    float StreetLightIntensity = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Environment")
    float AmbienceVolume = 1.0f;
};

/**
 * Controls the server-synchronized 24-hour day/night cycle, sunrise/sunset lighting,
 * streetlamp activation, and biome environmental ambience.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UDynamicTimeAndAmbienceManager : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFUNCTION(BlueprintCallable, Category = "Environment")
    void AdvanceTime(float DeltaSeconds);

    UFUNCTION(BlueprintCallable, Category = "Environment")
    void SetTimeOfDay(float Hours24, float TimeScale = 60.0f);

    UFUNCTION(BlueprintPure, Category = "Environment")
    FDynamicLightingState GetCurrentLightingState() const { return CurrentState; }

private:
    void RecomputeLighting();
    FDynamicLightingState CurrentState;
    float TimeScaleMultiplier = 60.0f; // 1 real second = 1 in-game minute
};
