#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "OpenWorldRegionManager.generated.h"

UENUM(BlueprintType)
enum class EWorldBiome : uint8
{
    ModernCity,
    SkyscraperDistrict,
    Highways,
    Expressways,
    MountainRoads,
    DesertRoads,
    BeachRoads,
    Countryside,
    BridgesAndTunnels,
    IndustrialAreas,
    ProfessionalCircuit,
    UndergroundStreetRacing,
    HiddenRacingRoutes
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FWorldRegionDescriptor
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World")
    FString RegionId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World")
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World")
    EWorldBiome Biome = EWorldBiome::ModernCity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World")
    FBox Bounds = FBox(ForceInit);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World")
    bool bIsHiddenRoute = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World")
    bool bDiscovered = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRegionDiscoveredSignature, const FString&, RegionId, float, TotalExplorationPercent);

/**
 * Manages all open-world racing biomes, World Partition streaming cells,
 * hidden route discovery, and exploration progress.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API UOpenWorldRegionManager : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFUNCTION(BlueprintCallable, Category = "World")
    void RegisterDefaultApexHorizonRegions();

    UFUNCTION(BlueprintCallable, Category = "World")
    bool GetRegionAtLocation(const FVector& WorldLocation, FWorldRegionDescriptor& OutRegion) const;

    UFUNCTION(BlueprintCallable, Category = "World")
    bool MarkRegionDiscovered(const FString& RegionId);

    UFUNCTION(BlueprintPure, Category = "World")
    float GetExplorationPercentage() const;

    UFUNCTION(BlueprintPure, Category = "World")
    const TArray<FWorldRegionDescriptor>& GetAllRegions() const { return Regions; }

    UPROPERTY(BlueprintAssignable, Category = "World")
    FOnRegionDiscoveredSignature OnRegionDiscovered;

private:
    TArray<FWorldRegionDescriptor> Regions;
};
