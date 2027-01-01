#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RoadNetworkGraph.generated.h"

UENUM(BlueprintType)
enum class ERoadSurfaceType : uint8
{
    Asphalt,
    HighwayConcrete,
    Cobblestone,
    DirtMountain,
    DesertSand,
    WetAsphalt,
    CircuitTrack
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FRoadNode
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    int32 NodeId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    FVector WorldPosition = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    bool bIsBridgeOrTunnel = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    bool bIsHiddenShortcut = false;
};

USTRUCT(BlueprintType)
struct WORLDANDMULTIPLAYER_API FRoadSegment
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    int32 SegmentId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    int32 StartNodeId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    int32 EndNodeId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    int32 LaneCount = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    float SpeedLimitKmh = 120.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    ERoadSurfaceType SurfaceType = ERoadSurfaceType::Asphalt;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Road")
    float LengthMeters = 0.0f;
};

/**
 * Interconnected road network graph powering GPS routing, AI racing lines,
 * and dynamic traffic spawning across all biomes.
 */
UCLASS()
class WORLDANDMULTIPLAYER_API URoadNetworkGraph : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Road")
    int32 AddNode(const FVector& Position, bool bBridgeOrTunnel = false, bool bHiddenShortcut = false);

    UFUNCTION(BlueprintCallable, Category = "Road")
    int32 AddSegment(int32 StartNodeId, int32 EndNodeId, int32 LaneCount, float SpeedLimitKmh, ERoadSurfaceType Surface);

    UFUNCTION(BlueprintCallable, Category = "Road")
    int32 FindNearestNode(const FVector& WorldLocation) const;

    UFUNCTION(BlueprintCallable, Category = "Road")
    bool ComputeShortestPath(int32 StartNodeId, int32 GoalNodeId, TArray<FVector>& OutWaypoints, float& OutTotalDistanceMeters) const;

    UFUNCTION(BlueprintPure, Category = "Road")
    const TArray<FRoadSegment>& GetSegments() const { return Segments; }

private:
    TArray<FRoadNode> Nodes;
    TArray<FRoadSegment> Segments;
    TMap<int32, TArray<int32>> Adjacency; // NodeId -> SegmentIds
};
