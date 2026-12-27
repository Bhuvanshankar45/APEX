#pragma once

/**
 * ApexVehicleHUDWidget.h
 * Programmatic UMG Racing HUD Widget displaying Speedometer, RPM bar + shift light,
 * Gear indicator, Nitro gauge, Position, Lap, Timers, Checkpoint indicator, Race progress,
 * and interactive Touch Driving buttons wired directly to AApexVehiclePawn.
 */

#ifdef WITH_UNREAL_ENGINE

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "ApexVehiclePawn.h"
#include "ApexVehicleHUDWidget.generated.h"

UCLASS(Blueprintable)
class VEHICLEGAMEPLAY_API UApexVehicleHUDWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "HUD")
    void BindVehiclePawn(AApexVehiclePawn* InPawn);

    UFUNCTION(BlueprintCallable, Category = "HUD")
    void RefreshHUD();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    UFUNCTION() void OnTouchThrottlePressed();
    UFUNCTION() void OnTouchThrottleReleased();
    UFUNCTION() void OnTouchBrakePressed();
    UFUNCTION() void OnTouchBrakeReleased();
    UFUNCTION() void OnTouchNitroPressed();
    UFUNCTION() void OnTouchNitroReleased();
    UPROPERTY()
    TObjectPtr<AApexVehiclePawn> BoundPawn;

    UPROPERTY()
    TObjectPtr<UTextBlock> SpeedText;

    UPROPERTY()
    TObjectPtr<UTextBlock> GearText;

    UPROPERTY()
    TObjectPtr<UProgressBar> RPMBar;

    UPROPERTY()
    TObjectPtr<UProgressBar> NitroBar;

    UPROPERTY()
    TObjectPtr<UTextBlock> PositionText;

    UPROPERTY()
    TObjectPtr<UTextBlock> LapText;

    UPROPERTY()
    TObjectPtr<UTextBlock> TimerText;

    UPROPERTY()
    TObjectPtr<UTextBlock> CheckpointText;

    UPROPERTY()
    TObjectPtr<UProgressBar> RaceProgressBar;

    UPROPERTY()
    TObjectPtr<UButton> TouchThrottleBtn;

    UPROPERTY()
    TObjectPtr<UButton> TouchBrakeBtn;

    UPROPERTY()
    TObjectPtr<UButton> TouchNitroBtn;

    bool bTouchThrottleHeld = false;
    bool bTouchBrakeHeld = false;
    bool bTouchNitroHeld = false;
};

#endif // WITH_UNREAL_ENGINE
