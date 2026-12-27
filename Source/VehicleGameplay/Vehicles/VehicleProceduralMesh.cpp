#include "VehicleProceduralMesh.h"

namespace ApexVehicle
{

namespace
{

void AddQuad(FProceduralMeshData& Mesh, const FVec3& P0, const FVec3& P1, const FVec3& P2, const FVec3& P3, const FVec3& Normal)
{
    const int32_t Base = static_cast<int32_t>(Mesh.Vertices.size());
    Mesh.Vertices.push_back(P0);
    Mesh.Vertices.push_back(P1);
    Mesh.Vertices.push_back(P2);
    Mesh.Vertices.push_back(P3);
    for (int i = 0; i < 4; ++i)
    {
        Mesh.Normals.push_back(Normal);
    }
    Mesh.UVs.insert(Mesh.UVs.end(), {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f});
    Mesh.Triangles.insert(Mesh.Triangles.end(), {Base, Base + 1, Base + 2, Base, Base + 2, Base + 3});
}

void AddBox(FProceduralMeshData& Mesh, const FVec3& Center, const FVec3& HalfExtents)
{
    const float X0 = Center.X - HalfExtents.X, X1 = Center.X + HalfExtents.X;
    const float Y0 = Center.Y - HalfExtents.Y, Y1 = Center.Y + HalfExtents.Y;
    const float Z0 = Center.Z - HalfExtents.Z, Z1 = Center.Z + HalfExtents.Z;

    // Front (+X), Back (-X), Left (-Y), Right (+Y), Top (+Z), Bottom (-Z)
    AddQuad(Mesh, {X1, Y0, Z0}, {X1, Y1, Z0}, {X1, Y1, Z1}, {X1, Y0, Z1}, {1, 0, 0});
    AddQuad(Mesh, {X0, Y1, Z0}, {X0, Y0, Z0}, {X0, Y0, Z1}, {X0, Y1, Z1}, {-1, 0, 0});
    AddQuad(Mesh, {X0, Y0, Z0}, {X1, Y0, Z0}, {X1, Y0, Z1}, {X0, Y0, Z1}, {0, -1, 0});
    AddQuad(Mesh, {X1, Y1, Z0}, {X0, Y1, Z0}, {X0, Y1, Z1}, {X1, Y1, Z1}, {0, 1, 0});
    AddQuad(Mesh, {X0, Y0, Z1}, {X1, Y0, Z1}, {X1, Y1, Z1}, {X0, Y1, Z1}, {0, 0, 1});
    AddQuad(Mesh, {X0, Y1, Z0}, {X1, Y1, Z0}, {X1, Y0, Z0}, {X0, Y0, Z0}, {0, 0, -1});
}

void AddCylinder(FProceduralMeshData& Mesh, const FVec3& Center, float Radius, float Width, int32_t Segments, int Axis /*0=X, 1=Y, 2=Z*/)
{
    const int32_t BaseIdx = static_cast<int32_t>(Mesh.Vertices.size());
    const float HalfW = Width * 0.5f;

    auto MakeRingPt = [&](float Angle, float Offset) -> FVec3 {
        const float C = std::cos(Angle) * Radius;
        const float S = std::sin(Angle) * Radius;
        if (Axis == 0) return FVec3(Center.X + Offset, Center.Y + C, Center.Z + S);
        if (Axis == 1) return FVec3(Center.X + C, Center.Y + Offset, Center.Z + S);
        return FVec3(Center.X + C, Center.Y + S, Center.Z + Offset);
    };
    auto MakeNormal = [&](float Angle) -> FVec3 {
        const float C = std::cos(Angle);
        const float S = std::sin(Angle);
        if (Axis == 0) return FVec3(0, C, S);
        if (Axis == 1) return FVec3(C, 0, S);
        return FVec3(C, S, 0);
    };

    for (int32_t i = 0; i <= Segments; ++i)
    {
        const float T = static_cast<float>(i) / static_cast<float>(Segments);
        const float Angle = T * 2.0f * kPi;
        const FVec3 N = MakeNormal(Angle);

        Mesh.Vertices.push_back(MakeRingPt(Angle, -HalfW));
        Mesh.Normals.push_back(N);
        Mesh.UVs.insert(Mesh.UVs.end(), {T, 0.0f});

        Mesh.Vertices.push_back(MakeRingPt(Angle, HalfW));
        Mesh.Normals.push_back(N);
        Mesh.UVs.insert(Mesh.UVs.end(), {T, 1.0f});
    }

    for (int32_t i = 0; i < Segments; ++i)
    {
        const int32_t A = BaseIdx + i * 2;
        const int32_t B = A + 1;
        const int32_t C = A + 2;
        const int32_t D = A + 3;
        Mesh.Triangles.insert(Mesh.Triangles.end(), {A, C, B, B, C, D});
    }
}

void BuildWheelAssembly(
    const FVehicleDefinition& Def,
    const FVehicleVisualAppearance& App,
    bool bIsLeft,
    std::vector<FProceduralMeshData>& OutParts)
{
    const float R = Def.Tires.RadiusMeters;
    const float W = Def.Tires.WidthMeters;
    const float RimR = R * 0.64f * App.RimRadiusScale;

    FProceduralMeshData Tire;
    Tire.Section = EVehicleMeshSection::WheelTire;
    AddCylinder(Tire, FVec3::Zero(), R, W, 24, 1);

    FProceduralMeshData Rim;
    Rim.Section = EVehicleMeshSection::WheelRim;
    AddCylinder(Rim, FVec3::Zero(), RimR, W * 0.85f, 20, 1);

    int SpokeCount = 5;
    switch (App.RimStyle)
    {
    case ERimStyle::StockFiveSpoke:  SpokeCount = 5; break;
    case ERimStyle::MultiSpokeMesh:  SpokeCount = 10; break;
    case ERimStyle::DeepDishDrift:   SpokeCount = 6; break;
    case ERimStyle::ForgedMonoblock: SpokeCount = 7; break;
    case ERimStyle::AeroDisc:        SpokeCount = 12; break;
    case ERimStyle::CenterLockRace:  SpokeCount = 8; break;
    }

    const float SideOffset = bIsLeft ? -W * 0.42f : W * 0.42f;
    for (int i = 0; i < SpokeCount; ++i)
    {
        const float Angle = (2.0f * kPi * i) / static_cast<float>(SpokeCount);
        const FVec3 SpokeCenter(std::cos(Angle) * (RimR * 0.52f), SideOffset, std::sin(Angle) * (RimR * 0.52f));
        AddBox(Rim, SpokeCenter, FVec3(RimR * 0.36f, 0.014f, 0.018f));
    }

    FProceduralMeshData Brake;
    Brake.Section = EVehicleMeshSection::BrakeRotorCaliper;
    AddCylinder(Brake, FVec3(0.0f, bIsLeft ? W * 0.15f : -W * 0.15f, 0.0f), RimR * 0.78f, 0.032f, 18, 1);
    // Caliper block mounted on rear/top quadrant of rotor
    AddBox(Brake, FVec3(-RimR * 0.45f, bIsLeft ? W * 0.15f : -W * 0.15f, RimR * 0.30f), FVec3(0.075f, 0.038f, 0.055f));

    OutParts.push_back(std::move(Tire));
    OutParts.push_back(std::move(Rim));
    OutParts.push_back(std::move(Brake));
}

} // namespace

size_t FVehicleCompleteMeshSet::GetTotalVertexCount() const
{
    size_t Total = SteeringWheelMesh.Vertices.size();
    for (const auto& S : ChassisSections) Total += S.Vertices.size();
    for (const auto& W : WheelAssemblies)
    {
        for (const auto& Part : W) Total += Part.Vertices.size();
    }
    return Total;
}

size_t FVehicleCompleteMeshSet::GetTotalTriangleCount() const
{
    size_t Total = SteeringWheelMesh.Triangles.size() / 3;
    for (const auto& S : ChassisSections) Total += S.Triangles.size() / 3;
    for (const auto& W : WheelAssemblies)
    {
        for (const auto& Part : W) Total += Part.Triangles.size() / 3;
    }
    return Total;
}

FVehicleCompleteMeshSet FVehicleProceduralMeshGenerator::GenerateVehicleMeshes(
    const FVehicleDefinition& Def,
    const FVehicleVisualAppearance& App)
{
    FVehicleCompleteMeshSet Out;
    const float HalfL = Def.Chassis.LengthMeters * 0.5f;
    const float HalfW = Def.Chassis.WidthMeters * 0.5f;
    const float H = Def.Chassis.HeightMeters;
    const float ZBase = Def.Tires.RadiusMeters * 0.62f + App.RideHeightOffsetMeters;

    // 1. Exterior Body (Lower hull, sculpted hood, fenders, cabin roof, rear deck)
    FProceduralMeshData Body;
    Body.Section = EVehicleMeshSection::ExteriorBody;
    // Lower chassis tub
    AddBox(Body, FVec3(0.0f, 0.0f, ZBase + H * 0.24f), FVec3(HalfL * 0.96f, HalfW * 0.95f, H * 0.22f));
    // Sculpted nose / hood
    AddBox(Body, FVec3(HalfL * 0.52f, 0.0f, ZBase + H * (0.44f - 0.10f * Def.Visuals.NoseSlope)),
           FVec3(HalfL * 0.44f, HalfW * 0.88f, H * 0.12f));
    // Front & rear fender flares
    AddBox(Body, FVec3(Def.Chassis.WheelbaseMeters * 0.5f, 0.0f, ZBase + H * 0.34f), FVec3(0.45f, HalfW * 0.99f, H * 0.18f));
    AddBox(Body, FVec3(-Def.Chassis.WheelbaseMeters * 0.5f, 0.0f, ZBase + H * 0.36f), FVec3(0.48f, HalfW * 0.99f, H * 0.20f));
    // Cabin roof & pillars
    AddBox(Body, FVec3(-0.18f, 0.0f, ZBase + H * 0.78f * Def.Visuals.CabinHeightScale),
           FVec3(HalfL * 0.32f, HalfW * 0.72f, H * 0.06f));
    // Rear engine deck
    AddBox(Body, FVec3(-HalfL * 0.60f, 0.0f, ZBase + H * 0.48f), FVec3(HalfL * 0.35f, HalfW * 0.86f, H * 0.14f));
    // Side mirrors
    AddBox(Body, FVec3(0.42f, -HalfW * 0.92f, ZBase + H * 0.58f), FVec3(0.08f, 0.11f, 0.05f));
    AddBox(Body, FVec3(0.42f, HalfW * 0.92f, ZBase + H * 0.58f), FVec3(0.08f, 0.11f, 0.05f));
    Out.ChassisSections.push_back(std::move(Body));

    // 2. Glass Windows (Windshield, Side Windows, Rear Glass)
    FProceduralMeshData Glass;
    Glass.Section = EVehicleMeshSection::GlassWindows;
    AddBox(Glass, FVec3(0.55f, 0.0f, ZBase + H * 0.64f), FVec3(0.32f, HalfW * 0.70f, H * 0.14f));
    AddBox(Glass, FVec3(-0.85f, 0.0f, ZBase + H * 0.64f), FVec3(0.30f, HalfW * 0.68f, H * 0.12f));
    AddBox(Glass, FVec3(-0.18f, -HalfW * 0.74f, ZBase + H * 0.62f), FVec3(HalfL * 0.28f, 0.015f, H * 0.14f));
    AddBox(Glass, FVec3(-0.18f, HalfW * 0.74f, ZBase + H * 0.62f), FVec3(HalfL * 0.28f, 0.015f, H * 0.14f));
    Out.ChassisSections.push_back(std::move(Glass));

    // 3. Detailed Interior Cockpit (Floor tub, Dashboard, Center Console, Gauge Cluster, Pedals, Shifter)
    FProceduralMeshData Interior;
    Interior.Section = EVehicleMeshSection::InteriorCockpit;
    AddBox(Interior, FVec3(-0.15f, 0.0f, ZBase + 0.16f), FVec3(0.88f, HalfW * 0.72f, 0.04f)); // Floor tub
    AddBox(Interior, FVec3(0.52f, 0.0f, ZBase + H * 0.45f), FVec3(0.22f, HalfW * 0.70f, 0.16f)); // Dashboard cowl
    AddBox(Interior, FVec3(0.05f, 0.0f, ZBase + 0.34f), FVec3(0.58f, 0.13f, 0.14f)); // Center tunnel
    AddBox(Interior, FVec3(0.14f, 0.0f, ZBase + 0.52f), FVec3(0.03f, 0.03f, 0.11f)); // Gear shifter stalk
    AddBox(Interior, FVec3(0.50f, -0.36f, ZBase + 0.24f), FVec3(0.02f, 0.05f, 0.08f)); // Throttle pedal
    AddBox(Interior, FVec3(0.50f, -0.25f, ZBase + 0.24f), FVec3(0.02f, 0.06f, 0.08f)); // Brake pedal
    Out.ChassisSections.push_back(std::move(Interior));

    // 4. Racing Bucket Seats (Driver + Passenger)
    FProceduralMeshData Seats;
    Seats.Section = EVehicleMeshSection::InteriorSeats;
    for (float SideY : {-0.36f, 0.36f})
    {
        AddBox(Seats, FVec3(-0.16f, SideY, ZBase + 0.26f), FVec3(0.24f, 0.22f, 0.06f)); // Seat cushion
        AddBox(Seats, FVec3(-0.36f, SideY, ZBase + 0.55f), FVec3(0.06f, 0.21f, 0.28f)); // Seat backrest
        AddBox(Seats, FVec3(-0.38f, SideY, ZBase + 0.84f), FVec3(0.05f, 0.11f, 0.09f)); // Headrest
    }
    Out.ChassisSections.push_back(std::move(Seats));

    // 5. Rotating Steering Wheel Mesh (pivoted at SteeringWheelCenter)
    Out.SteeringWheelPivot = Def.Visuals.SteeringWheelCenter;
    Out.SteeringWheelMesh.Section = EVehicleMeshSection::InteriorSteeringWheel;
    const float SwR = Def.Visuals.SteeringWheelRadius;
    AddCylinder(Out.SteeringWheelMesh, FVec3::Zero(), SwR, 0.032f, 20, 0);
    AddBox(Out.SteeringWheelMesh, FVec3::Zero(), FVec3(0.022f, SwR * 0.90f, 0.020f)); // Horizontal spoke
    AddBox(Out.SteeringWheelMesh, FVec3(0.0f, 0.0f, -SwR * 0.45f), FVec3(0.022f, 0.022f, SwR * 0.45f)); // Lower spoke

    // 6. Body Kit Aero Attachments
    if (App.BodyKit != EBodyKitType::Stock)
    {
        FProceduralMeshData Kit;
        Kit.Section = EVehicleMeshSection::BodyKitAero;
        const float SplitterReach = (App.BodyKit == EBodyKitType::TrackCarbon) ? 0.14f : 0.09f;
        AddBox(Kit, FVec3(HalfL + SplitterReach * 0.5f, 0.0f, ZBase + 0.06f), FVec3(SplitterReach, HalfW * 0.96f, 0.02f));
        AddBox(Kit, FVec3(0.0f, -HalfW * 0.98f, ZBase + 0.07f), FVec3(Def.Chassis.WheelbaseMeters * 0.36f, 0.06f, 0.025f));
        AddBox(Kit, FVec3(0.0f, HalfW * 0.98f, ZBase + 0.07f), FVec3(Def.Chassis.WheelbaseMeters * 0.36f, 0.06f, 0.025f));
        AddBox(Kit, FVec3(-HalfL - 0.04f, 0.0f, ZBase + 0.10f), FVec3(0.12f, HalfW * 0.85f, 0.05f)); // Rear diffuser
        Out.ChassisSections.push_back(std::move(Kit));
    }

    // 7. Rear Spoiler / Wing
    if (App.Spoiler != ESpoilerType::None)
    {
        FProceduralMeshData Wing;
        Wing.Section = EVehicleMeshSection::SpoilerWing;
        if (App.Spoiler == ESpoilerType::LipSpoiler)
        {
            AddBox(Wing, FVec3(-HalfL * 0.94f, 0.0f, ZBase + H * 0.58f), FVec3(0.08f, HalfW * 0.78f, 0.03f));
        }
        else
        {
            const float WingZ = ZBase + H * ((App.Spoiler == ESpoilerType::SwanNeckTrackWing) ? 0.92f : 0.82f);
            AddBox(Wing, FVec3(-HalfL * 0.96f, 0.0f, WingZ), FVec3(0.16f, HalfW * 0.94f, 0.022f));
            AddBox(Wing, FVec3(-HalfL * 0.96f, -HalfW * 0.94f, WingZ), FVec3(0.18f, 0.015f, 0.11f)); // Left endplate
            AddBox(Wing, FVec3(-HalfL * 0.96f, HalfW * 0.94f, WingZ), FVec3(0.18f, 0.015f, 0.11f)); // Right endplate
            AddBox(Wing, FVec3(-HalfL * 0.90f, -0.34f, (WingZ + ZBase + H * 0.48f) * 0.5f), FVec3(0.06f, 0.018f, 0.18f));
            AddBox(Wing, FVec3(-HalfL * 0.90f, 0.34f, (WingZ + ZBase + H * 0.48f) * 0.5f), FVec3(0.06f, 0.018f, 0.18f));
        }
        Out.ChassisSections.push_back(std::move(Wing));
    }

    // 8. Exhaust Pipes
    FProceduralMeshData Exhaust;
    Exhaust.Section = EVehicleMeshSection::ExhaustPipes;
    const float ExhaustX = -HalfL - 0.02f;
    const float ExhaustZ = ZBase + 0.14f;
    auto AddTip = [&](float YPos) {
        AddCylinder(Exhaust, FVec3(ExhaustX, YPos, ExhaustZ), 0.048f, 0.12f, 12, 0);
        Out.ExhaustTipPositionsLocal.push_back(FVec3(ExhaustX - 0.06f, YPos, ExhaustZ));
    };
    switch (App.ExhaustType)
    {
    case EExhaustType::StockSingle:    AddTip(-0.52f); break;
    case EExhaustType::DualSport:      AddTip(-0.56f); AddTip(0.56f); break;
    case EExhaustType::QuadTitanium:   AddTip(-0.62f); AddTip(-0.50f); AddTip(0.50f); AddTip(0.62f); break;
    case EExhaustType::CenterExitRace: AddTip(-0.08f); AddTip(0.08f); break;
    }
    Out.ChassisSections.push_back(std::move(Exhaust));

    // 9. Functional Headlights, Taillights/Brake Bar, Turn Indicators, and Underbody Neon
    FProceduralMeshData Headlights;
    Headlights.Section = EVehicleMeshSection::HeadlightLens;
    AddBox(Headlights, FVec3(HalfL * 0.97f, -HalfW * 0.66f, ZBase + H * 0.34f), FVec3(0.04f, 0.16f, 0.05f));
    AddBox(Headlights, FVec3(HalfL * 0.97f, HalfW * 0.66f, ZBase + H * 0.34f), FVec3(0.04f, 0.16f, 0.05f));
    Out.ChassisSections.push_back(std::move(Headlights));

    FProceduralMeshData Taillights;
    Taillights.Section = EVehicleMeshSection::TaillightBrakeBar;
    AddBox(Taillights, FVec3(-HalfL * 0.97f, -HalfW * 0.64f, ZBase + H * 0.42f), FVec3(0.03f, 0.22f, 0.045f));
    AddBox(Taillights, FVec3(-HalfL * 0.97f, HalfW * 0.64f, ZBase + H * 0.42f), FVec3(0.03f, 0.22f, 0.045f));
    Out.ChassisSections.push_back(std::move(Taillights));

    FProceduralMeshData Indicators;
    Indicators.Section = EVehicleMeshSection::IndicatorLights;
    AddBox(Indicators, FVec3(HalfL * 0.96f, -HalfW * 0.84f, ZBase + H * 0.31f), FVec3(0.03f, 0.06f, 0.03f));
    AddBox(Indicators, FVec3(HalfL * 0.96f, HalfW * 0.84f, ZBase + H * 0.31f), FVec3(0.03f, 0.06f, 0.03f));
    AddBox(Indicators, FVec3(-HalfL * 0.96f, -HalfW * 0.84f, ZBase + H * 0.39f), FVec3(0.03f, 0.06f, 0.03f));
    AddBox(Indicators, FVec3(-HalfL * 0.96f, HalfW * 0.84f, ZBase + H * 0.39f), FVec3(0.03f, 0.06f, 0.03f));
    Out.ChassisSections.push_back(std::move(Indicators));

    if (App.bNeonEnabled)
    {
        FProceduralMeshData Neon;
        Neon.Section = EVehicleMeshSection::UnderbodyNeon;
        AddBox(Neon, FVec3(0.0f, -HalfW * 0.84f, ZBase + 0.02f), FVec3(Def.Chassis.WheelbaseMeters * 0.42f, 0.025f, 0.015f));
        AddBox(Neon, FVec3(0.0f, HalfW * 0.84f, ZBase + 0.02f), FVec3(Def.Chassis.WheelbaseMeters * 0.42f, 0.025f, 0.015f));
        Out.ChassisSections.push_back(std::move(Neon));
    }

    // 10. 4 Independent Articulated Wheel Assemblies (FL=0, FR=1, RL=2, RR=3)
    for (int w = 0; w < 4; ++w)
    {
        const bool bIsLeft = (w == 0 || w == 2);
        BuildWheelAssembly(Def, App, bIsLeft, Out.WheelAssemblies[w]);
    }

    return Out;
}

} // namespace ApexVehicle
