#include "VehicleCatalog.h"

namespace ApexVehicle
{

namespace
{

FVehicleDefinition MakeApexV10GT()
{
    FVehicleDefinition V;
    V.Id = "supercar_apex_v10";
    V.DisplayName = "Apex V10 GT";
    V.Manufacturer = "Apex Motors";
    V.Description = "Mid-engine naturally aspirated V10 supercar with razor-sharp turn-in and balanced aero.";
    V.VehicleClass = EVehicleClass::Supercar;
    V.Drivetrain = EDrivetrainType::RWD;
    V.PurchasePriceCredits = 185000;
    V.bUnlockedByDefault = true;

    V.Chassis.MassKg = 1420.0f;
    V.Chassis.LengthMeters = 4.54f;
    V.Chassis.WidthMeters = 1.96f;
    V.Chassis.HeightMeters = 1.19f;
    V.Chassis.WheelbaseMeters = 2.67f;
    V.Chassis.TrackWidthMeters = 1.66f;
    V.Chassis.CoMHeightMeters = 0.42f;
    V.Chassis.FrontWeightBias = 0.44f;
    V.Chassis.DragCoefficient = 0.30f;
    V.Chassis.FrontalAreaSqM = 2.04f;
    V.Chassis.DownforceCoefficient = 0.58f;
    V.Chassis.MaxSteeringAngleDeg = 34.0f;

    V.Engine.TorqueCurve = {
        {1000.0f, 340.0f}, {2000.0f, 430.0f}, {3500.0f, 515.0f},
        {5000.0f, 565.0f}, {6500.0f, 600.0f}, {7800.0f, 585.0f}, {8600.0f, 510.0f}
    };
    V.Engine.IdleRPM = 950.0f;
    V.Engine.PeakPowerRPM = 8000.0f;
    V.Engine.RedlineRPM = 8500.0f;
    V.Engine.RevLimiterRPM = 8750.0f;
    V.Engine.EngineInertia = 0.22f;
    V.Engine.CylinderCount = 10;

    V.Transmission.ForwardGearRatios = {3.35f, 2.28f, 1.66f, 1.28f, 1.03f, 0.85f, 0.72f};
    V.Transmission.FinalDriveRatio = 3.85f;
    V.Transmission.ShiftTimeSec = 0.09f;
    V.Transmission.DifferentialLock = 0.48f;

    V.Turbo.bEquipped = false;
    V.Nitro.CapacityUnits = 100.0f;
    V.Nitro.PowerMultiplier = 1.32f;

    V.Suspension.FrontSpringStiffness = 66000.0f;
    V.Suspension.RearSpringStiffness = 68000.0f;
    V.Suspension.RestLengthMeters = 0.21f;
    V.Suspension.MaxTravelMeters = 0.12f;

    V.Tires.RadiusMeters = 0.34f;
    V.Tires.WidthMeters = 0.305f;
    V.Tires.PeakGripMu = 1.24f;
    V.Tires.DriftGripRetention = 0.74f;

    V.Brakes.MaxBrakeTorqueNm = 4900.0f;
    V.Brakes.FrontBrakeBias = 0.65f;

    V.Visuals.DefaultPaint = FColor4(0.88f, 0.12f, 0.10f, 1.0f);
    V.Visuals.NoseSlope = 0.42f;
    V.Audio.BasePitchHz = 48.0f;
    V.Audio.IntakeSnarlGain = 0.88f;
    return V;
}

FVehicleDefinition MakeValkyrieX1()
{
    FVehicleDefinition V;
    V.Id = "hypercar_valkyrie_x1";
    V.DisplayName = "Valkyrie X1";
    V.Manufacturer = "Nordic Hyperworks";
    V.Description = "AWD twin-turbo V12 hypercar delivering blistering 400+ km/h velocity and active downforce.";
    V.VehicleClass = EVehicleClass::Hypercar;
    V.Drivetrain = EDrivetrainType::AWD;
    V.PurchasePriceCredits = 480000;
    V.bUnlockedByDefault = false;

    V.Chassis.MassKg = 1280.0f;
    V.Chassis.LengthMeters = 4.68f;
    V.Chassis.WidthMeters = 2.02f;
    V.Chassis.HeightMeters = 1.12f;
    V.Chassis.WheelbaseMeters = 2.74f;
    V.Chassis.TrackWidthMeters = 1.72f;
    V.Chassis.CoMHeightMeters = 0.37f;
    V.Chassis.FrontWeightBias = 0.45f;
    V.Chassis.DragCoefficient = 0.27f;
    V.Chassis.FrontalAreaSqM = 1.96f;
    V.Chassis.DownforceCoefficient = 1.05f;
    V.Chassis.MaxSteeringAngleDeg = 32.0f;

    V.Engine.TorqueCurve = {
        {1000.0f, 450.0f}, {2500.0f, 680.0f}, {4000.0f, 840.0f},
        {5500.0f, 920.0f}, {7000.0f, 900.0f}, {8200.0f, 840.0f}, {9000.0f, 760.0f}
    };
    V.Engine.IdleRPM = 1000.0f;
    V.Engine.PeakPowerRPM = 8400.0f;
    V.Engine.RedlineRPM = 8900.0f;
    V.Engine.RevLimiterRPM = 9150.0f;
    V.Engine.EngineInertia = 0.20f;
    V.Engine.CylinderCount = 12;

    V.Transmission.ForwardGearRatios = {3.25f, 2.24f, 1.68f, 1.32f, 1.06f, 0.88f, 0.74f, 0.62f};
    V.Transmission.FinalDriveRatio = 3.55f;
    V.Transmission.ShiftTimeSec = 0.06f;
    V.Transmission.DifferentialLock = 0.55f;

    V.Turbo.bEquipped = true;
    V.Turbo.MaxBoostBar = 1.65f;
    V.Turbo.SpoolRatePerSec = 3.1f;
    V.Turbo.MinSpoolRPM = 2200.0f;
    V.Turbo.BoostTorqueScale = 0.34f;

    V.Nitro.CapacityUnits = 120.0f;
    V.Nitro.PowerMultiplier = 1.40f;
    V.Nitro.DirectThrustNewtons = 2800.0f;

    V.Suspension.FrontSpringStiffness = 78000.0f;
    V.Suspension.RearSpringStiffness = 82000.0f;
    V.Suspension.RestLengthMeters = 0.19f;
    V.Suspension.MaxTravelMeters = 0.10f;

    V.Tires.RadiusMeters = 0.35f;
    V.Tires.WidthMeters = 0.335f;
    V.Tires.PeakGripMu = 1.36f;
    V.Tires.DriftGripRetention = 0.78f;

    V.Brakes.MaxBrakeTorqueNm = 6200.0f;
    V.Brakes.FrontBrakeBias = 0.66f;

    V.Visuals.DefaultPaint = FColor4(0.10f, 0.55f, 0.95f, 1.0f);
    V.Visuals.DefaultFinish = EPaintFinish::Pearlescent;
    V.Visuals.NoseSlope = 0.48f;
    V.Audio.BasePitchHz = 54.0f;
    V.Audio.TurboWhineGain = 0.72f;
    return V;
}

FVehicleDefinition MakeKuroganeRS()
{
    FVehicleDefinition V;
    V.Id = "sports_kurogane_rs";
    V.DisplayName = "Kurogane RS";
    V.Manufacturer = "Kurogane Dynamics";
    V.Description = "Agile lightweight sports coupe with communicative chassis balance and crisp 6-speed manual.";
    V.VehicleClass = EVehicleClass::SportsCar;
    V.Drivetrain = EDrivetrainType::RWD;
    V.PurchasePriceCredits = 82000;
    V.bUnlockedByDefault = true;

    V.Chassis.MassKg = 1310.0f;
    V.Chassis.LengthMeters = 4.38f;
    V.Chassis.WidthMeters = 1.84f;
    V.Chassis.HeightMeters = 1.27f;
    V.Chassis.WheelbaseMeters = 2.57f;
    V.Chassis.TrackWidthMeters = 1.58f;
    V.Chassis.CoMHeightMeters = 0.44f;
    V.Chassis.FrontWeightBias = 0.51f;
    V.Chassis.DragCoefficient = 0.31f;
    V.Chassis.FrontalAreaSqM = 2.08f;
    V.Chassis.DownforceCoefficient = 0.30f;
    V.Chassis.MaxSteeringAngleDeg = 37.0f;

    V.Engine.TorqueCurve = {
        {1000.0f, 240.0f}, {2500.0f, 345.0f}, {4500.0f, 430.0f},
        {6000.0f, 465.0f}, {7200.0f, 455.0f}, {8000.0f, 415.0f}
    };
    V.Engine.IdleRPM = 850.0f;
    V.Engine.PeakPowerRPM = 7400.0f;
    V.Engine.RedlineRPM = 7900.0f;
    V.Engine.RevLimiterRPM = 8150.0f;
    V.Engine.CylinderCount = 6;

    V.Transmission.ForwardGearRatios = {3.55f, 2.32f, 1.65f, 1.24f, 0.98f, 0.78f};
    V.Transmission.FinalDriveRatio = 4.10f;
    V.Transmission.ShiftTimeSec = 0.14f;
    V.Transmission.DifferentialLock = 0.38f;

    V.Turbo.bEquipped = false;
    V.Nitro.CapacityUnits = 100.0f;
    V.Nitro.PowerMultiplier = 1.30f;

    V.Suspension.FrontSpringStiffness = 52000.0f;
    V.Suspension.RearSpringStiffness = 49000.0f;
    V.Suspension.RestLengthMeters = 0.24f;
    V.Suspension.MaxTravelMeters = 0.14f;

    V.Tires.RadiusMeters = 0.325f;
    V.Tires.WidthMeters = 0.265f;
    V.Tires.PeakGripMu = 1.15f;

    V.Brakes.MaxBrakeTorqueNm = 4000.0f;
    V.Brakes.FrontBrakeBias = 0.63f;

    V.Visuals.DefaultPaint = FColor4(0.95f, 0.78f, 0.12f, 1.0f);
    V.Visuals.CabinHeightScale = 1.05f;
    V.Audio.BasePitchHz = 40.0f;
    return V;
}

FVehicleDefinition MakeIroncladV8()
{
    FVehicleDefinition V;
    V.Id = "muscle_ironclad_v8";
    V.DisplayName = "Ironclad V8 Hellcat";
    V.Manufacturer = "Ironclad Detroit";
    V.Description = "Brutal supercharged V8 muscle coupe with thunderous low-end torque and dramatic tail-out launches.";
    V.VehicleClass = EVehicleClass::MuscleCar;
    V.Drivetrain = EDrivetrainType::RWD;
    V.PurchasePriceCredits = 95000;
    V.bUnlockedByDefault = true;

    V.Chassis.MassKg = 1860.0f;
    V.Chassis.LengthMeters = 4.88f;
    V.Chassis.WidthMeters = 1.98f;
    V.Chassis.HeightMeters = 1.36f;
    V.Chassis.WheelbaseMeters = 2.94f;
    V.Chassis.TrackWidthMeters = 1.67f;
    V.Chassis.CoMHeightMeters = 0.51f;
    V.Chassis.FrontWeightBias = 0.55f;
    V.Chassis.DragCoefficient = 0.36f;
    V.Chassis.FrontalAreaSqM = 2.38f;
    V.Chassis.DownforceCoefficient = 0.22f;
    V.Chassis.MaxSteeringAngleDeg = 35.0f;

    V.Engine.TorqueCurve = {
        {1000.0f, 620.0f}, {2000.0f, 790.0f}, {3500.0f, 880.0f},
        {4800.0f, 920.0f}, {6000.0f, 860.0f}, {6700.0f, 750.0f}
    };
    V.Engine.IdleRPM = 750.0f;
    V.Engine.PeakPowerRPM = 6200.0f;
    V.Engine.RedlineRPM = 6500.0f;
    V.Engine.RevLimiterRPM = 6750.0f;
    V.Engine.EngineInertia = 0.34f;
    V.Engine.CylinderCount = 8;

    V.Transmission.ForwardGearRatios = {3.75f, 2.36f, 1.62f, 1.21f, 0.96f, 0.75f};
    V.Transmission.FinalDriveRatio = 3.45f;
    V.Transmission.ShiftTimeSec = 0.16f;
    V.Transmission.DifferentialLock = 0.52f;

    V.Turbo.bEquipped = true; // Forced induction blower behavior
    V.Turbo.MaxBoostBar = 0.95f;
    V.Turbo.SpoolRatePerSec = 6.0f; // Instantaneous positive-displacement response
    V.Turbo.MinSpoolRPM = 1200.0f;
    V.Turbo.BoostTorqueScale = 0.22f;

    V.Nitro.CapacityUnits = 110.0f;
    V.Nitro.PowerMultiplier = 1.35f;

    V.Suspension.FrontSpringStiffness = 50000.0f;
    V.Suspension.RearSpringStiffness = 46000.0f;
    V.Suspension.RestLengthMeters = 0.26f;
    V.Suspension.MaxTravelMeters = 0.15f;

    V.Tires.RadiusMeters = 0.355f;
    V.Tires.WidthMeters = 0.295f;
    V.Tires.PeakGripMu = 1.10f;
    V.Tires.DriftGripRetention = 0.68f;

    V.Brakes.MaxBrakeTorqueNm = 4500.0f;
    V.Brakes.FrontBrakeBias = 0.67f;

    V.Visuals.DefaultPaint = FColor4(0.14f, 0.14f, 0.16f, 1.0f);
    V.Visuals.DefaultFinish = EPaintFinish::Matte;
    V.Visuals.NoseSlope = 0.22f;
    V.Visuals.CabinHeightScale = 1.12f;
    V.Audio.BasePitchHz = 31.0f;
    V.Audio.ExhaustBassGain = 1.0f;
    V.Audio.ExhaustCrackleTendency = 0.85f;
    return V;
}

FVehicleDefinition MakeSakuraS15()
{
    FVehicleDefinition V;
    V.Id = "drift_sakura_s15";
    V.DisplayName = "Sakura S15 Spec-D";
    V.Manufacturer = "Sakura Tuning";
    V.Description = "Purpose-built drift machine featuring 58-degree steering angle kit, welded diff, and turbo spool.";
    V.VehicleClass = EVehicleClass::DriftCar;
    V.Drivetrain = EDrivetrainType::RWD;
    V.PurchasePriceCredits = 112000;
    V.bUnlockedByDefault = true;

    V.Chassis.MassKg = 1235.0f;
    V.Chassis.LengthMeters = 4.44f;
    V.Chassis.WidthMeters = 1.88f;
    V.Chassis.HeightMeters = 1.26f;
    V.Chassis.WheelbaseMeters = 2.53f;
    V.Chassis.TrackWidthMeters = 1.62f;
    V.Chassis.CoMHeightMeters = 0.43f;
    V.Chassis.FrontWeightBias = 0.53f;
    V.Chassis.DragCoefficient = 0.34f;
    V.Chassis.FrontalAreaSqM = 2.05f;
    V.Chassis.DownforceCoefficient = 0.25f;
    V.Chassis.MaxSteeringAngleDeg = 58.0f; // High-angle drift knuckles!
    V.Chassis.AckermannFactor = 0.25f;     // Parallel-ish drift Ackermann

    V.Engine.TorqueCurve = {
        {1000.0f, 220.0f}, {2500.0f, 340.0f}, {4000.0f, 470.0f},
        {5500.0f, 540.0f}, {7000.0f, 530.0f}, {8200.0f, 470.0f}
    };
    V.Engine.IdleRPM = 1050.0f;
    V.Engine.PeakPowerRPM = 7400.0f;
    V.Engine.RedlineRPM = 8000.0f;
    V.Engine.RevLimiterRPM = 8350.0f;
    V.Engine.CylinderCount = 6;

    V.Transmission.ForwardGearRatios = {3.40f, 2.25f, 1.58f, 1.22f, 1.00f, 0.84f};
    V.Transmission.FinalDriveRatio = 4.30f;
    V.Transmission.ShiftTimeSec = 0.11f;
    V.Transmission.DifferentialLock = 0.98f; // Welded 2-way drift diff

    V.Turbo.bEquipped = true;
    V.Turbo.MaxBoostBar = 1.55f;
    V.Turbo.SpoolRatePerSec = 2.6f;
    V.Turbo.MinSpoolRPM = 2600.0f;
    V.Turbo.BoostTorqueScale = 0.40f;

    V.Nitro.CapacityUnits = 100.0f;
    V.Nitro.PowerMultiplier = 1.35f;

    V.Suspension.FrontSpringStiffness = 62000.0f;
    V.Suspension.RearSpringStiffness = 44000.0f; // Softer rear for progressive squat/traction control in drift
    V.Suspension.RestLengthMeters = 0.22f;
    V.Suspension.MaxTravelMeters = 0.13f;

    V.Tires.RadiusMeters = 0.32f;
    V.Tires.WidthMeters = 0.265f;
    V.Tires.PeakGripMu = 1.12f;
    V.Tires.OptimalLatSlipDeg = 12.0f;
    V.Tires.DriftGripRetention = 0.84f; // High controllability at 30-55 deg slip angles!

    V.Brakes.MaxBrakeTorqueNm = 4100.0f;
    V.Brakes.FrontBrakeBias = 0.62f;
    V.Brakes.HandbrakeTorqueNm = 5200.0f;

    V.Visuals.DefaultPaint = FColor4(0.96f, 0.34f, 0.62f, 1.0f);
    V.Audio.BasePitchHz = 44.0f;
    V.Audio.TurboWhineGain = 0.88f;
    V.Audio.ExhaustCrackleTendency = 0.92f;
    return V;
}

FVehicleDefinition MakeLeMansLMPR()
{
    FVehicleDefinition V;
    V.Id = "racing_lemans_lmpr";
    V.DisplayName = "LeMans LMP-R";
    V.Manufacturer = "Apex Motorsport";
    V.Description = "Carbon-monocoque endurance prototype engineered for relentless cornering G-forces and lap records.";
    V.VehicleClass = EVehicleClass::RacingCar;
    V.Drivetrain = EDrivetrainType::RWD;
    V.PurchasePriceCredits = 360000;
    V.bUnlockedByDefault = false;

    V.Chassis.MassKg = 960.0f;
    V.Chassis.LengthMeters = 4.72f;
    V.Chassis.WidthMeters = 1.99f;
    V.Chassis.HeightMeters = 1.04f;
    V.Chassis.WheelbaseMeters = 2.86f;
    V.Chassis.TrackWidthMeters = 1.70f;
    V.Chassis.CoMHeightMeters = 0.31f;
    V.Chassis.FrontWeightBias = 0.45f;
    V.Chassis.DragCoefficient = 0.34f;
    V.Chassis.FrontalAreaSqM = 1.85f;
    V.Chassis.DownforceCoefficient = 1.75f; // Huge ground-effect + rear wing aero
    V.Chassis.MaxSteeringAngleDeg = 30.0f;

    V.Engine.TorqueCurve = {
        {1000.0f, 310.0f}, {3000.0f, 520.0f}, {5000.0f, 650.0f},
        {7000.0f, 705.0f}, {8500.0f, 690.0f}, {9500.0f, 635.0f}
    };
    V.Engine.IdleRPM = 1400.0f;
    V.Engine.PeakPowerRPM = 8800.0f;
    V.Engine.RedlineRPM = 9300.0f;
    V.Engine.RevLimiterRPM = 9600.0f;
    V.Engine.EngineInertia = 0.16f;
    V.Engine.CylinderCount = 8;

    V.Transmission.ForwardGearRatios = {3.18f, 2.25f, 1.70f, 1.35f, 1.11f, 0.94f, 0.80f};
    V.Transmission.FinalDriveRatio = 3.65f;
    V.Transmission.ShiftTimeSec = 0.045f;
    V.Transmission.DifferentialLock = 0.65f;

    V.Turbo.bEquipped = true;
    V.Turbo.MaxBoostBar = 1.45f;
    V.Turbo.SpoolRatePerSec = 3.5f;
    V.Turbo.MinSpoolRPM = 2800.0f;
    V.Turbo.BoostTorqueScale = 0.28f;

    V.Nitro.CapacityUnits = 100.0f;
    V.Nitro.PowerMultiplier = 1.28f;

    V.Suspension.FrontSpringStiffness = 105000.0f;
    V.Suspension.RearSpringStiffness = 110000.0f;
    V.Suspension.FrontDamperBump = 6200.0f;
    V.Suspension.FrontDamperRebound = 7800.0f;
    V.Suspension.RearDamperBump = 6500.0f;
    V.Suspension.RearDamperRebound = 8000.0f;
    V.Suspension.RestLengthMeters = 0.15f;
    V.Suspension.MaxTravelMeters = 0.075f;

    V.Tires.RadiusMeters = 0.34f;
    V.Tires.WidthMeters = 0.345f;
    V.Tires.PeakGripMu = 1.48f; // Racing slick compound
    V.Tires.DriftGripRetention = 0.66f;

    V.Brakes.MaxBrakeTorqueNm = 6800.0f;
    V.Brakes.FrontBrakeBias = 0.64f;

    V.Visuals.DefaultPaint = FColor4(0.95f, 0.95f, 0.98f, 1.0f);
    V.Visuals.NoseSlope = 0.52f;
    V.Visuals.CabinHeightScale = 0.88f;
    V.Audio.BasePitchHz = 56.0f;
    V.Audio.TurboWhineGain = 0.62f;
    return V;
}

} // namespace

const std::vector<FVehicleDefinition>& FVehicleCatalog::GetAllVehicles()
{
    static const std::vector<FVehicleDefinition> Catalog = {
        MakeApexV10GT(),
        MakeValkyrieX1(),
        MakeKuroganeRS(),
        MakeIroncladV8(),
        MakeSakuraS15(),
        MakeLeMansLMPR()
    };
    return Catalog;
}

const FVehicleDefinition* FVehicleCatalog::FindById(const std::string& VehicleId)
{
    const auto& All = GetAllVehicles();
    for (const auto& V : All)
    {
        if (V.Id == VehicleId)
        {
            return &V;
        }
    }
    return nullptr;
}

std::vector<const FVehicleDefinition*> FVehicleCatalog::GetByClass(EVehicleClass ClassFilter)
{
    std::vector<const FVehicleDefinition*> Out;
    for (const auto& V : GetAllVehicles())
    {
        if (V.VehicleClass == ClassFilter)
        {
            Out.push_back(&V);
        }
    }
    return Out;
}

std::string FVehicleCatalog::GetClassDisplayName(EVehicleClass VehicleClass)
{
    switch (VehicleClass)
    {
    case EVehicleClass::Supercar:  return "Supercar";
    case EVehicleClass::Hypercar:  return "Hypercar";
    case EVehicleClass::SportsCar: return "Sports Car";
    case EVehicleClass::MuscleCar: return "Muscle Car";
    case EVehicleClass::DriftCar:  return "Drift Car";
    case EVehicleClass::RacingCar: return "Racing Car";
    }
    return "Vehicle";
}

FVehiclePerformanceStats FVehicleCatalog::ComputeBaseStats(const FVehicleDefinition& Def)
{
    FVehiclePerformanceStats Stats;
    Stats.CurbWeightKg = Def.Chassis.MassKg;

    float MaxTorque = 0.0f;
    float MaxPowerW = 0.0f;
    const float BoostMul = Def.Turbo.bEquipped
        ? (1.0f + Def.Turbo.MaxBoostBar * Def.Turbo.BoostTorqueScale)
        : 1.0f;

    for (float RPM = Def.Engine.IdleRPM; RPM <= Def.Engine.RedlineRPM; RPM += 250.0f)
    {
        const float Torque = Def.Engine.SampleTorqueNm(RPM) * BoostMul;
        MaxTorque = std::max(MaxTorque, Torque);
        const float Omega = RPM * (2.0f * kPi / 60.0f);
        MaxPowerW = std::max(MaxPowerW, Torque * Omega);
    }

    Stats.PeakTorqueNm = MaxTorque;
    Stats.Horsepower = MaxPowerW / 745.7f;

    // Estimate drag-limited vs gear-limited top speed
    const float AeroFactor = 0.5f * kAirDensity * Def.Chassis.DragCoefficient * Def.Chassis.FrontalAreaSqM;
    const float WheelPowerW = MaxPowerW * Def.Transmission.DrivetrainEfficiency;
    const float AeroTopMs = std::cbrt(WheelPowerW / std::max(0.05f, AeroFactor));
    const float TopGear = Def.Transmission.ForwardGearRatios.empty()
        ? 0.8f
        : Def.Transmission.ForwardGearRatios.back();
    const float GearTopMs = (Def.Engine.RedlineRPM * 2.0f * kPi / 60.0f) * Def.Tires.RadiusMeters /
                            std::max(0.5f, TopGear * Def.Transmission.FinalDriveRatio);
    const float TopMs = std::min(AeroTopMs, GearTopMs);
    Stats.EstimatedTopSpeedKmh = MsToKmh(TopMs);

    // Estimate 0-100 km/h launch time from power-to-weight + traction limit
    const float TractionG = Def.Tires.PeakGripMu * (Def.Drivetrain == EDrivetrainType::AWD ? 0.96f : (1.0f - Def.Chassis.FrontWeightBias + 0.08f));
    const float EffectiveAccel = std::min(TractionG * kGravity, (WheelPowerW / Def.Chassis.MassKg) / 14.0f);
    const float TargetMs = KmhToMs(100.0f);
    Stats.EstimatedZeroToHundredSec = Clamp((TargetMs / std::max(2.5f, EffectiveAccel)) + Def.Transmission.ShiftTimeSec * 1.5f, 1.8f, 9.5f);

    // Normalized 0..100 ratings
    Stats.TopSpeedRating = Clamp((Stats.EstimatedTopSpeedKmh - 190.0f) / 2.4f, 20.0f, 100.0f);
    Stats.AccelerationRating = Clamp((8.0f - Stats.EstimatedZeroToHundredSec) * 16.0f, 20.0f, 100.0f);
    Stats.BrakingRating = Clamp((Def.Brakes.MaxBrakeTorqueNm / std::max(700.0f, Def.Chassis.MassKg)) * 18.0f * Def.Tires.PeakGripMu, 25.0f, 100.0f);
    const float LatGripScore = (Def.Tires.PeakGripMu * 42.0f) + (Def.Chassis.DownforceCoefficient * 18.0f) - (Def.Chassis.MassKg - 1100.0f) * 0.015f;
    Stats.HandlingRating = Clamp(LatGripScore, 25.0f, 100.0f);

    Stats.PerformanceIndex = static_cast<int32_t>(std::round(
        (Stats.TopSpeedRating * 2.5f + Stats.AccelerationRating * 3.0f + Stats.HandlingRating * 2.8f + Stats.BrakingRating * 1.7f)));
    return Stats;
}

} // namespace ApexVehicle
