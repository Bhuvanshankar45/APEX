#include "Environment/DynamicTimeAndAmbienceManager.h"

void UDynamicTimeAndAmbienceManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    SetTimeOfDay(14.5f, 60.0f);
}

void UDynamicTimeAndAmbienceManager::AdvanceTime(float DeltaSeconds)
{
    const float HoursDelta = (DeltaSeconds * TimeScaleMultiplier) / 3600.0f;
    CurrentState.TimeOfDayHours = FMath::Fmod(CurrentState.TimeOfDayHours + HoursDelta, 24.0f);
    if (CurrentState.TimeOfDayHours < 0.0f) CurrentState.TimeOfDayHours += 24.0f;
    RecomputeLighting();
}

void UDynamicTimeAndAmbienceManager::SetTimeOfDay(float Hours24, float TimeScale)
{
    CurrentState.TimeOfDayHours = FMath::Clamp(Hours24, 0.0f, 23.999f);
    TimeScaleMultiplier = FMath::Max(0.0f, TimeScale);
    RecomputeLighting();
}

void UDynamicTimeAndAmbienceManager::RecomputeLighting()
{
    const float H = CurrentState.TimeOfDayHours;
    if (H >= 5.5f && H < 7.5f) CurrentState.Phase = ETimeOfDayPhase::Sunrise;
    else if (H >= 7.5f && H < 12.0f) CurrentState.Phase = ETimeOfDayPhase::Morning;
    else if (H >= 12.0f && H < 17.5f) CurrentState.Phase = ETimeOfDayPhase::Afternoon;
    else if (H >= 17.5f && H < 19.5f) CurrentState.Phase = ETimeOfDayPhase::Sunset;
    else if (H >= 19.5f && H < 21.0f) CurrentState.Phase = ETimeOfDayPhase::Dusk;
    else CurrentState.Phase = ETimeOfDayPhase::Night;

    // Sun pitch: -90 at midnight, 0 at 6am, -90 overhead at noon
    const float SunPitch = -FMath::Sin(((H - 6.0f) / 24.0f) * 2.0f * PI) * 80.0f;
    CurrentState.SunRotation = FRotator(SunPitch, -110.0f, 0.0f);

    const bool bIsDay = (H >= 6.0f && H <= 19.0f);
    CurrentState.SunIntensity = bIsDay ? FMath::Lerp(2.0f, 12.0f, FMath::Sin(((H - 6.0f) / 13.0f) * PI)) : 0.35f;
    CurrentState.StreetLightIntensity = bIsDay ? 0.0f : 1.0f;

    if (CurrentState.Phase == ETimeOfDayPhase::Sunrise || CurrentState.Phase == ETimeOfDayPhase::Sunset)
    {
        CurrentState.SunColor = FLinearColor(1.0f, 0.55f, 0.25f);
    }
    else if (bIsDay)
    {
        CurrentState.SunColor = FLinearColor(1.0f, 0.96f, 0.90f);
    }
    else
    {
        CurrentState.SunColor = FLinearColor(0.22f, 0.32f, 0.55f);
    }
}
