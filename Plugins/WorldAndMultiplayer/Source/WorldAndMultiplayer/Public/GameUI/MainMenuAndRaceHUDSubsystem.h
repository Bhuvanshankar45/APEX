#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MainMenuAndRaceHUDSubsystem.generated.h"

UENUM(BlueprintType)
enum class EMainMenuScreen : uint8
{
    Play,
    Multiplayer,
    OpenWorld,
    Career,
    Events,
    Leaderboards,
    Friends,
    PlayerProfile,
    Settings
};

/**
 * Drives the AAA Racing Main Menu navigation, lobby UI state, and podium/results presentation.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UMainMenuAndRaceHUDSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "GameUI")
    void NavigateToScreen(EMainMenuScreen TargetScreen);

    UFUNCTION(BlueprintPure, Category = "GameUI")
    EMainMenuScreen GetActiveScreen() const { return ActiveScreen; }

private:
    EMainMenuScreen ActiveScreen = EMainMenuScreen::Play;
};
