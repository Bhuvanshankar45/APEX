#include "VehicleCustomization.h"
#include <sstream>

namespace ApexVehicle
{

FVehicleCustomizationProfile FVehicleCustomizationSystem::CreateDefaultProfile(const FVehicleDefinition& BaseDef)
{
    FVehicleCustomizationProfile P;
    P.VehicleId = BaseDef.Id;
    P.PrimaryPaint = BaseDef.Visuals.DefaultPaint;
    P.PaintFinish = BaseDef.Visuals.DefaultFinish;
    P.BrakeBiasFront = BaseDef.Brakes.FrontBrakeBias;
    P.DifferentialLock = BaseDef.Transmission.DifferentialLock;
    P.TireCompound = (BaseDef.VehicleClass == EVehicleClass::RacingCar)
        ? ETireCompound::RacingSlick
        : ((BaseDef.VehicleClass == EVehicleClass::DriftCar) ? ETireCompound::DriftCompound : ETireCompound::Sport);
    P.Spoiler = (BaseDef.VehicleClass == EVehicleClass::RacingCar || BaseDef.VehicleClass == EVehicleClass::Hypercar)
        ? ESpoilerType::GTWing
        : ESpoilerType::LipSpoiler;
    P.ExhaustType = (BaseDef.VehicleClass == EVehicleClass::Supercar || BaseDef.VehicleClass == EVehicleClass::Hypercar)
        ? EExhaustType::QuadTitanium
        : EExhaustType::DualSport;
    return P;
}

FVehicleDefinition FVehicleCustomizationSystem::BuildCustomizedDefinition(
    const FVehicleDefinition& BaseDef,
    const FVehicleCustomizationProfile& Profile)
{
    FVehicleDefinition Out = BaseDef;

    // 1. Engine upgrade (+0%, +9%, +19%, +32% torque, +redline)
    const int EngIdx = static_cast<int>(Profile.EngineUpgrade);
    const float EngineTorqueMults[4] = {1.00f, 1.09f, 1.19f, 1.32f};
    const float RedlineBonus[4] = {0.0f, 200.0f, 400.0f, 650.0f};
    for (auto& Pt : Out.Engine.TorqueCurve)
    {
        Pt.TorqueNm *= EngineTorqueMults[EngIdx];
    }
    Out.Engine.RedlineRPM += RedlineBonus[EngIdx];
    Out.Engine.RevLimiterRPM += RedlineBonus[EngIdx];
    Out.Engine.PeakPowerRPM += RedlineBonus[EngIdx] * 0.8f;

    // 2. Turbo upgrade (can even add forced induction to NA cars at Stage 1+)
    const int TurboIdx = static_cast<int>(Profile.TurboUpgrade);
    if (TurboIdx > 0)
    {
        Out.Turbo.bEquipped = true;
        const float BoostTargets[4] = {0.0f, 0.85f, 1.35f, 1.85f};
        Out.Turbo.MaxBoostBar = std::max(Out.Turbo.MaxBoostBar, BoostTargets[TurboIdx]);
        if (BaseDef.Turbo.bEquipped)
        {
            Out.Turbo.MaxBoostBar = BaseDef.Turbo.MaxBoostBar * (1.0f + 0.16f * TurboIdx);
        }
        Out.Turbo.SpoolRatePerSec = BaseDef.Turbo.SpoolRatePerSec * (1.0f + 0.15f * TurboIdx);
        Out.Audio.TurboWhineGain = Clamp(BaseDef.Audio.TurboWhineGain + 0.15f * TurboIdx, 0.25f, 1.0f);
    }

    // 3. Exhaust system (+minor top-end breathing & crackle audio)
    switch (Profile.ExhaustType)
    {
    case EExhaustType::StockSingle: break;
    case EExhaustType::DualSport:
        for (auto& Pt : Out.Engine.TorqueCurve) Pt.TorqueNm *= 1.02f;
        Out.Audio.ExhaustBassGain = Clamp(Out.Audio.ExhaustBassGain + 0.08f, 0.0f, 1.0f);
        break;
    case EExhaustType::QuadTitanium:
        for (auto& Pt : Out.Engine.TorqueCurve) Pt.TorqueNm *= 1.045f;
        Out.Chassis.MassKg -= 12.0f;
        Out.Audio.ExhaustCrackleTendency = Clamp(Out.Audio.ExhaustCrackleTendency + 0.18f, 0.0f, 1.0f);
        break;
    case EExhaustType::CenterExitRace:
        for (auto& Pt : Out.Engine.TorqueCurve) Pt.TorqueNm *= 1.06f;
        Out.Chassis.MassKg -= 18.0f;
        Out.Audio.ExhaustCrackleTendency = Clamp(Out.Audio.ExhaustCrackleTendency + 0.28f, 0.0f, 1.0f);
        break;
    }

    // 4. Transmission upgrade + Final drive & Diff tuning
    const int TransIdx = static_cast<int>(Profile.TransmissionUpgrade);
    const float ShiftScales[4] = {1.00f, 0.78f, 0.58f, 0.38f};
    Out.Transmission.ShiftTimeSec *= ShiftScales[TransIdx];
    Out.Transmission.DrivetrainEfficiency = Clamp(Out.Transmission.DrivetrainEfficiency + 0.015f * TransIdx, 0.80f, 0.96f);
    Out.Transmission.FinalDriveRatio = BaseDef.Transmission.FinalDriveRatio * Clamp(Profile.FinalDriveScale, 0.80f, 1.25f);
    Out.Transmission.DifferentialLock = Clamp(Profile.DifferentialLock, 0.10f, 1.00f);

    // 5. Brakes upgrade + Brake bias tuning
    const int BrakeIdx = static_cast<int>(Profile.BrakeUpgrade);
    const float BrakeMults[4] = {1.00f, 1.14f, 1.28f, 1.44f};
    Out.Brakes.MaxBrakeTorqueNm *= BrakeMults[BrakeIdx];
    Out.Brakes.FrontBrakeBias = Clamp(Profile.BrakeBiasFront, 0.45f, 0.78f);

    // 6. Body Kit & Spoiler aerodynamics + track width/mass
    switch (Profile.BodyKit)
    {
    case EBodyKitType::Stock: break;
    case EBodyKitType::StreetAero:
        Out.Chassis.DownforceCoefficient += 0.12f;
        Out.Chassis.DragCoefficient += 0.01f;
        break;
    case EBodyKitType::WidebodyGT:
        Out.Chassis.TrackWidthMeters += 0.08f;
        Out.Chassis.WidthMeters += 0.09f;
        Out.Chassis.DownforceCoefficient += 0.24f;
        Out.Chassis.DragCoefficient += 0.025f;
        Out.Chassis.MassKg += 18.0f;
        break;
    case EBodyKitType::TrackCarbon:
        Out.Chassis.MassKg -= 45.0f;
        Out.Chassis.DownforceCoefficient += 0.34f;
        Out.Chassis.DragCoefficient += 0.02f;
        break;
    }

    const float WingAngleNorm = Clamp(Profile.RearWingAngleDeg / 30.0f, 0.0f, 1.0f);
    switch (Profile.Spoiler)
    {
    case ESpoilerType::None: break;
    case ESpoilerType::LipSpoiler:
        Out.Chassis.DownforceCoefficient += 0.08f;
        Out.Chassis.DragCoefficient += 0.006f;
        break;
    case ESpoilerType::GTWing:
        Out.Chassis.DownforceCoefficient += 0.22f + 0.16f * WingAngleNorm;
        Out.Chassis.DragCoefficient += 0.02f + 0.025f * WingAngleNorm;
        break;
    case ESpoilerType::SwanNeckTrackWing:
        Out.Chassis.DownforceCoefficient += 0.35f + 0.25f * WingAngleNorm;
        Out.Chassis.DragCoefficient += 0.028f + 0.032f * WingAngleNorm;
        break;
    }

    // 7. Tire compound & tire pressure tuning
    float TireMuScale = 1.0f;
    switch (Profile.TireCompound)
    {
    case ETireCompound::Street:        TireMuScale = 0.94f; Out.Tires.DriftGripRetention = 0.72f; break;
    case ETireCompound::Sport:         TireMuScale = 1.00f; Out.Tires.DriftGripRetention = 0.74f; break;
    case ETireCompound::SemiSlick:     TireMuScale = 1.10f; Out.Tires.DriftGripRetention = 0.70f; break;
    case ETireCompound::RacingSlick:   TireMuScale = 1.22f; Out.Tires.DriftGripRetention = 0.64f; break;
    case ETireCompound::DriftCompound: TireMuScale = 0.96f; Out.Tires.OptimalLatSlipDeg = 13.5f; Out.Tires.DriftGripRetention = 0.88f; break;
    case ETireCompound::AllWeather:    TireMuScale = 0.97f; Out.Tires.RollingResistanceCoeff *= 1.08f; break;
    }
    // Optimal tire pressure around 32 PSI; lower improves grip slightly, higher lowers rolling resistance
    const float PressureDelta = Profile.TirePressurePSI - 32.0f;
    const float PressureGripPenalty = 1.0f - std::abs(PressureDelta) * 0.004f;
    Out.Tires.PeakGripMu = BaseDef.Tires.PeakGripMu * TireMuScale * PressureGripPenalty;

    // 8. Suspension upgrade + ride height & spring/damper tuning
    const int SuspIdx = static_cast<int>(Profile.SuspensionUpgrade);
    const float SuspScale = (1.0f + 0.10f * SuspIdx) * Clamp(Profile.SpringStiffnessScale, 0.75f, 1.45f);
    const float DampScale = (1.0f + 0.12f * SuspIdx) * Clamp(Profile.DamperStiffnessScale, 0.75f, 1.45f);
    Out.Suspension.FrontSpringStiffness *= SuspScale;
    Out.Suspension.RearSpringStiffness *= SuspScale;
    Out.Suspension.FrontDamperBump *= DampScale;
    Out.Suspension.FrontDamperRebound *= DampScale;
    Out.Suspension.RearDamperBump *= DampScale;
    Out.Suspension.RearDamperRebound *= DampScale;

    const float RideOffsetM = Clamp(Profile.RideHeightOffsetMm, -35.0f, 25.0f) * 0.001f;
    Out.Suspension.RestLengthMeters = Clamp(BaseDef.Suspension.RestLengthMeters + RideOffsetM, 0.11f, 0.34f);
    Out.Chassis.CoMHeightMeters = Clamp(BaseDef.Chassis.CoMHeightMeters + RideOffsetM, 0.27f, 0.65f);

    // Negative camber boosts cornering grip slightly up to -3.5 deg
    const float AvgCamber = 0.5f * (std::abs(Profile.FrontCamberDeg) + std::abs(Profile.RearCamberDeg));
    const float CamberGripBonus = 1.0f + Clamp(AvgCamber, 0.0f, 4.0f) * 0.012f;
    Out.Tires.PeakGripMu *= CamberGripBonus;

    return Out;
}

FVehicleVisualAppearance FVehicleCustomizationSystem::BuildVisualAppearance(const FVehicleCustomizationProfile& Profile)
{
    FVehicleVisualAppearance App;
    App.BodyColor = Profile.PrimaryPaint;
    App.SecondaryColor = Profile.SecondaryPaint;

    switch (Profile.PaintFinish)
    {
    case EPaintFinish::GlossMetallic:
        App.Metallic = 0.68f; App.Roughness = 0.14f; App.ClearCoat = 1.0f; App.Pearlescence = 0.0f;
        break;
    case EPaintFinish::Matte:
        App.Metallic = 0.15f; App.Roughness = 0.78f; App.ClearCoat = 0.0f; App.Pearlescence = 0.0f;
        break;
    case EPaintFinish::Satin:
        App.Metallic = 0.38f; App.Roughness = 0.42f; App.ClearCoat = 0.25f; App.Pearlescence = 0.0f;
        break;
    case EPaintFinish::Pearlescent:
        App.Metallic = 0.75f; App.Roughness = 0.16f; App.ClearCoat = 1.0f; App.Pearlescence = 0.85f;
        break;
    case EPaintFinish::CarbonChrome:
        App.Metallic = 0.96f; App.Roughness = 0.06f; App.ClearCoat = 1.0f; App.Pearlescence = 0.15f;
        break;
    }

    App.BodyKit = Profile.BodyKit;
    App.Spoiler = Profile.Spoiler;
    App.RimStyle = Profile.RimStyle;
    App.RimColor = Profile.RimColor;
    App.RimRadiusScale = Clamp(Profile.RimSizeInches / 19.0f, 0.88f, 1.16f);
    App.TireCompound = Profile.TireCompound;
    App.ExhaustType = Profile.ExhaustType;
    App.DecalStyle = Profile.DecalStyle;
    App.DecalColor = Profile.DecalColor;
    App.bNeonEnabled = Profile.bNeonEnabled;
    App.NeonColor = Profile.NeonColor;
    App.WindowTintOpacity = Clamp(Profile.WindowTintOpacity, 0.0f, 0.95f);
    App.RideHeightOffsetMeters = Clamp(Profile.RideHeightOffsetMm, -35.0f, 25.0f) * 0.001f;
    App.FrontCamberDeg = Clamp(Profile.FrontCamberDeg, -6.0f, 0.0f);
    App.RearCamberDeg = Clamp(Profile.RearCamberDeg, -6.0f, 0.0f);

    // Caliper color upgrades visually with BrakeUpgrade
    switch (Profile.BrakeUpgrade)
    {
    case EUpgradeStage::Stock:  App.CaliperColorR = 0.45f; App.CaliperColorG = 0.45f; App.CaliperColorB = 0.48f; break;
    case EUpgradeStage::Stage1: App.CaliperColorR = 0.90f; App.CaliperColorG = 0.15f; App.CaliperColorB = 0.12f; break;
    case EUpgradeStage::Stage2: App.CaliperColorR = 0.95f; App.CaliperColorG = 0.78f; App.CaliperColorB = 0.08f; break;
    case EUpgradeStage::Stage3: App.CaliperColorR = 0.10f; App.CaliperColorG = 0.82f; App.CaliperColorB = 0.95f; break;
    }
    return App;
}

uint64_t FVehicleCustomizationSystem::ComputeCustomizationHash(const FVehicleCustomizationProfile& Profile)
{
    auto HashCombine = [](uint64_t& Seed, uint64_t Val) {
        Seed ^= Val + 0x9e3779b97f4a7c15ULL + (Seed << 6) + (Seed >> 2);
    };

    uint64_t H = 14695981039346656037ULL;
    for (char C : Profile.VehicleId) HashCombine(H, static_cast<uint64_t>(C));
    HashCombine(H, static_cast<uint64_t>(Profile.PrimaryPaint.R * 255.0f));
    HashCombine(H, static_cast<uint64_t>(Profile.PrimaryPaint.G * 255.0f));
    HashCombine(H, static_cast<uint64_t>(Profile.PrimaryPaint.B * 255.0f));
    HashCombine(H, static_cast<uint64_t>(Profile.PaintFinish));
    HashCombine(H, static_cast<uint64_t>(Profile.BodyKit));
    HashCombine(H, static_cast<uint64_t>(Profile.Spoiler));
    HashCombine(H, static_cast<uint64_t>(Profile.RimStyle));
    HashCombine(H, static_cast<uint64_t>(Profile.TireCompound));
    HashCombine(H, static_cast<uint64_t>(Profile.ExhaustType));
    HashCombine(H, static_cast<uint64_t>(Profile.DecalStyle));
    HashCombine(H, static_cast<uint64_t>(Profile.bNeonEnabled ? 1 : 0));
    HashCombine(H, static_cast<uint64_t>(Profile.WindowTintOpacity * 100.0f));
    HashCombine(H, static_cast<uint64_t>((Profile.RideHeightOffsetMm + 50.0f) * 10.0f));
    HashCombine(H, static_cast<uint64_t>(Profile.EngineUpgrade));
    HashCombine(H, static_cast<uint64_t>(Profile.TurboUpgrade));
    HashCombine(H, static_cast<uint64_t>(Profile.BrakeUpgrade));
    HashCombine(H, static_cast<uint64_t>(Profile.TransmissionUpgrade));
    return H;
}

int32_t FVehicleCustomizationSystem::GetUpgradeStageCost(EUpgradeStage Stage, int32_t BaseCarPrice)
{
    const float Base = std::max(50000, BaseCarPrice) * 0.06f;
    switch (Stage)
    {
    case EUpgradeStage::Stock:  return 0;
    case EUpgradeStage::Stage1: return static_cast<int32_t>(Base * 1.0f);
    case EUpgradeStage::Stage2: return static_cast<int32_t>(Base * 2.2f);
    case EUpgradeStage::Stage3: return static_cast<int32_t>(Base * 4.0f);
    }
    return 0;
}

int32_t FVehicleCustomizationSystem::GetBodyKitCost(EBodyKitType Kit)
{
    switch (Kit)
    {
    case EBodyKitType::Stock:       return 0;
    case EBodyKitType::StreetAero:  return 4500;
    case EBodyKitType::WidebodyGT:  return 11000;
    case EBodyKitType::TrackCarbon: return 18500;
    }
    return 0;
}

int32_t FVehicleCustomizationSystem::GetSpoilerCost(ESpoilerType Spoiler)
{
    switch (Spoiler)
    {
    case ESpoilerType::None:              return 0;
    case ESpoilerType::LipSpoiler:        return 1800;
    case ESpoilerType::GTWing:            return 5200;
    case ESpoilerType::SwanNeckTrackWing: return 9400;
    }
    return 0;
}

int32_t FVehicleCustomizationSystem::GetTireCompoundCost(ETireCompound Compound)
{
    switch (Compound)
    {
    case ETireCompound::Street:        return 1200;
    case ETireCompound::Sport:         return 2600;
    case ETireCompound::SemiSlick:     return 5400;
    case ETireCompound::RacingSlick:   return 8800;
    case ETireCompound::DriftCompound: return 3800;
    case ETireCompound::AllWeather:    return 2400;
    }
    return 0;
}

int32_t FVehicleCustomizationSystem::GetExhaustCost(EExhaustType Exhaust)
{
    switch (Exhaust)
    {
    case EExhaustType::StockSingle:    return 0;
    case EExhaustType::DualSport:      return 2200;
    case EExhaustType::QuadTitanium:   return 6500;
    case EExhaustType::CenterExitRace: return 8900;
    }
    return 0;
}

std::string FVehicleCustomizationSystem::SerializeToJson(const FVehicleCustomizationProfile& P)
{
    std::ostringstream Os;
    Os << "{\n"
       << "  \"vehicleId\": \"" << P.VehicleId << "\",\n"
       << "  \"paintR\": " << P.PrimaryPaint.R << ", \"paintG\": " << P.PrimaryPaint.G << ", \"paintB\": " << P.PrimaryPaint.B << ",\n"
       << "  \"paintFinish\": " << static_cast<int>(P.PaintFinish) << ",\n"
       << "  \"bodyKit\": " << static_cast<int>(P.BodyKit) << ",\n"
       << "  \"spoiler\": " << static_cast<int>(P.Spoiler) << ",\n"
       << "  \"rimStyle\": " << static_cast<int>(P.RimStyle) << ",\n"
       << "  \"tireCompound\": " << static_cast<int>(P.TireCompound) << ",\n"
       << "  \"exhaustType\": " << static_cast<int>(P.ExhaustType) << ",\n"
       << "  \"decalStyle\": " << static_cast<int>(P.DecalStyle) << ",\n"
       << "  \"neonEnabled\": " << (P.bNeonEnabled ? 1 : 0) << ",\n"
       << "  \"windowTint\": " << P.WindowTintOpacity << ",\n"
       << "  \"rideHeightMm\": " << P.RideHeightOffsetMm << ",\n"
       << "  \"engineUpgrade\": " << static_cast<int>(P.EngineUpgrade) << ",\n"
       << "  \"turboUpgrade\": " << static_cast<int>(P.TurboUpgrade) << ",\n"
       << "  \"brakeUpgrade\": " << static_cast<int>(P.BrakeUpgrade) << ",\n"
       << "  \"transmissionUpgrade\": " << static_cast<int>(P.TransmissionUpgrade) << ",\n"
       << "  \"finalDriveScale\": " << P.FinalDriveScale << ",\n"
       << "  \"brakeBiasFront\": " << P.BrakeBiasFront << ",\n"
       << "  \"diffLock\": " << P.DifferentialLock << "\n"
       << "}";
    return Os.str();
}

bool FVehicleCustomizationSystem::DeserializeFromJson(const std::string& Json, FVehicleCustomizationProfile& OutProfile)
{
    auto ExtractFloat = [&](const std::string& Key, float& OutVal) -> bool {
        const std::string Search = "\"" + Key + "\":";
        size_t Pos = Json.find(Search);
        if (Pos == std::string::npos) return false;
        Pos += Search.size();
        while (Pos < Json.size() && (Json[Pos] == ' ' || Json[Pos] == '\t')) ++Pos;
        try
        {
            OutVal = std::stof(Json.substr(Pos));
            return true;
        }
        catch (...) { return false; }
    };
    auto ExtractInt = [&](const std::string& Key, int& OutVal) -> bool {
        float F = 0.0f;
        if (!ExtractFloat(Key, F)) return false;
        OutVal = static_cast<int>(std::round(F));
        return true;
    };

    const std::string IdKey = "\"vehicleId\": \"";
    size_t IdPos = Json.find(IdKey);
    if (IdPos != std::string::npos)
    {
        IdPos += IdKey.size();
        size_t EndPos = Json.find('"', IdPos);
        if (EndPos != std::string::npos)
        {
            OutProfile.VehicleId = Json.substr(IdPos, EndPos - IdPos);
        }
    }

    int Tmp = 0;
    ExtractFloat("paintR", OutProfile.PrimaryPaint.R);
    ExtractFloat("paintG", OutProfile.PrimaryPaint.G);
    ExtractFloat("paintB", OutProfile.PrimaryPaint.B);
    if (ExtractInt("paintFinish", Tmp)) OutProfile.PaintFinish = static_cast<EPaintFinish>(Tmp);
    if (ExtractInt("bodyKit", Tmp)) OutProfile.BodyKit = static_cast<EBodyKitType>(Tmp);
    if (ExtractInt("spoiler", Tmp)) OutProfile.Spoiler = static_cast<ESpoilerType>(Tmp);
    if (ExtractInt("rimStyle", Tmp)) OutProfile.RimStyle = static_cast<ERimStyle>(Tmp);
    if (ExtractInt("tireCompound", Tmp)) OutProfile.TireCompound = static_cast<ETireCompound>(Tmp);
    if (ExtractInt("exhaustType", Tmp)) OutProfile.ExhaustType = static_cast<EExhaustType>(Tmp);
    if (ExtractInt("decalStyle", Tmp)) OutProfile.DecalStyle = static_cast<EDecalStyle>(Tmp);
    if (ExtractInt("neonEnabled", Tmp)) OutProfile.bNeonEnabled = (Tmp != 0);
    ExtractFloat("windowTint", OutProfile.WindowTintOpacity);
    ExtractFloat("rideHeightMm", OutProfile.RideHeightOffsetMm);
    if (ExtractInt("engineUpgrade", Tmp)) OutProfile.EngineUpgrade = static_cast<EUpgradeStage>(Tmp);
    if (ExtractInt("turboUpgrade", Tmp)) OutProfile.TurboUpgrade = static_cast<EUpgradeStage>(Tmp);
    if (ExtractInt("brakeUpgrade", Tmp)) OutProfile.BrakeUpgrade = static_cast<EUpgradeStage>(Tmp);
    if (ExtractInt("transmissionUpgrade", Tmp)) OutProfile.TransmissionUpgrade = static_cast<EUpgradeStage>(Tmp);
    ExtractFloat("finalDriveScale", OutProfile.FinalDriveScale);
    ExtractFloat("brakeBiasFront", OutProfile.BrakeBiasFront);
    ExtractFloat("diffLock", OutProfile.DifferentialLock);
    return !OutProfile.VehicleId.empty();
}

} // namespace ApexVehicle
