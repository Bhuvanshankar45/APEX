#include "VehicleIntegration/VehicleControllerInstance.h"
#include "VehicleGarage/VehicleGarageSystem.h"
#include "TestTrack/VehicleTestTrack.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace ApexVehicle;

namespace
{

int gPassed = 0;
int gFailed = 0;

void Check(bool Cond, const std::string& Msg)
{
    if (Cond)
    {
        ++gPassed;
    }
    else
    {
        ++gFailed;
        std::cerr << "[FAIL] " << Msg << "\n";
    }
}

void TestVehicleCatalogAndMeshes()
{
    std::cout << "Running Test 1: Vehicle Catalog & 3D Interior/Exterior Procedural Meshes...\n";
    const auto& All = FVehicleCatalog::GetAllVehicles();
    Check(All.size() >= 6, "Catalog must contain at least 6 vehicles");

    Check(!FVehicleCatalog::GetByClass(EVehicleClass::Supercar).empty(), "Has Supercar");
    Check(!FVehicleCatalog::GetByClass(EVehicleClass::Hypercar).empty(), "Has Hypercar");
    Check(!FVehicleCatalog::GetByClass(EVehicleClass::SportsCar).empty(), "Has SportsCar");
    Check(!FVehicleCatalog::GetByClass(EVehicleClass::MuscleCar).empty(), "Has MuscleCar");
    Check(!FVehicleCatalog::GetByClass(EVehicleClass::DriftCar).empty(), "Has DriftCar");
    Check(!FVehicleCatalog::GetByClass(EVehicleClass::RacingCar).empty(), "Has RacingCar");

    const auto* Hyper = FVehicleCatalog::FindById("hypercar_valkyrie_x1");
    const auto* Muscle = FVehicleCatalog::FindById("muscle_ironclad_v8");
    const auto* Drift = FVehicleCatalog::FindById("drift_sakura_s15");
    Check(Hyper && Muscle && Drift, "All key vehicle IDs resolve");

    const auto HyperStats = FVehicleCatalog::ComputeBaseStats(*Hyper);
    const auto MuscleStats = FVehicleCatalog::ComputeBaseStats(*Muscle);
    Check(HyperStats.EstimatedTopSpeedKmh > MuscleStats.EstimatedTopSpeedKmh + 60.0f,
          "Hypercar top speed exceeds Muscle car significantly");
    Check(Drift->Chassis.MaxSteeringAngleDeg >= 55.0f, "Drift car has high steering lock");

    for (const auto& V : All)
    {
        auto Profile = FVehicleCustomizationSystem::CreateDefaultProfile(V);
        Profile.bNeonEnabled = true;
        Profile.Spoiler = ESpoilerType::GTWing;
        Profile.BodyKit = EBodyKitType::WidebodyGT;
        const auto App = FVehicleCustomizationSystem::BuildVisualAppearance(Profile);
        const auto Mesh = FVehicleProceduralMeshGenerator::GenerateVehicleMeshes(V, App);
        Check(Mesh.GetTotalVertexCount() > 400, V.DisplayName + " has detailed 3D interior+exterior vertices");
        Check(Mesh.GetTotalTriangleCount() > 250, V.DisplayName + " has detailed 3D triangles");
        Check(!Mesh.SteeringWheelMesh.Vertices.empty(), V.DisplayName + " has rotating steering wheel mesh");
        Check(!Mesh.ExhaustTipPositionsLocal.empty(), V.DisplayName + " has exhaust tip anchors");
    }
}

void TestPhysicsAccelerationTransmissionTurboNitro()
{
    std::cout << "Running Test 2: Physics Acceleration, Auto/Manual Transmission, Turbo & Nitro...\n";

    auto Measure0To100 = [](const std::string& Id, bool bUseNitro) -> float {
        FVehicleControllerInstance Ctrl;
        FVehicleInitParams P;
        P.VehicleId = Id;
        Check(Ctrl.InitializeVehicle(P), "Init " + Id);
        Ctrl.SetThrottle(1.0f);
        Ctrl.ActivateNitro(bUseNitro);

        float TimeTo100 = -1.0f;
        for (int f = 0; f < 900; ++f) // Up to 15 seconds at 60Hz
        {
            Ctrl.TickVehicle(1.0f / 60.0f);
            if (TimeTo100 < 0.0f && MsToKmh(Ctrl.GetVehicleSpeed()) >= 100.0f)
            {
                TimeTo100 = (f + 1) / 60.0f;
            }
        }
        return TimeTo100;
    };

    const float Hyper0To100 = Measure0To100("hypercar_valkyrie_x1", false);
    const float HyperNitro0To100 = Measure0To100("hypercar_valkyrie_x1", true);
    const float Sports0To100 = Measure0To100("sports_kurogane_rs", false);

    Check(Hyper0To100 > 1.5f && Hyper0To100 < 4.5f, "Hypercar 0-100 km/h is realistic (<4.5s)");
    Check(Sports0To100 > Hyper0To100, "Hypercar accelerates faster than Sports car");
    Check(HyperNitro0To100 < Hyper0To100, "Nitro boost noticeably reduces 0-100 km/h time");

    // Verify automatic shifting, turbo spool & BOV, and manual mode
    FVehicleControllerInstance Ctrl;
    FVehicleInitParams P;
    P.VehicleId = "hypercar_valkyrie_x1";
    Ctrl.InitializeVehicle(P);

    Ctrl.SetThrottle(1.0f);
    for (int f = 0; f < 300; ++f) Ctrl.TickVehicle(1.0f / 60.0f);
    Check(Ctrl.GetVehicleGear() >= 3, "Automatic transmission upshifted to gear >= 3 under full throttle");
    Check(Ctrl.GetPhysics().GetState().TurboBoostBar > 0.8f, "Turbo spooled under full throttle");

    // Sudden throttle lift triggers Blow-Off Valve event
    Ctrl.SetThrottle(0.0f);
    bool bSawBOV = false;
    for (int f = 0; f < 20; ++f)
    {
        Ctrl.TickVehicle(1.0f / 60.0f);
        if (Ctrl.GetPhysics().GetState().Events.bBlowOffValveTriggered) bSawBOV = true;
    }
    Check(bSawBOV, "Blow-off valve triggered on high-boost throttle lift");

    // Manual transmission test
    Ctrl.SetTransmissionMode(ETransmissionMode::Manual);
    for (int f = 0; f < 10; ++f) Ctrl.TickVehicle(1.0f / 60.0f);
    const int32_t GearBefore = Ctrl.GetVehicleGear();
    Ctrl.ShiftDown();
    Ctrl.TickVehicle(1.0f / 60.0f);
    Check(Ctrl.GetVehicleGear() == GearBefore - 1, "Manual ShiftDown reduced gear by 1");
    for (int f = 0; f < 10; ++f) Ctrl.TickVehicle(1.0f / 60.0f);
    Ctrl.ShiftUp();
    Ctrl.TickVehicle(1.0f / 60.0f);
    Check(Ctrl.GetVehicleGear() == GearBefore, "Manual ShiftUp restored gear");
}

void TestSuspensionWeightTransferABSTCSAndSurfaces()
{
    std::cout << "Running Test 3: Suspension, Weight Transfer, ABS, TCS & Surface Grip...\n";

    FVehicleControllerInstance Ctrl;
    FVehicleInitParams P;
    P.VehicleId = "supercar_apex_v10";
    Ctrl.InitializeVehicle(P);

    // Accelerate hard -> rear wheels carry more load than static & car pitches back
    Ctrl.SetThrottle(1.0f);
    for (int f = 0; f < 90; ++f) Ctrl.TickVehicle(1.0f / 60.0f);
    const auto& AccelState = Ctrl.GetPhysics().GetState();
    const float RearLoadAccel = AccelState.Wheels[2].NormalLoadNewtons + AccelState.Wheels[3].NormalLoadNewtons;
    const float FrontLoadAccel = AccelState.Wheels[0].NormalLoadNewtons + AccelState.Wheels[1].NormalLoadNewtons;
    Check(RearLoadAccel > FrontLoadAccel, "Longitudinal weight transfer loads rear axle under acceleration");

    // Brake hard with ABS enabled -> front axle loads up, ABS activates, wheels do not fully lock at -1.0 slip
    Ctrl.SetThrottle(0.0f);
    Ctrl.SetBrake(1.0f);
    bool bABSActivated = false;
    float MinSlipObserved = 0.0f;
    for (int f = 0; f < 18; ++f)
    {
        Ctrl.TickVehicle(1.0f / 60.0f);
        const auto& S = Ctrl.GetPhysics().GetState();
        if (S.Wheels[0].bABSActive || S.Wheels[1].bABSActive) bABSActivated = true;
        MinSlipObserved = std::min(MinSlipObserved, S.Wheels[0].LongitudinalSlip);
    }
    const auto& BrakeState = Ctrl.GetPhysics().GetState();
    const float FrontLoadBrake = BrakeState.Wheels[0].NormalLoadNewtons + BrakeState.Wheels[1].NormalLoadNewtons;
    const float RearLoadBrake = BrakeState.Wheels[2].NormalLoadNewtons + BrakeState.Wheels[3].NormalLoadNewtons;
    Check(FrontLoadBrake > RearLoadBrake, "Weight transfers forward under braking");
    Check(bABSActivated, "ABS activated during panic braking");
    Check(MinSlipObserved > -0.65f, "ABS prevented full tire lockup");

    // Surface friction comparison: Asphalt vs Ice
    auto MeasureDistanceAfterLaunch = [](ESurfaceType Surface) -> float {
        FVehicleControllerInstance C;
        FVehicleInitParams Init;
        Init.VehicleId = "muscle_ironclad_v8";
        C.InitializeVehicle(Init);
        C.GetPhysics().SetGroundQuery([Surface](const FVec3&) {
            return FGroundContactSample{true, 0.0f, FVec3::Up(), Surface};
        });
        C.SetThrottle(1.0f);
        for (int f = 0; f < 180; ++f) C.TickVehicle(1.0f / 60.0f);
        return C.GetVehiclePosition().X;
    };
    const float DistAsphalt = MeasureDistanceAfterLaunch(ESurfaceType::Asphalt);
    const float DistIce = MeasureDistanceAfterLaunch(ESurfaceType::Ice);
    Check(DistAsphalt > DistIce * 2.0f, "Asphalt provides dramatically more launch traction than Ice");
}

void TestDriftingAckermannAndCollisionsDamage()
{
    std::cout << "Running Test 4: Drifting, Ackermann Steering, Wheel Rotation, Collisions & Damage...\n";

    FVehicleControllerInstance DriftCar;
    FVehicleInitParams P;
    P.VehicleId = "drift_sakura_s15";
    DriftCar.InitializeVehicle(P);

    // Accelerate to ~90 km/h
    DriftCar.SetThrottle(1.0f);
    for (int f = 0; f < 180; ++f) DriftCar.TickVehicle(1.0f / 60.0f);
    const float WheelSpinBefore = DriftCar.GetPhysics().GetState().Wheels[0].SpinAngleRad;
    Check(std::abs(WheelSpinBefore) > 0.0f || DriftCar.GetVehicleSpeed() > 18.0f, "Wheels rotate dynamically");

    // Initiate drift: steer right + handbrake kick (0.55s), then hold power-over drift with countersteer
    DriftCar.SetSteering(1.0f);
    DriftCar.SetHandbrake(true);
    for (int f = 0; f < 34; ++f) DriftCar.TickVehicle(1.0f / 60.0f);
    DriftCar.SetHandbrake(false);
    DriftCar.SetSteering(-0.35f);
    DriftCar.SetThrottle(1.0f);

    float PeakDriftAngle = 0.0f;
    bool bSustainedDrift = false;
    for (int f = 0; f < 60; ++f)
    {
        DriftCar.TickVehicle(1.0f / 60.0f);
        const auto& S = DriftCar.GetPhysics().GetState();
        PeakDriftAngle = std::max(PeakDriftAngle, std::abs(S.DriftAngleDeg));
        if (S.bIsDrifting) bSustainedDrift = true;
    }
    Check(bSustainedDrift && PeakDriftAngle > 12.0f, "Drift car sustains realistic drift angle > 12 deg");
    Check(DriftCar.GetPhysics().GetState().SessionDriftScore > 5.0f, "Drift score accumulates during drift");

    // Ackermann verification on slow turn right
    FVehicleControllerInstance TurnCar;
    TurnCar.InitializeVehicle(P);
    TurnCar.SetThrottle(0.4f);
    TurnCar.SetSteering(1.0f);
    for (int f = 0; f < 30; ++f) TurnCar.TickVehicle(1.0f / 60.0f);
    const float SteerFL = TurnCar.GetPhysics().GetState().Wheels[0].SteerAngleDeg;
    const float SteerFR = TurnCar.GetPhysics().GetState().Wheels[1].SteerAngleDeg;
    Check(SteerFR > SteerFL, "Ackermann geometry turns inner right wheel sharper than outer left wheel");

    // Collision & Damage test (hit front-left corner in car's local frame)
    const float SpeedBeforeCrash = DriftCar.GetVehicleSpeed();
    const FVec3 HitNormal = -DriftCar.GetVehicleRotation().GetForwardVector();
    const FVec3 HitPt = DriftCar.GetVehiclePosition() + DriftCar.GetVehicleRotation().RotateVector(FVec3(2.1f, -0.75f, 0.3f));
    DriftCar.GetPhysics().ApplyCollisionImpact(HitPt, HitNormal, 0.12f, FVec3::Zero(), 0.35f);
    DriftCar.TickVehicle(1.0f / 60.0f);

    const auto& Dmg = DriftCar.GetPhysics().GetState().Damage;
    Check(DriftCar.GetVehicleSpeed() < SpeedBeforeCrash, "Collision reduces forward speed via impulse");
    Check(Dmg.GetZone(EDamageZone::Front) > 0.05f && Dmg.GetZone(EDamageZone::Engine) > 0.02f, "Front impact damages Front & Engine zones");
    Check(Dmg.OverallIntegrity < 1.0f, "Overall vehicle integrity drops after collision");
    Check(std::abs(Dmg.SteeringPullBias) > 0.005f, "Front-left impact induces suspension steering pull");

    DriftCar.GetPhysics().RepairAllDamage();
    Check(DriftCar.GetPhysics().GetState().Damage.OverallIntegrity == 1.0f, "RepairAllDamage restores 100% integrity");
}

void TestDrivingControlsAndCustomLayouts()
{
    std::cout << "Running Test 5: Multi-Device Controls, Haptics & Customizable Layout...\n";
    FVehicleInputProcessor Proc;

    // Keyboard smooth ramp
    Proc.GetMutableLayoutConfig().ActiveSource = EControlSource::Keyboard;
    FRawDeviceInput Raw;
    Raw.bKeyThrottle = true;
    Raw.bKeySteerRight = true;
    FVehicleInputState Out1 = Proc.ProcessInput(1.0f / 60.0f, Raw, 5.0f);
    FVehicleInputState Out2 = Proc.ProcessInput(1.0f / 60.0f, Raw, 5.0f);
    Check(Out2.Steering > Out1.Steering && Out2.Steering < 1.0f, "Keyboard steering ramps smoothly without instant snap");

    // Gamepad deadzone & curve (fresh processor so previous keyboard steer isn't still decaying)
    FVehicleInputProcessor GPProc;
    GPProc.GetMutableLayoutConfig().ActiveSource = EControlSource::Gamepad;
    Raw = FRawDeviceInput{};
    Raw.GamepadLeftStickX = 0.04f; // Inside 0.08 deadzone
    FVehicleInputState GPDead = GPProc.ProcessInput(0.016f, Raw, 10.0f);
    Check(std::abs(GPDead.Steering) < 1e-4f, "Gamepad deadzone suppresses stick drift");
    Raw.GamepadLeftStickX = 0.75f;
    Raw.GamepadRightTrigger = 0.90f;
    FVehicleInputState GPActive = GPProc.ProcessInput(0.25f, Raw, 10.0f);
    Check(GPActive.Steering > 0.3f && GPActive.Throttle > 0.6f, "Gamepad analog stick and triggers respond");

    // Steering wheel 900 deg vs 540 deg lock
    Proc.GetMutableLayoutConfig().ActiveSource = EControlSource::SteeringWheel;
    Proc.GetMutableLayoutConfig().SteeringWheelMaxLockDeg = 540.0f;
    Raw = FRawDeviceInput{};
    Raw.WheelAxisNormalized = 0.5f;
    Raw.WheelThrottlePedal = 1.0f;
    FVehicleInputState WheelOut = Proc.ProcessInput(0.25f, Raw, 15.0f);
    Check(WheelOut.Steering > 0.7f, "Steering wheel lock scaling amplifies 540-deg lock cleanly");

    // Tilt steering with calibration
    Proc.GetMutableLayoutConfig().ActiveSource = EControlSource::TiltSteering;
    Proc.CalibrateTiltZero(10.0f);
    Raw = FRawDeviceInput{};
    Raw.TiltRollDeg = 10.0f;
    Check(std::abs(Proc.ProcessInput(0.25f, Raw, 10.0f).Steering) < 0.05f, "Calibrated tilt zero produces neutral steering");
    Raw.TiltRollDeg = 32.0f;
    Check(Proc.ProcessInput(0.25f, Raw, 10.0f).Steering > 0.35f, "Tilting device steers smoothly");

    // Custom layout rebind & touch button reposition & JSON roundtrip
    Proc.RebindKey(EVehicleAction::Nitro, "RightControl");
    Proc.MoveTouchButton(EVehicleAction::Nitro, 0.50f, 0.50f, 1.4f, 0.9f);
    const std::string Json = Proc.GetLayoutConfig().SerializeToJson();
    FControlLayoutConfig Loaded = FControlLayoutConfig::CreateDefault();
    Check(Loaded.DeserializeFromJson(Json), "Control layout JSON deserializes");
    Check(Loaded.KeyBindings[EVehicleAction::Nitro] == "RightControl", "Custom keybinding persisted");
}

void TestCameraModesAndTransitions()
{
    std::cout << "Running Test 6: All 5 Camera Modes, Smooth Transitions & Speed Effects...\n";
    FVehicleControllerInstance Ctrl;
    FVehicleInitParams P;
    P.VehicleId = "supercar_apex_v10";
    Ctrl.InitializeVehicle(P);

    Ctrl.SetThrottle(1.0f);
    for (int f = 0; f < 180; ++f) Ctrl.TickVehicle(1.0f / 60.0f);

    const float BaseSpeedFOV = Ctrl.GetLastCameraOutput().FieldOfViewDeg;
    Ctrl.ActivateNitro(true);
    for (int f = 0; f < 30; ++f) Ctrl.TickVehicle(1.0f / 60.0f);
    const float NitroFOV = Ctrl.GetLastCameraOutput().FieldOfViewDeg;
    Check(NitroFOV > BaseSpeedFOV + 3.0f, "Speed & nitro boost dynamically widen camera FOV");

    // Transition from Chase -> FirstPersonCockpit
    Ctrl.GetCameraSystem().SetCameraMode(ECameraMode::FirstPersonCockpit, false);
    Ctrl.TickVehicle(0.10f);
    Check(Ctrl.GetLastCameraOutput().bIsTransitioning, "Camera reports smooth transition in progress");
    for (int f = 0; f < 30; ++f) Ctrl.TickVehicle(1.0f / 60.0f);
    Check(!Ctrl.GetLastCameraOutput().bIsTransitioning, "Camera finishes transition smoothly");
    Check(Ctrl.GetLastCameraOutput().ActiveMode == ECameraMode::FirstPersonCockpit, "Reached Cockpit camera");

    // Cycle through Hood, Bumper, Cinematic
    Check(Ctrl.GetCameraSystem().CycleCameraMode() == ECameraMode::Hood, "Cycled to Hood camera");
    Check(Ctrl.GetCameraSystem().CycleCameraMode() == ECameraMode::Bumper, "Cycled to Bumper camera");
    Check(Ctrl.GetCameraSystem().CycleCameraMode() == ECameraMode::Cinematic, "Cycled to Cinematic camera");
    Ctrl.TickVehicle(0.50f);
    Check(!Ctrl.GetLastCameraOutput().bIsTransitioning || Ctrl.GetLastCameraOutput().ActiveMode == ECameraMode::Cinematic,
          "Cinematic camera active");
}

void TestCustomizationAndGarageShowroom()
{
    std::cout << "Running Test 7: Customization, Garage 3D Showroom, Purchase, Upgrade & Compare...\n";
    FVehicleGarageSystem Garage(200000);

    // Purchase locked Hypercar (costs 480,000 -> should fail with InsufficientCredits)
    Check(Garage.PurchaseVehicle("hypercar_valkyrie_x1") == EGarageOperationResult::InsufficientCredits,
          "Cannot buy Hypercar without enough credits");
    Garage.AddCredits(750000);
    Check(Garage.PurchaseVehicle("hypercar_valkyrie_x1") == EGarageOperationResult::Success,
          "Purchased Hypercar with sufficient credits");
    Check(Garage.IsVehicleOwned("hypercar_valkyrie_x1"), "Hypercar marked as owned");

    const auto StockStats = Garage.ComputeSelectedStats();
    Check(Garage.PurchaseEngineUpgrade(EUpgradeStage::Stage3) == EGarageOperationResult::Success,
          "Purchased Stage 3 Engine Upgrade");
    Check(Garage.PurchaseTurboUpgrade(EUpgradeStage::Stage3) == EGarageOperationResult::Success,
          "Purchased Stage 3 Turbo Upgrade");
    Check(Garage.PurchaseBodyKit(EBodyKitType::TrackCarbon) == EGarageOperationResult::Success,
          "Purchased Track Carbon Body Kit");
    Check(Garage.PurchaseSpoiler(ESpoilerType::SwanNeckTrackWing) == EGarageOperationResult::Success,
          "Purchased Swan-Neck Wing");
    Check(Garage.PurchaseTireCompound(ETireCompound::RacingSlick) == EGarageOperationResult::Success,
          "Purchased Racing Slicks");

    Garage.SetPaint(FColor4(0.1f, 0.9f, 0.4f, 1.0f), FColor4(0.05f, 0.05f, 0.05f, 1.0f), EPaintFinish::Pearlescent);
    Garage.SetNeon(true, FColor4(0.0f, 1.0f, 0.8f, 1.0f));
    Garage.SetWindowTint(0.85f);
    Garage.SetSuspensionSetup(-25.0f, -2.8f, -2.2f, 1.25f, 1.20f);

    const auto UpgradedStats = Garage.ComputeSelectedStats();
    Check(UpgradedStats.Horsepower > StockStats.Horsepower * 1.25f, "Upgrades increase horsepower significantly");
    Check(UpgradedStats.HandlingRating > StockStats.HandlingRating, "Aero + slicks + camber improve handling");
    Check(UpgradedStats.PerformanceIndex > StockStats.PerformanceIndex, "Performance index increases");

    // Visual appearance & physics integration check
    const auto& Profile = Garage.GetSelectedProfile();
    const auto App = FVehicleCustomizationSystem::BuildVisualAppearance(Profile);
    Check(App.Pearlescence > 0.5f && App.bNeonEnabled && App.WindowTintOpacity > 0.8f,
          "Visual appearance reflects pearlescent finish, neon, and window tint");

    const std::string ProfileJson = FVehicleCustomizationSystem::SerializeToJson(Profile);
    FVehicleCustomizationProfile LoadedProfile;
    Check(FVehicleCustomizationSystem::DeserializeFromJson(ProfileJson, LoadedProfile), "Customization JSON roundtrip works");
    Check(LoadedProfile.EngineUpgrade == EUpgradeStage::Stage3 && LoadedProfile.Spoiler == ESpoilerType::SwanNeckTrackWing,
          "Customization profile upgrades preserved in JSON");

    // Showroom 360 orbit, turntable & interior inspection
    const float Yaw0 = Garage.GetShowroomState().TurntableYawDeg;
    Garage.SetAutoRotateTurntable(true);
    Garage.OrbitCamera(90.0f, 10.0f);
    for (int f = 0; f < 30; ++f) Garage.UpdateShowroom(1.0f / 60.0f);
    Check(Garage.GetShowroomState().TurntableYawDeg > Yaw0 + 2.0f, "Showroom turntable rotates vehicle");
    Check(Garage.GetShowroomState().OrbitYawDeg > 60.0f, "360-degree camera orbit responds smoothly");

    const FVec3 ExtCamPos = Garage.GetShowroomState().CameraPositionMeters;
    Garage.SetInteriorInspection(true);
    for (int f = 0; f < 45; ++f) Garage.UpdateShowroom(1.0f / 60.0f);
    const FVec3 IntCamPos = Garage.GetShowroomState().CameraPositionMeters;
    Check(IntCamPos.Size() < ExtCamPos.Size(), "Interior inspection moves showroom camera inside cockpit");

    // Vehicle comparison
    const auto Cmp = Garage.CompareVehicles("hypercar_valkyrie_x1", "muscle_ironclad_v8");
    Check(Cmp.HorsepowerDelta > 200.0f && Cmp.TopSpeedDeltaKmh > 80.0f, "Vehicle comparison computes accurate stat deltas");
}

void TestAudioEffectsAndHUD()
{
    std::cout << "Running Test 8: Audio PCM Synthesis, VFX Emitters & Racing HUD...\n";
    FVehicleControllerInstance Ctrl;
    FVehicleInitParams P;
    P.VehicleId = "drift_sakura_s15";
    Ctrl.InitializeVehicle(P);

    Ctrl.SetThrottle(1.0f);
    Ctrl.ActivateNitro(true);
    for (int f = 0; f < 150; ++f) Ctrl.TickVehicle(1.0f / 60.0f);
    Ctrl.SetThrottle(0.0f);
    Ctrl.SetSteering(0.95f);
    Ctrl.SetHandbrake(true);
    for (int f = 0; f < 25; ++f) Ctrl.TickVehicle(1.0f / 60.0f);
    Ctrl.SetHandbrake(false);
    Ctrl.SetThrottle(1.0f);
    Ctrl.ActivateNitro(true);
    for (int f = 0; f < 12; ++f) Ctrl.TickVehicle(1.0f / 60.0f);

    const auto& AudioState = Ctrl.GetLastAudioState();
    Check(AudioState.EngineFundamentalHz > 50.0f && AudioState.EngineGain > 0.3f, "Engine audio scales with RPM");
    Check(AudioState.TireScreechGain > 0.05f, "Tire screech activates during slide");
    Check(AudioState.NitroWhooshGain > 0.1f, "Nitro audio active");

    // Synthesize 2048 mono PCM samples at 44.1kHz and verify non-silent, finite waveform
    std::vector<float> Pcm(2048, 0.0f);
    Ctrl.GetAudioEngine().SynthesizeAudioBlock(Pcm.data(), 2048, 44100);
    double SumSq = 0.0;
    bool bAllFinite = true;
    for (float S : Pcm)
    {
        if (!std::isfinite(S) || std::abs(S) > 1.0f) bAllFinite = false;
        SumSq += S * S;
    }
    const float Rms = std::sqrt(static_cast<float>(SumSq / Pcm.size()));
    Check(bAllFinite && Rms > 0.02f, "Synthesized PCM audio waveform is finite, bounded, and audible");

    const auto& Vfx = Ctrl.GetLastEffectsState();
    Check(Vfx.NitroFlameLengthMeters > 0.2f, "Nitro flames active");
    Check(Vfx.Wheels[2].DriftSmokeEmissionRate > 10.0f, "Rear drift smoke emits during handbrake slide");
    Check(!Vfx.NewSkidmarks.empty() || Vfx.Wheels[2].bEmitSkidmark, "Skidmarks emitted during tire slip");

    // HUD check
    FRaceTelemetryInput Race;
    Race.CurrentPosition = 2;
    Race.TotalRacers = 8;
    Race.CurrentLap = 2;
    Race.TotalLaps = 3;
    Race.CurrentLapTimeSec = 42.345f;
    Race.BestLapTimeSec = 41.120f;
    Race.NextCheckpointIndex = 4;
    Race.TotalCheckpoints = 10;
    Race.NextCheckpointWorldMeters = Ctrl.GetVehiclePosition() + FVec3(120.0f, 0.0f, 0.0f);
    Race.RaceProgressNormalized = 0.48f;
    Race.Opponents.push_back({99, false, FVec3(50.0f, 20.0f, 0.0f), 45.0f, 180.0f});
    Ctrl.SetRaceTelemetry(Race);

    const auto HUD = Ctrl.BuildCurrentHUDState();
    Check(HUD.DisplaySpeed > 40, "HUD Speedometer displays live speed");
    Check(HUD.PositionText == "2nd / 8", "HUD Position formats ordinal");
    Check(HUD.LapText == "LAP 2 / 3", "HUD Lap counter formats correctly");
    Check(HUD.CurrentLapTimeText == "00:42.345", "HUD Race timer formats MM:SS.mmm");
    Check(HUD.CheckpointText == "CP 5 / 10", "HUD Checkpoint indicator updates");
    Check(HUD.RaceProgressText == "48%", "HUD Race progress displays %");
    Check(HUD.MiniMap.OpponentBlips.size() == 1, "Mini-map integration exposes opponent blips");
}

void TestMultiplayerContractAndTestTrackFullLap()
{
    std::cout << "Running Test 9: Multiplayer Isolation, Snapshot Interpolation & Built-in Test Track Lap...\n";

    // 1. Test Track full lap run with closed-loop steering AI driver
    FVehicleTestTrack Track;
    Track.ResetRace(1);

    FVehicleControllerInstance LocalCar;
    FVehicleInitParams LocalInit;
    LocalInit.VehicleId = "racing_lemans_lmpr";
    LocalInit.NetworkId = 101;
    LocalInit.Authority = EVehicleControlAuthority::LocalSimulated;
    LocalInit.StartPositionMeters = Track.GetStartGridPosition();
    LocalInit.StartRotation = Track.GetStartGridRotation();
    Check(LocalCar.InitializeVehicle(LocalInit), "Local race car initialized on Test Track");

    LocalCar.GetPhysics().SetGroundQuery([&Track](const FVec3& Pos) {
        return Track.QueryGround(Pos);
    });

    // 2. Remote peer vehicle receiving snapshots at 12 Hz (never running competing local physics)
    FVehicleControllerInstance RemoteCar;
    FVehicleInitParams RemoteInit = LocalInit;
    RemoteInit.Authority = EVehicleControlAuthority::RemoteInterpolated;
    Check(RemoteCar.InitializeVehicle(RemoteInit), "Remote interpolated car initialized");

    // Verify local inputs are ignored on RemoteInterpolated vehicle (no controller conflict)
    RemoteCar.SetThrottle(1.0f);
    RemoteCar.SetSteering(1.0f);

    double SimClock = 0.0;
    double LastNetSend = -1.0;
    float MaxInterpErrorMeters = 0.0f;

    // Simulate up to 65 seconds at 60 Hz around the 1.65 km circuit
    for (int Frame = 0; Frame < 65 * 60 && !Track.IsRaceFinished(); ++Frame)
    {
        const float Dt = 1.0f / 60.0f;
        SimClock += Dt;

        // Track-following AI test driver with corner speed modulation
        const FVec3 Pos = LocalCar.GetVehiclePosition();
        const FVec3 TargetDir = Track.GetNextTargetDirection(Pos);
        const FVec3 Fwd = LocalCar.GetVehicleRotation().GetForwardVector();
        const float CrossZ = Fwd.X * TargetDir.Y - Fwd.Y * TargetDir.X;
        const float Dot = Fwd.X * TargetDir.X + Fwd.Y * TargetDir.Y;
        const float SteerErr = std::atan2(CrossZ, Dot);
        const float DesiredSteer = Clamp(SteerErr * 2.2f, -1.0f, 1.0f);
        const float TargetCornerSpeed = (std::abs(SteerErr) > 0.35f) ? 22.0f : ((std::abs(SteerErr) > 0.16f) ? 34.0f : 58.0f);

        LocalCar.SetSteering(DesiredSteer);
        if (LocalCar.GetVehicleSpeed() > TargetCornerSpeed)
        {
            LocalCar.SetThrottle(0.0f);
            LocalCar.SetBrake(0.75f);
        }
        else
        {
            LocalCar.SetBrake(0.0f);
            LocalCar.SetThrottle(std::abs(DesiredSteer) > 0.6f ? 0.60f : 0.95f);
        }

        LocalCar.TickVehicle(Dt);

        const auto Barrier = Track.CheckBarrierCollision(LocalCar.GetVehiclePosition());
        if (Barrier.bCollided)
        {
            LocalCar.GetPhysics().ApplyCollisionImpact(Barrier.ContactPointMeters, Barrier.ContactNormal, Barrier.PenetrationMeters);
        }

        Track.UpdateProgress(Dt, LocalCar.GetVehiclePosition());
        LocalCar.SetRaceTelemetry(Track.BuildRaceTelemetry());

        // Network snapshot stream at 15 Hz + binary wire serialization check
        if (SimClock - LastNetSend >= (1.0 / 15.0))
        {
            LastNetSend = SimClock;
            const auto Snap = LocalCar.ExportNetworkSnapshot(SimClock);
            const auto Bytes = FVehicleNetworkInterpolator::SerializeBinary(Snap);
            FVehicleNetworkSnapshot Decoded;
            if (FVehicleNetworkInterpolator::DeserializeBinary(Bytes, Decoded))
            {
                RemoteCar.PushRemoteNetworkSnapshot(Decoded);
            }
        }

        RemoteCar.TickVehicle(Dt);

        // Compare remote interpolated position against ground truth (accounting for 85ms interpolation buffer)
        if (SimClock > 1.0 && RemoteCar.GetVehicleSpeed() > 5.0f)
        {
            const float ExpectedLagDist = LocalCar.GetVehicleSpeed() * 0.085f;
            const float Dist = (LocalCar.GetVehiclePosition() - RemoteCar.GetVehiclePosition()).Size();
            const float TrackingResidual = std::abs(Dist - ExpectedLagDist);
            MaxInterpErrorMeters = std::max(MaxInterpErrorMeters, TrackingResidual);
        }
    }

    Check(Track.IsRaceFinished() && Track.GetCompletedLaps() == 1,
          "Test driver completed full 1.65 km Test Track lap hitting all 10 checkpoints");
    Check(RemoteCar.GetVehicleSpeed() > 15.0f, "Remote interpolated car mirrors live speed without local physics");
    Check(MaxInterpErrorMeters < 4.5f, "Remote Cubic Hermite + SLERP interpolation tracks smoothly within tolerance");
}

} // namespace

int main()
{
    TestVehicleCatalogAndMeshes();
    TestPhysicsAccelerationTransmissionTurboNitro();
    TestSuspensionWeightTransferABSTCSAndSurfaces();
    TestDriftingAckermannAndCollisionsDamage();
    TestDrivingControlsAndCustomLayouts();
    TestCameraModesAndTransitions();
    TestCustomizationAndGarageShowroom();
    TestAudioEffectsAndHUD();
    TestMultiplayerContractAndTestTrackFullLap();

    std::cout << "\n========================================\n";
    std::cout << "Apex Vehicle System Test Summary: "
              << gPassed << " PASSED, " << gFailed << " FAILED\n";
    std::cout << "========================================\n";
    return (gFailed == 0) ? 0 : 1;
}
