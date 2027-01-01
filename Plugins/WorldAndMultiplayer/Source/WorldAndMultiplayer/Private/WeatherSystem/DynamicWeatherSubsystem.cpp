#include "WeatherSystem/DynamicWeatherSubsystem.h"

void UDynamicWeatherSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    CurrentWeather = BuildPreset(EWeatherCondition::Clear);
    TargetWeather = CurrentWeather;
}

FWeatherStateSnapshot UDynamicWeatherSubsystem::BuildPreset(EWeatherCondition Condition) const
{
    FWeatherStateSnapshot S;
    S.Condition = Condition;
    switch (Condition)
    {
    case EWeatherCondition::Clear:
        S.FogDensity = 0.005f; S.SurfaceGripMultiplier = 1.0f; S.ReflectionIntensity = 0.35f; break;
    case EWeatherCondition::Overcast:
        S.FogDensity = 0.015f; S.SurfaceGripMultiplier = 0.98f; S.ReflectionIntensity = 0.45f; break;
    case EWeatherCondition::Fog:
        S.FogDensity = 0.085f; S.RoadWetness = 0.25f; S.SurfaceGripMultiplier = 0.90f; S.ReflectionIntensity = 0.50f; break;
    case EWeatherCondition::LightRain:
        S.RainIntensity = 0.45f; S.FogDensity = 0.03f; S.RoadWetness = 0.75f; S.PuddleCoverage = 0.35f; S.SurfaceGripMultiplier = 0.78f; S.ReflectionIntensity = 0.80f; break;
    case EWeatherCondition::Thunderstorm:
        S.RainIntensity = 1.0f; S.FogDensity = 0.055f; S.RoadWetness = 1.0f; S.PuddleCoverage = 0.85f; S.SurfaceGripMultiplier = 0.68f; S.ReflectionIntensity = 0.95f; break;
    case EWeatherCondition::Snow:
        S.SnowIntensity = 0.85f; S.FogDensity = 0.045f; S.RoadWetness = 0.40f; S.SurfaceGripMultiplier = 0.55f; S.ReflectionIntensity = 0.55f; break;
    }
    return S;
}

void UDynamicWeatherSubsystem::SetTargetWeather(EWeatherCondition NewCondition, float TransitionSeconds)
{
    TargetWeather = BuildPreset(NewCondition);
    TransitionTotal = FMath::Max(0.1f, TransitionSeconds);
    TransitionRemaining = TransitionTotal;
    if (TransitionSeconds <= 0.1f)
    {
        CurrentWeather = TargetWeather;
        TransitionRemaining = 0.0f;
        OnWeatherChanged.Broadcast(CurrentWeather);
    }
}

void UDynamicWeatherSubsystem::TickWeather(float DeltaSeconds)
{
    if (TransitionRemaining <= 0.0f) return;

    TransitionRemaining = FMath::Max(0.0f, TransitionRemaining - DeltaSeconds);
    const float Alpha = 1.0f - (TransitionRemaining / TransitionTotal);

    CurrentWeather.RainIntensity = FMath::Lerp(CurrentWeather.RainIntensity, TargetWeather.RainIntensity, Alpha);
    CurrentWeather.SnowIntensity = FMath::Lerp(CurrentWeather.SnowIntensity, TargetWeather.SnowIntensity, Alpha);
    CurrentWeather.FogDensity = FMath::Lerp(CurrentWeather.FogDensity, TargetWeather.FogDensity, Alpha);
    CurrentWeather.RoadWetness = FMath::Lerp(CurrentWeather.RoadWetness, TargetWeather.RoadWetness, Alpha);
    CurrentWeather.PuddleCoverage = FMath::Lerp(CurrentWeather.PuddleCoverage, TargetWeather.PuddleCoverage, Alpha);
    CurrentWeather.SurfaceGripMultiplier = FMath::Lerp(CurrentWeather.SurfaceGripMultiplier, TargetWeather.SurfaceGripMultiplier, Alpha);
    CurrentWeather.ReflectionIntensity = FMath::Lerp(CurrentWeather.ReflectionIntensity, TargetWeather.ReflectionIntensity, Alpha);

    if (TransitionRemaining <= 0.0f)
    {
        CurrentWeather = TargetWeather;
        OnWeatherChanged.Broadcast(CurrentWeather);
    }
}
