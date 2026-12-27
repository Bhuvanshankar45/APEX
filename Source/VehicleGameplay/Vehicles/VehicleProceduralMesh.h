#pragma once

/**
 * VehicleProceduralMesh.h
 * Generates detailed 3D procedural geometry for exterior bodywork, interior cockpit,
 * steering wheel, seats, dashboard, pedals, wheels/rims/calipers, spoilers, body kits,
 * exhausts, headlights, taillights, indicators, and neon strips.
 * Feeds directly into UE5 UProceduralMeshComponent sections.
 */

#include "../VehicleCustomization/VehicleCustomization.h"

namespace ApexVehicle
{

enum class EVehicleMeshSection : uint8_t
{
    ExteriorBody = 0,
    GlassWindows,
    InteriorCockpit,
    InteriorSteeringWheel,
    InteriorSeats,
    BodyKitAero,
    SpoilerWing,
    ExhaustPipes,
    HeadlightLens,
    TaillightBrakeBar,
    IndicatorLights,
    UnderbodyNeon,
    WheelTire,
    WheelRim,
    BrakeRotorCaliper
};

struct FProceduralMeshData
{
    EVehicleMeshSection Section = EVehicleMeshSection::ExteriorBody;
    std::vector<FVec3> Vertices;   // In meters (UE adapter scales by kMetersToUE)
    std::vector<int32_t> Triangles;
    std::vector<FVec3> Normals;
    std::vector<float> UVs;        // Packed (u, v) pairs
};

struct FVehicleCompleteMeshSet
{
    std::vector<FProceduralMeshData> ChassisSections;
    std::array<std::vector<FProceduralMeshData>, 4> WheelAssemblies; // FL, FR, RL, RR
    FProceduralMeshData SteeringWheelMesh;
    FVec3 SteeringWheelPivot = FVec3::Zero();
    std::vector<FVec3> ExhaustTipPositionsLocal;

    size_t GetTotalVertexCount() const;
    size_t GetTotalTriangleCount() const;
};

class VEH_API FVehicleProceduralMeshGenerator
{
public:
    static FVehicleCompleteMeshSet GenerateVehicleMeshes(
        const FVehicleDefinition& Def,
        const FVehicleVisualAppearance& Appearance);
};

} // namespace ApexVehicle
