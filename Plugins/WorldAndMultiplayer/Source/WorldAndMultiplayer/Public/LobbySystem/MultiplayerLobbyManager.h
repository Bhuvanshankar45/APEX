#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ServerIntegration/WorldAndMultiplayerEvents.h"
#include "WeatherSystem/DynamicWeatherSubsystem.h"
#include "MultiplayerLobbyManager.generated.h"

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FLobbyPlayerSlot
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    FString PlayerId;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    FString PlayerName;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    FString AvatarId;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    FString SelectedVehicleId;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    bool bIsHost = false;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    bool bIsReady = false;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    int32 PingMs = 0;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FLobbyRaceSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lobby")
    ERacingMode Mode = ERacingMode::CircuitRacing;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lobby")
    int32 MaxPlayers = 16;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lobby")
    int32 Laps = 3;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lobby")
    EWeatherCondition Weather = EWeatherCondition::Clear;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lobby")
    float TimeOfDayHours = 15.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lobby")
    bool bFillWithAI = true;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FLobbyChatMessage
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    FString SenderPlayerId;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    FString SenderName;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    FString MessageText;

    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    double TimestampMs = 0.0;
};

/**
 * Full multiplayer lobby manager: player slots (up to 16), car preview IDs,
 * ready/unready, race settings, countdown, and rate-limited lobby chat.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UMultiplayerLobbyManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Lobby")
    bool JoinLobby(const FLobbyPlayerSlot& PlayerInfo, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "Lobby")
    void LeaveLobby(const FString& PlayerId);

    UFUNCTION(BlueprintCallable, Category = "Lobby")
    bool SetPlayerReady(const FString& PlayerId, bool bReady);

    UFUNCTION(BlueprintCallable, Category = "Lobby")
    bool UpdateSelectedVehicle(const FString& PlayerId, const FString& VehicleId);

    UFUNCTION(BlueprintCallable, Category = "Lobby")
    bool UpdateRaceSettings(const FString& RequestingPlayerId, const FLobbyRaceSettings& NewSettings);

    UFUNCTION(BlueprintCallable, Category = "Lobby")
    bool PostChatMessage(const FString& PlayerId, const FString& RawMessage, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "Lobby")
    bool CanStartCountdown() const;

    UFUNCTION(BlueprintPure, Category = "Lobby")
    const TArray<FLobbyPlayerSlot>& GetPlayers() const { return Players; }

    UFUNCTION(BlueprintPure, Category = "Lobby")
    const TArray<FLobbyChatMessage>& GetChatHistory() const { return ChatHistory; }

private:
    TArray<FLobbyPlayerSlot> Players;
    FLobbyRaceSettings RaceSettings;
    TArray<FLobbyChatMessage> ChatHistory;
    TMap<FString, double> LastChatTimestampByPlayer;
};
