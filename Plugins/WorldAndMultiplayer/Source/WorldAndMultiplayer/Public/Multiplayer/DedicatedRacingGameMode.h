#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ServerIntegration/VehicleNetworkState.h"
#include "ServerIntegration/WorldAndMultiplayerEvents.h"
#include "DedicatedRacingGameMode.generated.h"

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FConnectedPlayerSession
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Multiplayer")
    FString PlayerId;

    UPROPERTY(BlueprintReadOnly, Category = "Multiplayer")
    FString SessionToken;

    UPROPERTY(BlueprintReadOnly, Category = "Multiplayer")
    int32 GridSlotIndex = -1;

    UPROPERTY(BlueprintReadOnly, Category = "Multiplayer")
    bool bIsConnected = true;

    UPROPERTY(BlueprintReadOnly, Category = "Multiplayer")
    double LastHeartbeatMs = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Multiplayer")
    double DisconnectTimestampMs = 0.0;
};

/**
 * Authoritative Dedicated Server GameMode for up to 16-player competitive races.
 * Enforces token authentication, reconnection grace windows, and server-side validation.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API ADedicatedRacingGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ADedicatedRacingGameMode();

    static constexpr int32 MaxPlayersPerRace = 16;
    static constexpr double ReconnectGraceWindowMs = 45000.0;

    UFUNCTION(BlueprintCallable, Category = "Multiplayer")
    bool AuthenticateAndRegisterPlayer(const FString& PlayerId, const FString& AuthToken, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "Multiplayer")
    bool HandlePlayerDisconnect(const FString& PlayerId, bool bIntentionalLeave);

    UFUNCTION(BlueprintCallable, Category = "Multiplayer")
    bool HandlePlayerReconnect(const FString& PlayerId, const FString& SessionToken, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "Multiplayer")
    void ProcessIncomingVehicleState(const FVehicleNetworkState& ClientState);

    UFUNCTION(BlueprintPure, Category = "Multiplayer")
    int32 GetActivePlayerCount() const;

private:
    TMap<FString, FConnectedPlayerSession> Sessions;
    int32 NextGridSlot = 0;
};
