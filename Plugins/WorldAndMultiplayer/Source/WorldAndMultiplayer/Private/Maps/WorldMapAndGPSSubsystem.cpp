#include "Maps/WorldMapAndGPSSubsystem.h"
#include "RoadSystems/RoadNetworkGraph.h"
#include "Engine/World.h"

void UWorldMapAndGPSSubsystem::RegisterMarker(const FWorldMapMarker& Marker)
{
    for (FWorldMapMarker& Existing : Markers)
    {
        if (Existing.MarkerId == Marker.MarkerId)
        {
            Existing = Marker;
            return;
        }
    }
    Markers.Add(Marker);
}

TArray<FWorldMapMarker> UWorldMapAndGPSSubsystem::GetMarkersByType(EMapMarkerType FilterType) const
{
    TArray<FWorldMapMarker> Out;
    for (const FWorldMapMarker& M : Markers)
    {
        if (M.bIsActive && M.Type == FilterType)
        {
            Out.Add(M);
        }
    }
    return Out;
}

FGPSRouteResult UWorldMapAndGPSSubsystem::CalculateGPSRoute(const FVector& FromLocation, const FVector& DestinationLocation) const
{
    FGPSRouteResult Result;
    if (const UWorld* World = GetWorld())
    {
        if (const URoadNetworkGraph* RoadGraph = World->GetSubsystem<URoadNetworkGraph>())
        {
            const int32 StartNode = RoadGraph->FindNearestNode(FromLocation);
            const int32 EndNode = RoadGraph->FindNearestNode(DestinationLocation);
            Result.bValid = RoadGraph->ComputeShortestPath(StartNode, EndNode, Result.Waypoints, Result.RemainingDistanceMeters);
        }
    }
    return Result;
}

FVector2D UWorldMapAndGPSSubsystem::ProjectWorldToMiniMap(const FVector& PlayerPos, float PlayerYawDeg, const FVector& TargetPos, float MiniMapRadiusMeters) const
{
    const FVector DeltaMeters = (TargetPos - PlayerPos) / 100.0f;
    const float YawRad = FMath::DegreesToRadians(-PlayerYawDeg);
    const float CosY = FMath::Cos(YawRad);
    const float SinY = FMath::Sin(YawRad);

    const float RotX = DeltaMeters.X * CosY - DeltaMeters.Y * SinY;
    const float RotY = DeltaMeters.X * SinY + DeltaMeters.Y * CosY;

    const float InvRadius = 1.0f / FMath::Max(1.0f, MiniMapRadiusMeters);
    return FVector2D(
        FMath::Clamp(RotY * InvRadius, -1.0f, 1.0f),
        FMath::Clamp(RotX * InvRadius, -1.0f, 1.0f)
    );
}
