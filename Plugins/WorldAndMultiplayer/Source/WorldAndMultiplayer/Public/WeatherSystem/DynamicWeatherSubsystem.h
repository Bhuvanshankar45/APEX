#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DynamicWeatherSubsystem.generated.h"

UENUM(BlueprintType)
enum class EWeatherCondition : uint8
{
    Clear,
    Overcast,
    Fog,
    LightRain,
    Thunderstorm,
    Snow
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FWeatherStateSnapshot
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Weather")
    EWeatherCondition Condition = EWeatherCondition::Clear;

    UPROPERTY(BlueprintReadOnly, Category = "Weather")
    float RainIntensity = 0.0f; // 0..1

    UPROPERTY(BlueprintReadOnly, Category = "Weather")
    float SnowIntensity = 0.0f; // 0..1

    UPROPERTY(BlueprintReadOnly, Category = "Weather")
    float FogDensity = 0.01f;

    UPROPERTY(BlueprintReadOnly, Category = "Weather")
    float RoadWetness = 0.0f; // 0..1 (controls reflections & puddles)

    UPROPERTY(BlueprintReadOnly, Category = "Weather")
    float PuddleCoverage = 0.0f; // 0..1

    UPROPERTY(BlueprintReadOnly, Category = "Weather")
    float SurfaceGripMultiplier = 1.0f; // pushed to IVehicleIntegrationContract

    UPROPERTY(BlueprintReadOnly, Category = "Weather")
    float ReflectionIntensity = 0.35f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeatherChangedSignature, const FWeatherStateSnapshot&, NewWeather);

/**
 * Authoritative dynamic weather system supporting rain, thunderstorms, fog, snow,
 * wet roads, water puddles, reflections, and vehicle grip modulation.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UDynamicWeatherSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFUNCTION(BlueprintCallable, Category = "Weather")
    void SetTargetWeather(EWeatherCondition NewCondition, float TransitionSeconds = 10.0f);

    UFUNCTION(BlueprintCallable, Category = "Weather")
    void TickWeather(float DeltaSeconds);

    UFUNCTION(BlueprintPure, Category = "Weather")
    FWeatherStateSnapshot GetCurrentWeather() const { return CurrentWeather; }

    UPROPERTY(BlueprintAssignable, Category = "Weather")
    FOnWeatherChangedSignature OnWeatherChanged;

private:
    FWeatherStateSnapshot BuildPreset(EWeatherCondition Condition) const;
    FWeatherStateSnapshot CurrentWeather;
    FWeatherStateSnapshot TargetWeather;
    float TransitionRemaining = 0.0f;
    float TransitionTotal = 1.0f;
};
