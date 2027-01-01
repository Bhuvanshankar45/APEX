#pragma once

#include "CoreMinimal.h"
#include "VehicleNetworkState.generated.h"

/**
 * Network-replicated vehicle telemetry packet exchanged between the Vehicle Developer's
 * physics pawn and the World & Multiplayer authoritative server (up to 16 players at 30-60 Hz).
 */
USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FVehicleNetworkState
{
    GENERATED_BODY()

    /** Unique authenticated player identifier. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    FString PlayerId;

    /** Selected vehicle asset/configuration identifier (from Garage). */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    FString VehicleId;

    /** World-space position in centimeters (Unreal standard). */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    FVector Position = FVector::ZeroVector;

    /** World-space orientation. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    FRotator Rotation = FRotator::ZeroRotator;

    /** Forward speed in km/h (used for HUD/telemetry & server sanity validation). */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    float Speed = 0.0f;

    /** Normalized steering input [-1.0 = full left, +1.0 = full right]. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    float Steering = 0.0f;

    /** Normalized throttle input [0.0, 1.0]. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    float Throttle = 0.0f;

    /** Normalized brake input [0.0, 1.0]. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    float Brake = 0.0f;

    /** Current transmission gear (-1 = Reverse, 0 = Neutral, 1..8 = Forward gears). */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    int32 Gear = 0;

    /** Whether nitro boost is currently engaged. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    bool bNitroActive = false;

    /** Remaining nitro reserve [0.0, 1.0] for visual/server sanity verification. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    float NitroAmount = 1.0f;

    /** Monotonic client input/state sequence number for reconciliation and anti-replay. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    int64 SequenceNumber = 0;

    /** Authoritative server timestamp (ms) when this snapshot was stamped. */
    UPROPERTY(BlueprintReadWrite, Category = "VehicleNetwork")
    double ServerTimestampMs = 0.0;
};
