#include "VehicleGarageSystem.h"

namespace ApexVehicle
{

FVehicleGarageSystem::FVehicleGarageSystem(int32_t StartingCredits)
    : Credits(std::max(0, StartingCredits))
{
    for (const auto& V : FVehicleCatalog::GetAllVehicles())
    {
        Profiles[V.Id] = FVehicleCustomizationSystem::CreateDefaultProfile(V);
        if (V.bUnlockedByDefault)
        {
            OwnedVehicles.insert(V.Id);
            if (SelectedVehicleId.empty())
            {
                SelectedVehicleId = V.Id;
            }
        }
    }
    if (SelectedVehicleId.empty() && !FVehicleCatalog::GetAllVehicles().empty())
    {
        SelectedVehicleId = FVehicleCatalog::GetAllVehicles().front().Id;
    }
    UpdateShowroom(0.016f);
}

void FVehicleGarageSystem::AddCredits(int32_t Amount)
{
    if (Amount > 0) Credits += Amount;
}

bool FVehicleGarageSystem::IsVehicleOwned(const std::string& VehicleId) const
{
    return OwnedVehicles.find(VehicleId) != OwnedVehicles.end();
}

EGarageOperationResult FVehicleGarageSystem::PurchaseVehicle(const std::string& VehicleId)
{
    const FVehicleDefinition* Def = FVehicleCatalog::FindById(VehicleId);
    if (!Def) return EGarageOperationResult::VehicleNotFound;
    if (IsVehicleOwned(VehicleId)) return EGarageOperationResult::AlreadyOwned;
    if (Credits < Def->PurchasePriceCredits) return EGarageOperationResult::InsufficientCredits;

    Credits -= Def->PurchasePriceCredits;
    OwnedVehicles.insert(VehicleId);
    SelectedVehicleId = VehicleId;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::SelectVehicle(const std::string& VehicleId)
{
    if (!FVehicleCatalog::FindById(VehicleId)) return EGarageOperationResult::VehicleNotFound;
    SelectedVehicleId = VehicleId;
    return EGarageOperationResult::Success;
}

const FVehicleDefinition& FVehicleGarageSystem::GetSelectedBaseDefinition() const
{
    const FVehicleDefinition* Def = FVehicleCatalog::FindById(SelectedVehicleId);
    if (!Def) return FVehicleCatalog::GetAllVehicles().front();
    return *Def;
}

FVehicleDefinition FVehicleGarageSystem::GetSelectedCustomizedDefinition() const
{
    return FVehicleCustomizationSystem::BuildCustomizedDefinition(GetSelectedBaseDefinition(), GetSelectedProfile());
}

FVehicleCustomizationProfile& FVehicleGarageSystem::GetProfileForVehicle(const std::string& VehicleId)
{
    auto It = Profiles.find(VehicleId);
    if (It != Profiles.end()) return It->second;
    const FVehicleDefinition* Def = FVehicleCatalog::FindById(VehicleId);
    Profiles[VehicleId] = Def ? FVehicleCustomizationSystem::CreateDefaultProfile(*Def) : FVehicleCustomizationProfile{};
    return Profiles[VehicleId];
}

const FVehicleCustomizationProfile& FVehicleGarageSystem::GetSelectedProfile() const
{
    auto It = Profiles.find(SelectedVehicleId);
    if (It != Profiles.end()) return It->second;
    return Profiles.begin()->second;
}

void FVehicleGarageSystem::OrbitCamera(float DeltaYawDeg, float DeltaPitchDeg)
{
    TargetOrbitYaw = std::fmod(TargetOrbitYaw + DeltaYawDeg, 360.0f);
    TargetOrbitPitch = Clamp(TargetOrbitPitch + DeltaPitchDeg, 3.0f, 65.0f);
}

void FVehicleGarageSystem::ZoomCamera(float DeltaMeters)
{
    TargetZoom = Clamp(TargetZoom + DeltaMeters, 2.8f, 8.5f);
}

void FVehicleGarageSystem::RotateTurntable(float DeltaYawDeg)
{
    Showroom.TurntableYawDeg = std::fmod(Showroom.TurntableYawDeg + DeltaYawDeg, 360.0f);
}

void FVehicleGarageSystem::SetAutoRotateTurntable(bool bEnabled)
{
    Showroom.bAutoRotateTurntable = bEnabled;
}

void FVehicleGarageSystem::SetInteriorInspection(bool bEnterInterior)
{
    Showroom.bInteriorInspection = bEnterInterior;
}

void FVehicleGarageSystem::UpdateShowroom(float DeltaTimeSec)
{
    const float Dt = Clamp(DeltaTimeSec, 0.0001f, 0.1f);
    if (Showroom.bAutoRotateTurntable && !Showroom.bInteriorInspection)
    {
        Showroom.TurntableYawDeg = std::fmod(Showroom.TurntableYawDeg + 14.0f * Dt, 360.0f);
    }

    Showroom.OrbitYawDeg = Lerp(Showroom.OrbitYawDeg, TargetOrbitYaw, Clamp(Dt * 10.0f, 0.0f, 1.0f));
    Showroom.OrbitPitchDeg = Lerp(Showroom.OrbitPitchDeg, TargetOrbitPitch, Clamp(Dt * 10.0f, 0.0f, 1.0f));
    Showroom.ZoomDistanceMeters = Lerp(Showroom.ZoomDistanceMeters, TargetZoom, Clamp(Dt * 10.0f, 0.0f, 1.0f));

    const float TargetInterior = Showroom.bInteriorInspection ? 1.0f : 0.0f;
    InteriorBlendAlpha = MoveTowards(InteriorBlendAlpha, TargetInterior, Dt * 2.4f);
    const float SmoothAlpha = SmootherStep(InteriorBlendAlpha);

    // Exterior 360 orbit camera pose
    const FQuat4 OrbitRot = FQuat4::FromRotator(FRotator3(-Showroom.OrbitPitchDeg, Showroom.OrbitYawDeg, 0.0f));
    const FVec3 TargetCenter(0.0f, 0.0f, 0.65f);
    const FVec3 ExteriorPos = TargetCenter - OrbitRot.GetForwardVector() * Showroom.ZoomDistanceMeters;
    const FVec3 ExtDir = (TargetCenter - ExteriorPos).Normalized();
    const FQuat4 ExteriorRot = FQuat4::FromRotator(FRotator3(
        std::atan2(ExtDir.Z, ExtDir.Size2D()) * kRadToDeg,
        std::atan2(ExtDir.Y, ExtDir.X) * kRadToDeg,
        0.0f));

    // Interior cockpit inspection camera pose (accounting for turntable rotation)
    const FVehicleDefinition& Def = GetSelectedBaseDefinition();
    const FQuat4 TurntableQ = FQuat4::FromAxisAngle(FVec3::Up(), Showroom.TurntableYawDeg * kDegToRad);
    const FVec3 InteriorPos = TurntableQ.RotateVector(Def.Visuals.CockpitCameraOffset + FVec3(-0.08f, 0.14f, 0.02f));
    const FQuat4 InteriorRot = (TurntableQ * FQuat4::FromRotator(FRotator3(-8.0f, 18.0f, 0.0f))).Normalized();

    Showroom.CameraPositionMeters = FVec3::Lerp(ExteriorPos, InteriorPos, SmoothAlpha);
    Showroom.CameraRotation = FQuat4::Slerp(ExteriorRot, InteriorRot, SmoothAlpha);
    Showroom.FieldOfViewDeg = Lerp(50.0f, 76.0f, SmoothAlpha);
}

EGarageOperationResult FVehicleGarageSystem::PurchaseEngineUpgrade(EUpgradeStage Stage)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    const auto& Base = GetSelectedBaseDefinition();
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.EngineUpgrade == Stage) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = FVehicleCustomizationSystem::GetUpgradeStageCost(Stage, Base.PurchasePriceCredits);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.EngineUpgrade = Stage;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::PurchaseTurboUpgrade(EUpgradeStage Stage)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    const auto& Base = GetSelectedBaseDefinition();
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.TurboUpgrade == Stage) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = FVehicleCustomizationSystem::GetUpgradeStageCost(Stage, Base.PurchasePriceCredits);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.TurboUpgrade = Stage;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::PurchaseBrakeUpgrade(EUpgradeStage Stage)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    const auto& Base = GetSelectedBaseDefinition();
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.BrakeUpgrade == Stage) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = static_cast<int32_t>(FVehicleCustomizationSystem::GetUpgradeStageCost(Stage, Base.PurchasePriceCredits) * 0.65f);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.BrakeUpgrade = Stage;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::PurchaseTransmissionUpgrade(EUpgradeStage Stage)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    const auto& Base = GetSelectedBaseDefinition();
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.TransmissionUpgrade == Stage) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = static_cast<int32_t>(FVehicleCustomizationSystem::GetUpgradeStageCost(Stage, Base.PurchasePriceCredits) * 0.80f);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.TransmissionUpgrade = Stage;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::PurchaseSuspensionUpgrade(EUpgradeStage Stage)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    const auto& Base = GetSelectedBaseDefinition();
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.SuspensionUpgrade == Stage) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = static_cast<int32_t>(FVehicleCustomizationSystem::GetUpgradeStageCost(Stage, Base.PurchasePriceCredits) * 0.65f);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.SuspensionUpgrade = Stage;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::PurchaseBodyKit(EBodyKitType Kit)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.BodyKit == Kit) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = FVehicleCustomizationSystem::GetBodyKitCost(Kit);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.BodyKit = Kit;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::PurchaseSpoiler(ESpoilerType Spoiler)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.Spoiler == Spoiler) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = FVehicleCustomizationSystem::GetSpoilerCost(Spoiler);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.Spoiler = Spoiler;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::PurchaseTireCompound(ETireCompound Compound)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.TireCompound == Compound) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = FVehicleCustomizationSystem::GetTireCompoundCost(Compound);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.TireCompound = Compound;
    return EGarageOperationResult::Success;
}

EGarageOperationResult FVehicleGarageSystem::PurchaseExhaust(EExhaustType Exhaust)
{
    if (!IsVehicleOwned(SelectedVehicleId)) return EGarageOperationResult::VehicleNotOwned;
    auto& Profile = GetProfileForVehicle(SelectedVehicleId);
    if (Profile.ExhaustType == Exhaust) return EGarageOperationResult::AlreadyOwned;
    const int32_t Cost = FVehicleCustomizationSystem::GetExhaustCost(Exhaust);
    if (Credits < Cost) return EGarageOperationResult::InsufficientCredits;
    Credits -= Cost;
    Profile.ExhaustType = Exhaust;
    return EGarageOperationResult::Success;
}

void FVehicleGarageSystem::SetPaint(const FColor4& Primary, const FColor4& Secondary, EPaintFinish Finish)
{
    auto& P = GetProfileForVehicle(SelectedVehicleId);
    P.PrimaryPaint = Primary;
    P.SecondaryPaint = Secondary;
    P.PaintFinish = Finish;
}

void FVehicleGarageSystem::SetRimStyle(ERimStyle Style, const FColor4& Color, float SizeInches)
{
    auto& P = GetProfileForVehicle(SelectedVehicleId);
    P.RimStyle = Style;
    P.RimColor = Color;
    P.RimSizeInches = Clamp(SizeInches, 17.0f, 22.0f);
}

void FVehicleGarageSystem::SetDecal(EDecalStyle Style, const FColor4& Color)
{
    auto& P = GetProfileForVehicle(SelectedVehicleId);
    P.DecalStyle = Style;
    P.DecalColor = Color;
}

void FVehicleGarageSystem::SetNeon(bool bEnabled, const FColor4& Color)
{
    auto& P = GetProfileForVehicle(SelectedVehicleId);
    P.bNeonEnabled = bEnabled;
    P.NeonColor = Color;
}

void FVehicleGarageSystem::SetWindowTint(float Opacity)
{
    GetProfileForVehicle(SelectedVehicleId).WindowTintOpacity = Clamp(Opacity, 0.0f, 0.95f);
}

void FVehicleGarageSystem::SetSuspensionSetup(float RideHeightMm, float FrontCamberDeg, float RearCamberDeg, float SpringScale, float DamperScale)
{
    auto& P = GetProfileForVehicle(SelectedVehicleId);
    P.RideHeightOffsetMm = Clamp(RideHeightMm, -35.0f, 25.0f);
    P.FrontCamberDeg = Clamp(FrontCamberDeg, -6.0f, 0.0f);
    P.RearCamberDeg = Clamp(RearCamberDeg, -6.0f, 0.0f);
    P.SpringStiffnessScale = Clamp(SpringScale, 0.75f, 1.45f);
    P.DamperStiffnessScale = Clamp(DamperScale, 0.75f, 1.45f);
}

void FVehicleGarageSystem::SetPerformanceTuning(float FinalDriveScale, float BrakeBiasFront, float DiffLock, float TirePressurePSI, float RearWingAngleDeg)
{
    auto& P = GetProfileForVehicle(SelectedVehicleId);
    P.FinalDriveScale = Clamp(FinalDriveScale, 0.80f, 1.25f);
    P.BrakeBiasFront = Clamp(BrakeBiasFront, 0.45f, 0.78f);
    P.DifferentialLock = Clamp(DiffLock, 0.10f, 1.00f);
    P.TirePressurePSI = Clamp(TirePressurePSI, 24.0f, 42.0f);
    P.RearWingAngleDeg = Clamp(RearWingAngleDeg, 0.0f, 30.0f);
}

FVehiclePerformanceStats FVehicleGarageSystem::ComputeSelectedStats() const
{
    return FVehicleCatalog::ComputeBaseStats(GetSelectedCustomizedDefinition());
}

FVehiclePerformanceStats FVehicleGarageSystem::PreviewUpgradeStats(
    EUpgradeStage Engine, EUpgradeStage Turbo, EUpgradeStage Brakes, EUpgradeStage Trans, EUpgradeStage Susp) const
{
    FVehicleCustomizationProfile Preview = GetSelectedProfile();
    Preview.EngineUpgrade = Engine;
    Preview.TurboUpgrade = Turbo;
    Preview.BrakeUpgrade = Brakes;
    Preview.TransmissionUpgrade = Trans;
    Preview.SuspensionUpgrade = Susp;
    const FVehicleDefinition Def = FVehicleCustomizationSystem::BuildCustomizedDefinition(GetSelectedBaseDefinition(), Preview);
    return FVehicleCatalog::ComputeBaseStats(Def);
}

FVehicleComparisonResult FVehicleGarageSystem::CompareVehicles(const std::string& VehicleAId, const std::string& VehicleBId) const
{
    FVehicleComparisonResult R;
    R.VehicleAId = VehicleAId;
    R.VehicleBId = VehicleBId;

    const FVehicleDefinition* DefA = FVehicleCatalog::FindById(VehicleAId);
    const FVehicleDefinition* DefB = FVehicleCatalog::FindById(VehicleBId);
    if (!DefA || !DefB) return R;

    auto GetCustStats = [&](const FVehicleDefinition& Base) {
        auto It = Profiles.find(Base.Id);
        if (It != Profiles.end())
        {
            return FVehicleCatalog::ComputeBaseStats(
                FVehicleCustomizationSystem::BuildCustomizedDefinition(Base, It->second));
        }
        return FVehicleCatalog::ComputeBaseStats(Base);
    };

    R.StatsA = GetCustStats(*DefA);
    R.StatsB = GetCustStats(*DefB);
    R.HorsepowerDelta = R.StatsA.Horsepower - R.StatsB.Horsepower;
    R.TorqueDeltaNm = R.StatsA.PeakTorqueNm - R.StatsB.PeakTorqueNm;
    R.WeightDeltaKg = R.StatsA.CurbWeightKg - R.StatsB.CurbWeightKg;
    R.TopSpeedDeltaKmh = R.StatsA.EstimatedTopSpeedKmh - R.StatsB.EstimatedTopSpeedKmh;
    R.ZeroToHundredDeltaSec = R.StatsA.EstimatedZeroToHundredSec - R.StatsB.EstimatedZeroToHundredSec;
    R.HandlingDelta = R.StatsA.HandlingRating - R.StatsB.HandlingRating;
    R.BrakingDelta = R.StatsA.BrakingRating - R.StatsB.BrakingRating;
    R.PerformanceIndexDelta = R.StatsA.PerformanceIndex - R.StatsB.PerformanceIndex;
    return R;
}

} // namespace ApexVehicle
