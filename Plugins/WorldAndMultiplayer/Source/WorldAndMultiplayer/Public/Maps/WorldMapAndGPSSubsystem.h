#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WorldMapAndGPSSubsystem.generated.h"

UENUM(BlueprintType)
enum class EMapMarkerType : uint8
{
    RaceEvent,
    Checkpoint,
    Garage,
    MultiplayerEvent,
    HiddenRoute,
    CustomWaypoint
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FWorldMapMarker
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
    FString MarkerId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
    EMapMarkerType Type = EMapMarkerType::RaceEvent;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
    FVector WorldLocation = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
    bool bIsActive = true;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FGPSRouteResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "GPS")
    bool bValid = false;

    UPROPERTY(BlueprintReadOnly, Category = "GPS")
    TArray<FVector> Waypoints;

    UPROPERTY(BlueprintReadOnly, Category = "GPS")
    float RemainingDistanceMeters = 0.0f;
};

/**
 * Interactive World Map, Mini-Map projection, GPS Navigation, and Map Exploration system.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UWorldMapAndGPSSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Map")
    void RegisterMarker(const FWorldMapMarker& Marker);

    UFUNCTION(BlueprintCallable, Category = "Map")
    TArray<FWorldMapMarker> GetMarkersByType(EMapMarkerType FilterType) const;

    UFUNCTION(BlueprintCallable, Category = "GPS")
    FGPSRouteResult CalculateGPSRoute(const FVector& FromLocation, const FVector& DestinationLocation) const;

    UFUNCTION(BlueprintPure, Category = "MiniMap")
    FVector2D ProjectWorldToMiniMap(const FVector& PlayerPos, float PlayerYawDeg, const FVector& TargetPos, float MiniMapRadiusMeters = 300.0f) const;

private:
    TArray<FWorldMapMarker> Markers;
};
