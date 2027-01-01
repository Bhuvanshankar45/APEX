#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ServerIntegration/VehicleNetworkState.h"
#include "IVehicleIntegrationContract.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UVehicleIntegrationContract : public UInterface
{
    GENERATED_BODY()
};

/**
 * Clean interface implemented by the Vehicle Developer's car Pawn / Actor.
 * The World & Multiplayer module calls these methods to push authoritative
 * network snapshots, grid spawns, and road surface friction modifiers without
 * coupling to vehicle physics internals.
 */
class WORLDANDMULTIPLAYER_API IVehicleIntegrationContract
{
    GENERATED_BODY()

public:
    /** Returns the current local vehicle state to be transmitted to the server. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "VehicleIntegration")
    FVehicleNetworkState CaptureVehicleNetworkState() const;

    /** Applies an interpolated remote state (for remote players) or server correction (for local player). */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "VehicleIntegration")
    void ApplyNetworkVehicleState(const FVehicleNetworkState& State, bool bIsServerCorrection);

    /** Teleports and aligns the vehicle to an authoritative starting grid transform and locks/unlocks controls. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "VehicleIntegration")
    void OnAssignedStartingGrid(const FTransform& GridTransform, bool bControlsLocked);

    /** Unlocks vehicle throttle/steering when the starting lights go green. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "VehicleIntegration")
    void OnRaceControlsUnlocked();

    /** Updates surface grip multiplier from WeatherSystem (e.g., 1.0 dry, 0.72 wet, 0.55 snow). */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "VehicleIntegration")
    void SetSurfaceGripMultiplier(float GripMultiplier);
};
