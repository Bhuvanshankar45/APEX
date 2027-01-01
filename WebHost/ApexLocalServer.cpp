/**
 * ApexLocalServer.cpp
 * Local HTTP/JSON simulation host powered directly by the C++20 ApexVehicle modules.
 * Runs a 60 Hz physics + remote multiplayer ghost loop on Test Track and Garage Showroom,
 * serving the WebGL2 3D client on http://127.0.0.1:<port>/.
 */

#include "VehicleIntegration/VehicleControllerInstance.h"
#include "VehicleGarage/VehicleGarageSystem.h"
#include "TestTrack/VehicleTestTrack.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace ApexVehicle;

namespace
{

std::atomic<bool> gRunning{true};

void HandleSig(int)
{
    gRunning = false;
}

std::string ReadTextFile(const std::string& Path)
{
    std::ifstream In(Path, std::ios::binary);
    if (!In) return "";
    std::ostringstream Ss;
    Ss << In.rdbuf();
    return Ss.str();
}

std::string JsonEscape(const std::string& S)
{
    std::string Out;
    Out.reserve(S.size() + 8);
    for (char C : S)
    {
        if (C == '"') Out += "\\\"";
        else if (C == '\\') Out += "\\\\";
        else if (C == '\n') Out += "\\n";
        else Out += C;
    }
    return Out;
}

bool ExtractJsonString(const std::string& Body, const std::string& Key, std::string& OutVal)
{
    const std::string Pat = "\"" + Key + "\":";
    size_t Pos = Body.find(Pat);
    if (Pos == std::string::npos) return false;
    Pos += Pat.size();
    while (Pos < Body.size() && (Body[Pos] == ' ' || Body[Pos] == '\t')) ++Pos;
    if (Pos >= Body.size() || Body[Pos] != '"') return false;
    ++Pos;
    size_t End = Body.find('"', Pos);
    if (End == std::string::npos) return false;
    OutVal = Body.substr(Pos, End - Pos);
    return true;
}

bool ExtractJsonFloat(const std::string& Body, const std::string& Key, float& OutVal)
{
    const std::string Pat = "\"" + Key + "\":";
    size_t Pos = Body.find(Pat);
    if (Pos == std::string::npos) return false;
    Pos += Pat.size();
    while (Pos < Body.size() && (Body[Pos] == ' ' || Body[Pos] == '\t')) ++Pos;
    try
    {
        OutVal = std::stof(Body.substr(Pos));
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool ExtractJsonBool(const std::string& Body, const std::string& Key, bool& OutVal)
{
    const std::string Pat = "\"" + Key + "\":";
    size_t Pos = Body.find(Pat);
    if (Pos == std::string::npos) return false;
    Pos += Pat.size();
    while (Pos < Body.size() && (Body[Pos] == ' ' || Body[Pos] == '\t')) ++Pos;
    if (Body.compare(Pos, 4, "true") == 0) { OutVal = true; return true; }
    if (Body.compare(Pos, 5, "false") == 0) { OutVal = false; return true; }
    float Num = 0.0f;
    if (ExtractJsonFloat(Body, Key, Num)) { OutVal = (Num != 0.0f); return true; }
    return false;
}

void AppendVec3Json(std::ostringstream& Os, const FVec3& V)
{
    Os << "[" << V.X << "," << V.Y << "," << V.Z << "]";
}

void AppendQuatJson(std::ostringstream& Os, const FQuat4& Q)
{
    Os << "[" << Q.X << "," << Q.Y << "," << Q.Z << "," << Q.W << "]";
}

void AppendColorJson(std::ostringstream& Os, const FColor4& C)
{
    Os << "[" << C.R << "," << C.G << "," << C.B << "," << C.A << "]";
}

void AppendMeshDataJson(std::ostringstream& Os, const FProceduralMeshData& M)
{
    Os << "{\"section\":" << static_cast<int>(M.Section) << ",\"verts\":[";
    for (size_t i = 0; i < M.Vertices.size(); ++i)
    {
        if (i > 0) Os << ",";
        Os << M.Vertices[i].X << "," << M.Vertices[i].Y << "," << M.Vertices[i].Z;
    }
    Os << "],\"norms\":[";
    for (size_t i = 0; i < M.Normals.size(); ++i)
    {
        if (i > 0) Os << ",";
        Os << M.Normals[i].X << "," << M.Normals[i].Y << "," << M.Normals[i].Z;
    }
    Os << "],\"tris\":[";
    for (size_t i = 0; i < M.Triangles.size(); ++i)
    {
        if (i > 0) Os << ",";
        Os << M.Triangles[i];
    }
    Os << "]}";
}

struct FHostSimContext
{
    std::mutex Mutex;
    std::string ActiveScreen = "drive"; // "drive" or "garage"

    FVehicleGarageSystem Garage{350000};
    FVehicleTestTrack Track;
    FVehicleControllerInstance PlayerCar;

    // Opponent AI car running LocalSimulated + RemoteInterpolated pair to prove multiplayer sync live!
    FVehicleControllerInstance OpponentSourceAI;
    FVehicleControllerInstance OpponentRemoteGhost;

    FRawDeviceInput LatestRawInput;
    bool bUseDirectControls = true;
    float DirectThrottle = 0.0f;
    float DirectBrake = 0.0f;
    float DirectSteer = 0.0f;
    bool bDirectHandbrake = false;
    bool bDirectNitro = false;

    std::string CompareTargetId = "hypercar_valkyrie_x1";
    std::vector<FSkidmarkSegment> PendingSkidmarks;
    std::vector<FCollisionSparkBurst> PendingSparks;
    double SimClockSec = 0.0;
    double LastNetSendSec = 0.0;
    uint32_t MeshVersion = 1;

    void InitAll()
    {
        Track.ResetRace(3);
        SpawnGarageCarOnTrack();

        // Spawn AI opponent slightly ahead on the starting grid
        FVehicleInitParams AiInit;
        AiInit.VehicleId = "hypercar_valkyrie_x1";
        AiInit.NetworkId = 202;
        AiInit.Authority = EVehicleControlAuthority::LocalSimulated;
        AiInit.StartPositionMeters = Track.GetStartGridPosition() + Track.GetStartGridRotation().GetForwardVector() * 10.0f + Track.GetStartGridRotation().GetRightVector() * 3.2f;
        AiInit.StartRotation = Track.GetStartGridRotation();
        OpponentSourceAI.InitializeVehicle(AiInit);
        OpponentSourceAI.GetPhysics().SetGroundQuery([this](const FVec3& P) { return Track.QueryGround(P); });

        AiInit.Authority = EVehicleControlAuthority::RemoteInterpolated;
        OpponentRemoteGhost.InitializeVehicle(AiInit);
    }

    void SpawnGarageCarOnTrack()
    {
        FVehicleInitParams P;
        P.VehicleId = Garage.GetSelectedVehicleId();
        P.NetworkId = 101;
        P.Authority = EVehicleControlAuthority::LocalSimulated;
        P.StartPositionMeters = Track.GetStartGridPosition();
        P.StartRotation = Track.GetStartGridRotation();
        P.Customization = Garage.GetSelectedProfile();
        P.bHasCustomProfile = true;
        PlayerCar.InitializeVehicle(P);
        PlayerCar.GetPhysics().SetGroundQuery([this](const FVec3& Pos) { return Track.QueryGround(Pos); });
        Track.ResetRace(3);
        PendingSkidmarks.clear();
        PendingSparks.clear();
        ++MeshVersion;
    }

    void SyncCustomizationToTrackCar()
    {
        if (PlayerCar.GetBaseSpec().Id == Garage.GetSelectedVehicleId())
        {
            PlayerCar.ApplyCustomization(Garage.GetSelectedProfile());
        }
        ++MeshVersion;
    }

    void Tick(float Dt)
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        SimClockSec += Dt;

        Garage.UpdateShowroom(Dt);

        if (ActiveScreen == "drive")
        {
            if (bUseDirectControls)
            {
                PlayerCar.SetThrottle(DirectThrottle);
                PlayerCar.SetBrake(DirectBrake);
                PlayerCar.SetSteering(DirectSteer);
                PlayerCar.SetHandbrake(bDirectHandbrake);
                PlayerCar.ActivateNitro(bDirectNitro);
            }
            else
            {
                PlayerCar.ProcessRawDeviceInput(Dt, LatestRawInput);
            }

            PlayerCar.TickVehicle(Dt);

            const auto Barrier = Track.CheckBarrierCollision(PlayerCar.GetVehiclePosition());
            if (Barrier.bCollided)
            {
                PlayerCar.GetPhysics().ApplyCollisionImpact(Barrier.ContactPointMeters, Barrier.ContactNormal, Barrier.PenetrationMeters);
            }

            Track.UpdateProgress(Dt, PlayerCar.GetVehiclePosition());

            // Drive AI opponent smoothly around circuit and stream network snapshots at 20 Hz to RemoteGhost
            {
                const FVec3 AiPos = OpponentSourceAI.GetVehiclePosition();
                const FVec3 TargetDir = Track.GetNextTargetDirection(AiPos);
                const FVec3 Fwd = OpponentSourceAI.GetVehicleRotation().GetForwardVector();
                const float CrossZ = Fwd.X * TargetDir.Y - Fwd.Y * TargetDir.X;
                const float Dot = Fwd.X * TargetDir.X + Fwd.Y * TargetDir.Y;
                const float SteerErr = std::atan2(CrossZ, Dot);
                const float AiSteer = Clamp(SteerErr * 2.1f, -1.0f, 1.0f);
                const float TargetSpd = (std::abs(SteerErr) > 0.35f) ? 20.0f : ((std::abs(SteerErr) > 0.16f) ? 31.0f : 44.0f);

                OpponentSourceAI.SetSteering(AiSteer);
                if (OpponentSourceAI.GetVehicleSpeed() > TargetSpd)
                {
                    OpponentSourceAI.SetThrottle(0.0f);
                    OpponentSourceAI.SetBrake(0.65f);
                }
                else
                {
                    OpponentSourceAI.SetBrake(0.0f);
                    OpponentSourceAI.SetThrottle(0.75f);
                }
                OpponentSourceAI.TickVehicle(Dt);

                if (SimClockSec - LastNetSendSec >= 0.05)
                {
                    LastNetSendSec = SimClockSec;
                    OpponentRemoteGhost.PushRemoteNetworkSnapshot(OpponentSourceAI.ExportNetworkSnapshot(SimClockSec));
                }
                OpponentRemoteGhost.TickVehicle(Dt);
            }

            // Build race telemetry including remote ghost blip & position ranking
            FRaceTelemetryInput Race = Track.BuildRaceTelemetry();
            const FVec3 GhostPos = OpponentRemoteGhost.GetVehiclePosition();
            Race.Opponents.push_back({
                202,
                false,
                GhostPos,
                OpponentRemoteGhost.GetVehicleRotation().ToRotator().Yaw,
                MsToKmh(OpponentRemoteGhost.GetVehicleSpeed()),
                FColor4(1.0f, 0.35f, 0.2f, 1.0f)
            });
            Race.TotalRacers = 2;
            const float PlayerProg = (PlayerCar.GetVehiclePosition() - Track.GetStartGridPosition()).Size2D();
            const float GhostProg = (GhostPos - Track.GetStartGridPosition()).Size2D();
            Race.CurrentPosition = (Track.GetCompletedLaps() > 0 || PlayerProg >= GhostProg) ? 1 : 2;
            PlayerCar.SetRaceTelemetry(Race);

            const auto& Effects = PlayerCar.GetLastEffectsState();
            for (const auto& S : Effects.NewSkidmarks)
            {
                if (PendingSkidmarks.size() < 256) PendingSkidmarks.push_back(S);
            }
            for (const auto& Sp : Effects.NewSparkBursts)
            {
                if (PendingSparks.size() < 32) PendingSparks.push_back(Sp);
            }
        }
    }

    std::string BuildWorldJson()
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        std::ostringstream Os;
        Os << "{\"trackHalfWidth\":" << Track.GetTrackHalfWidthMeters() << ",\"centerline\":[";
        const auto& Pts = Track.GetCenterlinePoints();
        for (size_t i = 0; i < Pts.size(); ++i)
        {
            if (i > 0) Os << ",";
            AppendVec3Json(Os, Pts[i]);
        }
        Os << "],\"checkpoints\":[";
        const auto& CPs = Track.GetCheckpoints();
        for (size_t i = 0; i < CPs.size(); ++i)
        {
            if (i > 0) Os << ",";
            Os << "{\"index\":" << CPs[i].Index << ",\"pos\":";
            AppendVec3Json(Os, CPs[i].CenterMeters);
            Os << ",\"dir\":";
            AppendVec3Json(Os, CPs[i].ForwardDir);
            Os << "}";
        }
        Os << "],\"catalog\":[";
        const auto& Cat = FVehicleCatalog::GetAllVehicles();
        for (size_t i = 0; i < Cat.size(); ++i)
        {
            if (i > 0) Os << ",";
            const auto& V = Cat[i];
            const auto Stats = FVehicleCatalog::ComputeBaseStats(V);
            Os << "{\"id\":\"" << JsonEscape(V.Id) << "\""
               << ",\"name\":\"" << JsonEscape(V.DisplayName) << "\""
               << ",\"manufacturer\":\"" << JsonEscape(V.Manufacturer) << "\""
               << ",\"class\":\"" << JsonEscape(FVehicleCatalog::GetClassDisplayName(V.VehicleClass)) << "\""
               << ",\"price\":" << V.PurchasePriceCredits
               << ",\"owned\":" << (Garage.IsVehicleOwned(V.Id) ? "true" : "false")
               << ",\"hp\":" << Stats.Horsepower
               << ",\"topSpeed\":" << Stats.EstimatedTopSpeedKmh
               << ",\"zeroTo100\":" << Stats.EstimatedZeroToHundredSec
               << ",\"pi\":" << Stats.PerformanceIndex
               << "}";
        }
        Os << "]}";
        return Os.str();
    }

    std::string BuildMeshJson(const std::string& Target)
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        const FVehicleDefinition* DefPtr = nullptr;
        FVehicleCustomizationProfile Prof;
        if (Target == "remote")
        {
            DefPtr = &OpponentRemoteGhost.GetResolvedSpec();
            Prof = OpponentRemoteGhost.GetCustomization();
        }
        else if (Target == "garage")
        {
            DefPtr = &Garage.GetSelectedBaseDefinition();
            Prof = Garage.GetSelectedProfile();
        }
        else
        {
            DefPtr = &PlayerCar.GetBaseSpec();
            Prof = PlayerCar.GetCustomization();
        }

        const FVehicleDefinition Resolved = FVehicleCustomizationSystem::BuildCustomizedDefinition(*DefPtr, Prof);
        const FVehicleVisualAppearance App = FVehicleCustomizationSystem::BuildVisualAppearance(Prof);
        const FVehicleCompleteMeshSet Mesh = FVehicleProceduralMeshGenerator::GenerateVehicleMeshes(Resolved, App);

        std::ostringstream Os;
        Os << "{\"meshVersion\":" << MeshVersion
           << ",\"wheelbase\":" << Resolved.Chassis.WheelbaseMeters
           << ",\"frontWeightBias\":" << Resolved.Chassis.FrontWeightBias
           << ",\"trackWidth\":" << Resolved.Chassis.TrackWidthMeters
           << ",\"tireRadius\":" << Resolved.Tires.RadiusMeters
           << ",\"frontCamber\":" << App.FrontCamberDeg
           << ",\"rearCamber\":" << App.RearCamberDeg
           << ",\"steeringWheelPivot\":";
        AppendVec3Json(Os, Mesh.SteeringWheelPivot);
        Os << ",\"exhaustTips\":[";
        for (size_t i = 0; i < Mesh.ExhaustTipPositionsLocal.size(); ++i)
        {
            if (i > 0) Os << ",";
            AppendVec3Json(Os, Mesh.ExhaustTipPositionsLocal[i]);
        }
        Os << "],\"chassisSections\":[";
        for (size_t i = 0; i < Mesh.ChassisSections.size(); ++i)
        {
            if (i > 0) Os << ",";
            AppendMeshDataJson(Os, Mesh.ChassisSections[i]);
        }
        Os << "],\"steeringWheelMesh\":";
        AppendMeshDataJson(Os, Mesh.SteeringWheelMesh);
        Os << ",\"wheels\":[";
        for (int w = 0; w < 4; ++w)
        {
            if (w > 0) Os << ",";
            Os << "[";
            for (size_t p = 0; p < Mesh.WheelAssemblies[w].size(); ++p)
            {
                if (p > 0) Os << ",";
                AppendMeshDataJson(Os, Mesh.WheelAssemblies[w][p]);
            }
            Os << "]";
        }
        Os << "]}";
        return Os.str();
    }

    std::string BuildStateJson()
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        const auto& P = PlayerCar.GetPhysics().GetState();
        const auto& Spec = PlayerCar.GetResolvedSpec();
        const auto& Cam = PlayerCar.GetLastCameraOutput();
        const auto HUD = PlayerCar.BuildCurrentHUDState();
        const auto& Aud = PlayerCar.GetLastAudioState();
        const auto& Vfx = PlayerCar.GetLastEffectsState();
        const auto& Assists = PlayerCar.GetPhysics().GetAssists();

        const auto& GP = OpponentRemoteGhost.GetActivePresentationState();
        const auto& Showroom = Garage.GetShowroomState();
        const auto GStats = Garage.ComputeSelectedStats();
        const auto GApp = FVehicleCustomizationSystem::BuildVisualAppearance(Garage.GetSelectedProfile());
        const auto& GProf = Garage.GetSelectedProfile();
        const auto Cmp = Garage.CompareVehicles(Garage.GetSelectedVehicleId(), CompareTargetId);

        std::ostringstream Os;
        Os << "{\"screen\":\"" << ActiveScreen << "\",\"meshVersion\":" << MeshVersion << ",";

        // Player vehicle
        Os << "\"vehicle\":{\"id\":\"" << JsonEscape(Spec.Id) << "\",\"name\":\"" << JsonEscape(Spec.DisplayName) << "\","
           << "\"pos\":";
        AppendVec3Json(Os, P.PositionMeters);
        Os << ",\"rot\":";
        AppendQuatJson(Os, P.Rotation);
        Os << ",\"speedKmh\":" << P.SpeedKmh
           << ",\"rpm\":" << P.EngineRPM
           << ",\"redline\":" << Spec.Engine.RedlineRPM
           << ",\"gear\":" << P.CurrentGear
           << ",\"turboBar\":" << P.TurboBoostBar
           << ",\"nitro\":" << (P.NitroUnits / std::max(1.0f, Spec.Nitro.CapacityUnits))
           << ",\"nitroActive\":" << (P.bNitroActive ? "true" : "false")
           << ",\"driftAngle\":" << P.DriftAngleDeg
           << ",\"drifting\":" << (P.bIsDrifting ? "true" : "false")
           << ",\"driftScore\":" << P.SessionDriftScore
           << ",\"steerWheelDeg\":" << P.VisualSteerWheelAngleDeg
           << ",\"integrity\":" << P.Damage.OverallIntegrity
           << ",\"absOn\":" << (Assists.bABSEnabled ? "true" : "false")
           << ",\"tcsOn\":" << (Assists.bTCSEnabled ? "true" : "false")
           << ",\"lighting\":{\"headLow\":" << (P.Lighting.bHeadlightsLow ? "true" : "false")
           << ",\"headHigh\":" << (P.Lighting.bHeadlightsHigh ? "true" : "false")
           << ",\"brake\":" << (P.Lighting.bBrakeLights ? "true" : "false")
           << ",\"reverse\":" << (P.Lighting.bReverseLights ? "true" : "false")
           << ",\"leftBlink\":" << (((P.Lighting.bLeftIndicator || P.Lighting.bHazards) && P.Lighting.bIndicatorBlinkOn) ? "true" : "false")
           << ",\"rightBlink\":" << (((P.Lighting.bRightIndicator || P.Lighting.bHazards) && P.Lighting.bIndicatorBlinkOn) ? "true" : "false")
           << "},\"wheels\":[";
        for (int w = 0; w < 4; ++w)
        {
            if (w > 0) Os << ",";
            Os << "{\"steer\":" << P.Wheels[w].SteerAngleDeg
               << ",\"spin\":" << P.Wheels[w].SpinAngleRad
               << ",\"susp\":" << P.Wheels[w].SuspensionOffsetMeters
               << ",\"brakeGlow\":" << Vfx.Wheels[w].BrakeRotorGlow
               << ",\"smoke\":" << Vfx.Wheels[w].DriftSmokeEmissionRate
               << ",\"dust\":" << Vfx.Wheels[w].DustEmissionRate
               << ",\"surface\":" << static_cast<int>(P.Wheels[w].Surface)
               << ",\"abs\":" << (P.Wheels[w].bABSActive ? "true" : "false")
               << ",\"tcs\":" << (P.Wheels[w].bTCSActive ? "true" : "false")
               << "}";
        }
        Os << "]},";

        // Remote multiplayer ghost
        Os << "\"remote\":{\"pos\":";
        AppendVec3Json(Os, GP.PositionMeters);
        Os << ",\"rot\":";
        AppendQuatJson(Os, GP.Rotation);
        Os << ",\"speedKmh\":" << GP.SpeedKmh << ",\"wheels\":[";
        for (int w = 0; w < 4; ++w)
        {
            if (w > 0) Os << ",";
            Os << "{\"steer\":" << GP.Wheels[w].SteerAngleDeg
               << ",\"spin\":" << GP.Wheels[w].SpinAngleRad
               << ",\"susp\":" << GP.Wheels[w].SuspensionOffsetMeters << "}";
        }
        Os << "]},";

        // Camera
        Os << "\"camera\":{\"mode\":" << static_cast<int>(Cam.ActiveMode)
           << ",\"fov\":" << Cam.FieldOfViewDeg << ",\"pos\":";
        AppendVec3Json(Os, Cam.WorldPositionMeters);
        Os << ",\"rot\":";
        AppendQuatJson(Os, Cam.WorldRotation);
        Os << "},";

        // HUD
        Os << "\"hud\":{\"speed\":" << HUD.DisplaySpeed
           << ",\"unit\":\"" << HUD.SpeedUnit << "\""
           << ",\"rpmNorm\":" << HUD.RPMNormalized
           << ",\"shiftLight\":" << (HUD.bShiftLightWarning ? "true" : "false")
           << ",\"gear\":\"" << HUD.GearText << "\""
           << ",\"trans\":\"" << HUD.TransmissionBadge << "\""
           << ",\"nitro\":" << HUD.NitroNormalized
           << ",\"posText\":\"" << HUD.PositionText << "\""
           << ",\"lapText\":\"" << HUD.LapText << "\""
           << ",\"lapTime\":\"" << HUD.CurrentLapTimeText << "\""
           << ",\"bestTime\":\"" << HUD.BestLapTimeText << "\""
           << ",\"totalTime\":\"" << HUD.TotalRaceTimeText << "\""
           << ",\"cpText\":\"" << HUD.CheckpointText << "\""
           << ",\"cpDist\":" << HUD.DistanceToCheckpointMeters
           << ",\"cpBearing\":" << HUD.CheckpointBearingDeg
           << ",\"progress\":" << HUD.RaceProgressNormalized
           << ",\"progressText\":\"" << HUD.RaceProgressText << "\""
           << ",\"nextCP\":";
        AppendVec3Json(Os, HUD.MiniMap.NextCheckpointPosMeters);
        Os << "},";

        // Audio + Effects
        Os << "\"audio\":{\"engineHz\":" << Aud.EngineFundamentalHz
           << ",\"engineGain\":" << Aud.EngineGain
           << ",\"load\":" << Aud.EngineLoad
           << ",\"turboHz\":" << Aud.TurboWhineHz
           << ",\"turboGain\":" << Aud.TurboWhineGain
           << ",\"bov\":" << Aud.BlowOffValveEnvelope
           << ",\"shift\":" << Aud.GearShiftEnvelope
           << ",\"backfire\":" << Aud.BackfireEnvelope
           << ",\"screechGain\":" << Aud.TireScreechGain
           << ",\"screechPitch\":" << Aud.TireScreechPitch
           << ",\"gravel\":" << Aud.GravelNoiseGain
           << ",\"wind\":" << Aud.WindNoiseGain
           << ",\"nitro\":" << Aud.NitroWhooshGain
           << ",\"crash\":" << Aud.CollisionThudEnvelope << "},";

        Os << "\"effects\":{\"nitroLen\":" << Vfx.NitroFlameLengthMeters
           << ",\"nitroInt\":" << Vfx.NitroFlameIntensity
           << ",\"backfire\":" << Vfx.ExhaustBackfireFlash
           << ",\"speedLines\":" << Vfx.SpeedLinesIntensity
           << ",\"skids\":[";
        for (size_t i = 0; i < PendingSkidmarks.size(); ++i)
        {
            if (i > 0) Os << ",";
            Os << "{\"s\":";
            AppendVec3Json(Os, PendingSkidmarks[i].StartWorldMeters);
            Os << ",\"e\":";
            AppendVec3Json(Os, PendingSkidmarks[i].EndWorldMeters);
            Os << ",\"o\":" << PendingSkidmarks[i].Opacity << "}";
        }
        PendingSkidmarks.clear();
        Os << "],\"sparks\":[";
        for (size_t i = 0; i < PendingSparks.size(); ++i)
        {
            if (i > 0) Os << ",";
            Os << "{\"p\":";
            AppendVec3Json(Os, PendingSparks[i].WorldPointMeters);
            Os << ",\"n\":";
            AppendVec3Json(Os, PendingSparks[i].WorldNormal);
            Os << ",\"i\":" << PendingSparks[i].Intensity << "}";
        }
        PendingSparks.clear();
        Os << "]},";

        // Garage & Appearance
        Os << "\"appearance\":{\"paint\":";
        AppendColorJson(Os, GApp.BodyColor);
        Os << ",\"metallic\":" << GApp.Metallic
           << ",\"roughness\":" << GApp.Roughness
           << ",\"rimColor\":";
        AppendColorJson(Os, GApp.RimColor);
        Os << ",\"neonOn\":" << (GApp.bNeonEnabled ? "true" : "false")
           << ",\"neonColor\":";
        AppendColorJson(Os, GApp.NeonColor);
        Os << ",\"tint\":" << GApp.WindowTintOpacity
           << ",\"caliper\":" << "[" << GApp.CaliperColorR << "," << GApp.CaliperColorG << "," << GApp.CaliperColorB << "]"
           << "},";

        Os << "\"garage\":{\"credits\":" << Garage.GetCredits()
           << ",\"selectedId\":\"" << JsonEscape(Garage.GetSelectedVehicleId()) << "\""
           << ",\"owned\":" << (Garage.IsVehicleOwned(Garage.GetSelectedVehicleId()) ? "true" : "false")
           << ",\"turntableYaw\":" << Showroom.TurntableYawDeg
           << ",\"autoRotate\":" << (Showroom.bAutoRotateTurntable ? "true" : "false")
           << ",\"interior\":" << (Showroom.bInteriorInspection ? "true" : "false")
           << ",\"camPos\":";
        AppendVec3Json(Os, Showroom.CameraPositionMeters);
        Os << ",\"camRot\":";
        AppendQuatJson(Os, Showroom.CameraRotation);
        Os << ",\"camFov\":" << Showroom.FieldOfViewDeg
           << ",\"profile\":{\"finish\":" << static_cast<int>(GProf.PaintFinish)
           << ",\"bodyKit\":" << static_cast<int>(GProf.BodyKit)
           << ",\"spoiler\":" << static_cast<int>(GProf.Spoiler)
           << ",\"rimStyle\":" << static_cast<int>(GProf.RimStyle)
           << ",\"tire\":" << static_cast<int>(GProf.TireCompound)
           << ",\"exhaust\":" << static_cast<int>(GProf.ExhaustType)
           << ",\"decal\":" << static_cast<int>(GProf.DecalStyle)
           << ",\"neon\":" << (GProf.bNeonEnabled ? "true" : "false")
           << ",\"tint\":" << GProf.WindowTintOpacity
           << ",\"rideHeightMm\":" << GProf.RideHeightOffsetMm
           << ",\"camber\":" << GProf.FrontCamberDeg
           << ",\"engStage\":" << static_cast<int>(GProf.EngineUpgrade)
           << ",\"turboStage\":" << static_cast<int>(GProf.TurboUpgrade)
           << ",\"brakeStage\":" << static_cast<int>(GProf.BrakeUpgrade)
           << ",\"transStage\":" << static_cast<int>(GProf.TransmissionUpgrade)
           << ",\"suspStage\":" << static_cast<int>(GProf.SuspensionUpgrade)
           << ",\"finalDrive\":" << GProf.FinalDriveScale
           << ",\"brakeBias\":" << GProf.BrakeBiasFront
           << ",\"diffLock\":" << GProf.DifferentialLock
           << "},\"stats\":{\"hp\":" << GStats.Horsepower
           << ",\"torque\":" << GStats.PeakTorqueNm
           << ",\"weight\":" << GStats.CurbWeightKg
           << ",\"topSpeed\":" << GStats.EstimatedTopSpeedKmh
           << ",\"zeroTo100\":" << GStats.EstimatedZeroToHundredSec
           << ",\"handling\":" << GStats.HandlingRating
           << ",\"braking\":" << GStats.BrakingRating
           << ",\"pi\":" << GStats.PerformanceIndex
           << "},\"compare\":{\"targetId\":\"" << JsonEscape(CompareTargetId) << "\""
           << ",\"hpDelta\":" << Cmp.HorsepowerDelta
           << ",\"topSpeedDelta\":" << Cmp.TopSpeedDeltaKmh
           << ",\"zeroTo100Delta\":" << Cmp.ZeroToHundredDeltaSec
           << ",\"weightDelta\":" << Cmp.WeightDeltaKg
           << ",\"handlingDelta\":" << Cmp.HandlingDelta
           << ",\"brakingDelta\":" << Cmp.BrakingDelta
           << ",\"piDelta\":" << Cmp.PerformanceIndexDelta
           << "}}}";
        return Os.str();
    }

    void ApplyInputJson(const std::string& Body)
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        std::string Src = "direct";
        ExtractJsonString(Body, "source", Src);

        if (Src == "tilt")
        {
            bUseDirectControls = false;
            PlayerCar.GetInputProcessor().GetMutableLayoutConfig().ActiveSource = EControlSource::TiltSteering;
            ExtractJsonFloat(Body, "tiltDeg", LatestRawInput.TiltRollDeg);
            ExtractJsonBool(Body, "throttleBool", LatestRawInput.bTouchThrottle);
            ExtractJsonBool(Body, "brakeBool", LatestRawInput.bTouchBrake);
            ExtractJsonBool(Body, "handbrake", LatestRawInput.bTouchHandbrake);
            ExtractJsonBool(Body, "nitro", LatestRawInput.bTouchNitro);
        }
        else if (Src == "touch")
        {
            bUseDirectControls = false;
            PlayerCar.GetInputProcessor().GetMutableLayoutConfig().ActiveSource = EControlSource::TouchButtons;
            ExtractJsonBool(Body, "touchLeft", LatestRawInput.bTouchLeft);
            ExtractJsonBool(Body, "touchRight", LatestRawInput.bTouchRight);
            ExtractJsonBool(Body, "throttleBool", LatestRawInput.bTouchThrottle);
            ExtractJsonBool(Body, "brakeBool", LatestRawInput.bTouchBrake);
            ExtractJsonBool(Body, "handbrake", LatestRawInput.bTouchHandbrake);
            ExtractJsonBool(Body, "nitro", LatestRawInput.bTouchNitro);
        }
        else
        {
            bUseDirectControls = true;
            ExtractJsonFloat(Body, "throttle", DirectThrottle);
            ExtractJsonFloat(Body, "brake", DirectBrake);
            ExtractJsonFloat(Body, "steer", DirectSteer);
            ExtractJsonBool(Body, "handbrake", bDirectHandbrake);
            ExtractJsonBool(Body, "nitro", bDirectNitro);
        }

        float LookYaw = 0.0f, LookPitch = 0.0f;
        if (ExtractJsonFloat(Body, "lookYaw", LookYaw) || ExtractJsonFloat(Body, "lookPitch", LookPitch))
        {
            PlayerCar.GetCameraSystem().SetLookInput(LookYaw, LookPitch);
        }
    }

    std::string ApplyActionJson(const std::string& Body)
    {
        std::lock_guard<std::mutex> Lock(Mutex);
        std::string Action;
        if (!ExtractJsonString(Body, "action", Action)) return "{\"ok\":false,\"msg\":\"missing action\"}";

        if (Action == "switchScreen")
        {
            std::string Screen;
            if (ExtractJsonString(Body, "screen", Screen) && (Screen == "drive" || Screen == "garage"))
            {
                ActiveScreen = Screen;
            }
            return "{\"ok\":true}";
        }
        if (Action == "cycleCamera") { PlayerCar.GetCameraSystem().CycleCameraMode(); return "{\"ok\":true}"; }
        if (Action == "setCamera")
        {
            float Mode = 0;
            if (ExtractJsonFloat(Body, "mode", Mode))
            {
                PlayerCar.GetCameraSystem().SetCameraMode(static_cast<ECameraMode>(Clamp(Mode, 0.0f, 4.0f)));
            }
            return "{\"ok\":true}";
        }
        if (Action == "shiftUp") { PlayerCar.ShiftUp(); return "{\"ok\":true}"; }
        if (Action == "shiftDown") { PlayerCar.ShiftDown(); return "{\"ok\":true}"; }
        if (Action == "toggleTrans")
        {
            const auto Cur = PlayerCar.GetPhysics().GetState().TransmissionMode;
            PlayerCar.SetTransmissionMode(Cur == ETransmissionMode::Automatic ? ETransmissionMode::Manual : ETransmissionMode::Automatic);
            return "{\"ok\":true}";
        }
        if (Action == "toggleHeadlights") { PlayerCar.GetPhysics().GetMutableState().Lighting.bHeadlightsLow = !PlayerCar.GetPhysics().GetState().Lighting.bHeadlightsLow; return "{\"ok\":true}"; }
        if (Action == "toggleHighBeam") { auto& L = PlayerCar.GetPhysics().GetMutableState().Lighting; L.bHeadlightsLow = true; L.bHeadlightsHigh = !L.bHeadlightsHigh; return "{\"ok\":true}"; }
        if (Action == "leftInd") { auto& L = PlayerCar.GetPhysics().GetMutableState().Lighting; L.bLeftIndicator = !L.bLeftIndicator; L.bRightIndicator = false; L.bHazards = false; return "{\"ok\":true}"; }
        if (Action == "rightInd") { auto& L = PlayerCar.GetPhysics().GetMutableState().Lighting; L.bRightIndicator = !L.bRightIndicator; L.bLeftIndicator = false; L.bHazards = false; return "{\"ok\":true}"; }
        if (Action == "hazards") { auto& L = PlayerCar.GetPhysics().GetMutableState().Lighting; L.bHazards = !L.bHazards; return "{\"ok\":true}"; }
        if (Action == "toggleMph") { PlayerCar.GetHUDModel().SetUseMph(!PlayerCar.GetHUDModel().GetUseMph()); return "{\"ok\":true}"; }
        if (Action == "toggleABS") { auto A = PlayerCar.GetPhysics().GetAssists(); A.bABSEnabled = !A.bABSEnabled; PlayerCar.GetPhysics().SetAssists(A); return "{\"ok\":true}"; }
        if (Action == "toggleTCS") { auto A = PlayerCar.GetPhysics().GetAssists(); A.bTCSEnabled = !A.bTCSEnabled; PlayerCar.GetPhysics().SetAssists(A); return "{\"ok\":true}"; }
        if (Action == "resetTrack") { SpawnGarageCarOnTrack(); return "{\"ok\":true}"; }
        if (Action == "repair") { PlayerCar.GetPhysics().RepairAllDamage(); return "{\"ok\":true}"; }
        if (Action == "spawnToTrack")
        {
            if (Garage.IsVehicleOwned(Garage.GetSelectedVehicleId()))
            {
                SpawnGarageCarOnTrack();
                ActiveScreen = "drive";
                return "{\"ok\":true}";
            }
            return "{\"ok\":false,\"msg\":\"Purchase vehicle before driving\"}";
        }

        // Garage actions
        if (Action == "garageSelect")
        {
            std::string Id;
            if (ExtractJsonString(Body, "vehicleId", Id))
            {
                Garage.SelectVehicle(Id);
                ++MeshVersion;
            }
            return "{\"ok\":true}";
        }
        if (Action == "garageCompare")
        {
            ExtractJsonString(Body, "vehicleId", CompareTargetId);
            return "{\"ok\":true}";
        }
        if (Action == "garageBuy")
        {
            const auto Res = Garage.PurchaseVehicle(Garage.GetSelectedVehicleId());
            if (Res == EGarageOperationResult::Success) { ++MeshVersion; return "{\"ok\":true}"; }
            if (Res == EGarageOperationResult::InsufficientCredits) return "{\"ok\":false,\"msg\":\"Insufficient credits\"}";
            return "{\"ok\":false,\"msg\":\"Already owned\"}";
        }
        if (Action == "garageAddCredits") { Garage.AddCredits(100000); return "{\"ok\":true}"; }
        if (Action == "garageOrbit")
        {
            float Dy = 0.0f, Dp = 0.0f;
            ExtractJsonFloat(Body, "dy", Dy);
            ExtractJsonFloat(Body, "dp", Dp);
            Garage.OrbitCamera(Dy, Dp);
            return "{\"ok\":true}";
        }
        if (Action == "garageZoom")
        {
            float Dz = 0.0f;
            ExtractJsonFloat(Body, "dz", Dz);
            Garage.ZoomCamera(Dz);
            return "{\"ok\":true}";
        }
        if (Action == "garageTurntable")
        {
            bool Auto = true;
            if (ExtractJsonBool(Body, "auto", Auto)) Garage.SetAutoRotateTurntable(Auto);
            float Dy = 0.0f;
            if (ExtractJsonFloat(Body, "dy", Dy)) Garage.RotateTurntable(Dy);
            return "{\"ok\":true}";
        }
        if (Action == "garageInterior")
        {
            bool In = false;
            ExtractJsonBool(Body, "enter", In);
            Garage.SetInteriorInspection(In);
            return "{\"ok\":true}";
        }
        if (Action == "garagePaint")
        {
            float R = 0.8f, G = 0.1f, B = 0.1f, F = 0.0f;
            ExtractJsonFloat(Body, "r", R);
            ExtractJsonFloat(Body, "g", G);
            ExtractJsonFloat(Body, "b", B);
            ExtractJsonFloat(Body, "finish", F);
            Garage.SetPaint(FColor4(R, G, B, 1.0f), FColor4(0.1f, 0.1f, 0.12f, 1.0f), static_cast<EPaintFinish>(Clamp(F, 0.0f, 4.0f)));
            SyncCustomizationToTrackCar();
            return "{\"ok\":true}";
        }
        if (Action == "garageNeon")
        {
            bool En = false;
            float R = 0.0f, G = 0.85f, B = 1.0f;
            ExtractJsonBool(Body, "enabled", En);
            ExtractJsonFloat(Body, "r", R);
            ExtractJsonFloat(Body, "g", G);
            ExtractJsonFloat(Body, "b", B);
            Garage.SetNeon(En, FColor4(R, G, B, 1.0f));
            SyncCustomizationToTrackCar();
            return "{\"ok\":true}";
        }
        if (Action == "garageTint")
        {
            float T = 0.35f;
            ExtractJsonFloat(Body, "tint", T);
            Garage.SetWindowTint(T);
            SyncCustomizationToTrackCar();
            return "{\"ok\":true}";
        }
        if (Action == "garagePart")
        {
            std::string Kind;
            float Val = 0.0f;
            ExtractJsonString(Body, "kind", Kind);
            ExtractJsonFloat(Body, "val", Val);
            const int V = static_cast<int>(std::round(Val));
            EGarageOperationResult Res = EGarageOperationResult::Success;

            if (Kind == "bodyKit") Res = Garage.PurchaseBodyKit(static_cast<EBodyKitType>(Clamp(Val, 0.0f, 3.0f)));
            else if (Kind == "spoiler") Res = Garage.PurchaseSpoiler(static_cast<ESpoilerType>(Clamp(Val, 0.0f, 3.0f)));
            else if (Kind == "tire") Res = Garage.PurchaseTireCompound(static_cast<ETireCompound>(Clamp(Val, 0.0f, 5.0f)));
            else if (Kind == "exhaust") Res = Garage.PurchaseExhaust(static_cast<EExhaustType>(Clamp(Val, 0.0f, 3.0f)));
            else if (Kind == "rim") Garage.SetRimStyle(static_cast<ERimStyle>(Clamp(Val, 0.0f, 5.0f)), Garage.GetSelectedProfile().RimColor, 19.0f);
            else if (Kind == "engine") Res = Garage.PurchaseEngineUpgrade(static_cast<EUpgradeStage>(Clamp(Val, 0.0f, 3.0f)));
            else if (Kind == "turbo") Res = Garage.PurchaseTurboUpgrade(static_cast<EUpgradeStage>(Clamp(Val, 0.0f, 3.0f)));
            else if (Kind == "brake") Res = Garage.PurchaseBrakeUpgrade(static_cast<EUpgradeStage>(Clamp(Val, 0.0f, 3.0f)));
            else if (Kind == "trans") Res = Garage.PurchaseTransmissionUpgrade(static_cast<EUpgradeStage>(Clamp(Val, 0.0f, 3.0f)));
            else if (Kind == "susp") Res = Garage.PurchaseSuspensionUpgrade(static_cast<EUpgradeStage>(Clamp(Val, 0.0f, 3.0f)));
            else (void)V;

            if (Res == EGarageOperationResult::Success || Res == EGarageOperationResult::AlreadyOwned)
            {
                SyncCustomizationToTrackCar();
                return "{\"ok\":true}";
            }
            if (Res == EGarageOperationResult::VehicleNotOwned) return "{\"ok\":false,\"msg\":\"Buy vehicle first\"}";
            return "{\"ok\":false,\"msg\":\"Insufficient credits\"}";
        }
        if (Action == "garageTune")
        {
            float Ride = 0.0f, Camber = -1.2f, FinalDrive = 1.0f, Bias = 0.64f, Diff = 0.5f;
            ExtractJsonFloat(Body, "rideHeightMm", Ride);
            ExtractJsonFloat(Body, "camber", Camber);
            ExtractJsonFloat(Body, "finalDrive", FinalDrive);
            ExtractJsonFloat(Body, "brakeBias", Bias);
            ExtractJsonFloat(Body, "diffLock", Diff);
            Garage.SetSuspensionSetup(Ride, Camber, Camber, 1.0f, 1.0f);
            Garage.SetPerformanceTuning(FinalDrive, Bias, Diff, 32.0f, 14.0f);
            SyncCustomizationToTrackCar();
            return "{\"ok\":true}";
        }

        return "{\"ok\":false,\"msg\":\"unknown action\"}";
    }
};

void SendHttpResponse(int ClientFd, int StatusCode, const std::string& ContentType, const std::string& Body)
{
    const char* StatusText = (StatusCode == 200) ? "OK" : ((StatusCode == 404) ? "Not Found" : "Bad Request");
    std::ostringstream Hdr;
    Hdr << "HTTP/1.1 " << StatusCode << " " << StatusText << "\r\n"
        << "Content-Type: " << ContentType << "\r\n"
        << "Content-Length: " << Body.size() << "\r\n"
        << "Cache-Control: no-store\r\n"
        << "Access-Control-Allow-Origin: *\r\n"
        << "Connection: close\r\n\r\n";
    const std::string Full = Hdr.str() + Body;
    size_t Sent = 0;
    while (Sent < Full.size())
    {
        const ssize_t N = send(ClientFd, Full.data() + Sent, Full.size() - Sent, 0);
        if (N <= 0) break;
        Sent += static_cast<size_t>(N);
    }
}

void HandleClient(int ClientFd, FHostSimContext& Ctx, const std::string& WebDir)
{
    std::string Req;
    char Buf[4096];
    size_t ContentLen = 0;
    size_t HeaderEnd = std::string::npos;

    while (true)
    {
        const ssize_t N = recv(ClientFd, Buf, sizeof(Buf), 0);
        if (N <= 0) break;
        Req.append(Buf, static_cast<size_t>(N));
        if (HeaderEnd == std::string::npos)
        {
            HeaderEnd = Req.find("\r\n\r\n");
            if (HeaderEnd != std::string::npos)
            {
                const std::string Headers = Req.substr(0, HeaderEnd);
                size_t ClPos = Headers.find("Content-Length:");
                if (ClPos == std::string::npos) ClPos = Headers.find("content-length:");
                if (ClPos != std::string::npos)
                {
                    try { ContentLen = static_cast<size_t>(std::stoul(Headers.substr(ClPos + 15))); }
                    catch (...) { ContentLen = 0; }
                }
            }
        }
        if (HeaderEnd != std::string::npos && Req.size() >= HeaderEnd + 4 + ContentLen) break;
    }

    if (HeaderEnd == std::string::npos)
    {
        close(ClientFd);
        return;
    }

    const size_t LineEnd = Req.find("\r\n");
    const std::string RequestLine = Req.substr(0, LineEnd);
    std::istringstream LineSs(RequestLine);
    std::string Method, FullPath;
    LineSs >> Method >> FullPath;

    const size_t QPos = FullPath.find('?');
    const std::string Path = (QPos == std::string::npos) ? FullPath : FullPath.substr(0, QPos);
    const std::string Query = (QPos == std::string::npos) ? "" : FullPath.substr(QPos + 1);
    const std::string Body = Req.substr(HeaderEnd + 4, ContentLen);

    if (Method == "OPTIONS")
    {
        SendHttpResponse(ClientFd, 200, "text/plain", "");
    }
    else if (Method == "GET" && (Path == "/" || Path == "/index.html"))
    {
        const std::string Html = ReadTextFile(WebDir + "/index.html");
        SendHttpResponse(ClientFd, Html.empty() ? 404 : 200, "text/html; charset=utf-8", Html.empty() ? "Not found" : Html);
    }
    else if (Method == "GET" && Path == "/styles.css")
    {
        const std::string Css = ReadTextFile(WebDir + "/styles.css");
        SendHttpResponse(ClientFd, Css.empty() ? 404 : 200, "text/css; charset=utf-8", Css);
    }
    else if (Method == "GET" && Path == "/app.js")
    {
        const std::string Js = ReadTextFile(WebDir + "/app.js");
        SendHttpResponse(ClientFd, Js.empty() ? 404 : 200, "application/javascript; charset=utf-8", Js);
    }
    else if (Method == "GET" && Path == "/standalone-sim.js")
    {
        const std::string Js = ReadTextFile(WebDir + "/standalone-sim.js");
        SendHttpResponse(ClientFd, Js.empty() ? 404 : 200, "application/javascript; charset=utf-8", Js);
    }
    else if (Method == "GET" && Path == "/api/world")
    {
        SendHttpResponse(ClientFd, 200, "application/json", Ctx.BuildWorldJson());
    }
    else if (Method == "GET" && Path == "/api/mesh")
    {
        std::string Target = "player";
        if (Query.find("target=remote") != std::string::npos) Target = "remote";
        else if (Query.find("target=garage") != std::string::npos) Target = "garage";
        SendHttpResponse(ClientFd, 200, "application/json", Ctx.BuildMeshJson(Target));
    }
    else if (Method == "GET" && Path == "/api/state")
    {
        SendHttpResponse(ClientFd, 200, "application/json", Ctx.BuildStateJson());
    }
    else if (Method == "POST" && Path == "/api/input")
    {
        Ctx.ApplyInputJson(Body);
        SendHttpResponse(ClientFd, 200, "application/json", "{\"ok\":true}");
    }
    else if (Method == "POST" && Path == "/api/action")
    {
        SendHttpResponse(ClientFd, 200, "application/json", Ctx.ApplyActionJson(Body));
    }
    else
    {
        SendHttpResponse(ClientFd, 404, "text/plain", "404 Not Found");
    }

    close(ClientFd);
}

} // namespace

int main(int argc, char** argv)
{
    std::signal(SIGINT, HandleSig);
    std::signal(SIGTERM, HandleSig);

    int Port = 8080;
    std::string WebDir = "WebHost";
    for (int i = 1; i < argc; ++i)
    {
        const std::string Arg = argv[i];
        if (Arg == "--port" && i + 1 < argc) Port = std::stoi(argv[++i]);
        else if (Arg == "--webdir" && i + 1 < argc) WebDir = argv[++i];
    }

    FHostSimContext Ctx;
    Ctx.InitAll();

    // 60 Hz deterministic physics & AI thread
    std::thread SimThread([&]() {
        using Clock = std::chrono::steady_clock;
        auto Last = Clock::now();
        while (gRunning)
        {
            const auto Now = Clock::now();
            const float Dt = std::chrono::duration<float>(Now - Last).count();
            Last = Now;
            Ctx.Tick(Clamp(Dt, 0.001f, 0.05f));
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    });

    const int ServerFd = socket(AF_INET, SOCK_STREAM, 0);
    if (ServerFd < 0)
    {
        std::cerr << "Failed to create socket\n";
        gRunning = false;
        SimThread.join();
        return 1;
    }

    int Opt = 1;
    setsockopt(ServerFd, SOL_SOCKET, SO_REUSEADDR, &Opt, sizeof(Opt));

    sockaddr_in Addr{};
    Addr.sin_family = AF_INET;
    Addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    Addr.sin_port = htons(static_cast<uint16_t>(Port));

    if (bind(ServerFd, reinterpret_cast<sockaddr*>(&Addr), sizeof(Addr)) < 0)
    {
        std::cerr << "Failed to bind 127.0.0.1:" << Port << "\n";
        close(ServerFd);
        gRunning = false;
        SimThread.join();
        return 1;
    }

    if (listen(ServerFd, 64) < 0)
    {
        std::cerr << "Failed to listen on port " << Port << "\n";
        close(ServerFd);
        gRunning = false;
        SimThread.join();
        return 1;
    }

    std::cout << "Apex Vehicle Gameplay Server listening on http://127.0.0.1:" << Port << std::endl;

    while (gRunning)
    {
        fd_set ReadSet;
        FD_ZERO(&ReadSet);
        FD_SET(ServerFd, &ReadSet);
        timeval Tv{0, 200000};
        const int Ready = select(ServerFd + 1, &ReadSet, nullptr, nullptr, &Tv);
        if (Ready > 0 && FD_ISSET(ServerFd, &ReadSet))
        {
            const int ClientFd = accept(ServerFd, nullptr, nullptr);
            if (ClientFd >= 0)
            {
                HandleClient(ClientFd, Ctx, WebDir);
            }
        }
    }

    close(ServerFd);
    SimThread.join();
    return 0;
}
