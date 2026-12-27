#pragma once

/**
 * VehicleGarageSystem.h
 * Complete 3D Garage & Showroom backend:
 * - 360-degree vehicle orbit inspection & turntable rotation
 * - Interior cockpit inspection camera transition
 * - Car selection, filtering, ownership & vehicle purchase economy
 * - Upgrade purchase & equip with live stat delta previews
 * - Visual & tuning customization
 * - Side-by-side vehicle comparison
 */

#include "../Vehicles/VehicleCatalog.h"
#include "../VehicleCustomization/VehicleCustomization.h"
#include <set>

namespace ApexVehicle
{

enum class EGarageOperationResult : uint8_t
{
    Success = 0,
    InsufficientCredits,
    AlreadyOwned,
    VehicleNotFound,
    VehicleNotOwned,
    InvalidParameter
};

struct FGarageShowroomCameraState
{
    float OrbitYawDeg = 35.0f;
    float OrbitPitchDeg = 14.0f;
    float ZoomDistanceMeters = 4.9f;
    float TurntableYawDeg = 0.0f;
    bool bAutoRotateTurntable = true;
    bool bInteriorInspection = false;

    FVec3 CameraPositionMeters = FVec3::Zero();
    FQuat4 CameraRotation = FQuat4::Identity();
    float FieldOfViewDeg = 52.0f;
};

struct FVehicleComparisonResult
{
    std::string VehicleAId;
    std::string VehicleBId;
    FVehiclePerformanceStats StatsA;
    FVehiclePerformanceStats StatsB;

    float HorsepowerDelta = 0.0f;       // A - B
    float TorqueDeltaNm = 0.0f;
    float WeightDeltaKg = 0.0f;
    float TopSpeedDeltaKmh = 0.0f;
    float ZeroToHundredDeltaSec = 0.0f; // Negative means A is faster
    float HandlingDelta = 0.0f;
    float BrakingDelta = 0.0f;
    int32_t PerformanceIndexDelta = 0;
};

class VEH_API FVehicleGarageSystem
{
public:
    FVehicleGarageSystem(int32_t StartingCredits = 250000);

    // Economy & Ownership
    int32_t GetCredits() const { return Credits; }
    void AddCredits(int32_t Amount);
    bool IsVehicleOwned(const std::string& VehicleId) const;
    EGarageOperationResult PurchaseVehicle(const std::string& VehicleId);

    // Selection & Filtering
    EGarageOperationResult SelectVehicle(const std::string& VehicleId);
    std::string GetSelectedVehicleId() const { return SelectedVehicleId; }
    const FVehicleDefinition& GetSelectedBaseDefinition() const;
    FVehicleDefinition GetSelectedCustomizedDefinition() const;
    FVehicleCustomizationProfile& GetProfileForVehicle(const std::string& VehicleId);
    const FVehicleCustomizationProfile& GetSelectedProfile() const;

    // 3D Showroom Camera & Turntable & Interior Inspection
    void OrbitCamera(float DeltaYawDeg, float DeltaPitchDeg);
    void ZoomCamera(float DeltaMeters);
    void RotateTurntable(float DeltaYawDeg);
    void SetAutoRotateTurntable(bool bEnabled);
    void SetInteriorInspection(bool bEnterInterior);
    void UpdateShowroom(float DeltaTimeSec);
    const FGarageShowroomCameraState& GetShowroomState() const { return Showroom; }

    // Upgrades & Customization Purchases
    EGarageOperationResult PurchaseEngineUpgrade(EUpgradeStage Stage);
    EGarageOperationResult PurchaseTurboUpgrade(EUpgradeStage Stage);
    EGarageOperationResult PurchaseBrakeUpgrade(EUpgradeStage Stage);
    EGarageOperationResult PurchaseTransmissionUpgrade(EUpgradeStage Stage);
    EGarageOperationResult PurchaseSuspensionUpgrade(EUpgradeStage Stage);
    EGarageOperationResult PurchaseBodyKit(EBodyKitType Kit);
    EGarageOperationResult PurchaseSpoiler(ESpoilerType Spoiler);
    EGarageOperationResult PurchaseTireCompound(ETireCompound Compound);
    EGarageOperationResult PurchaseExhaust(EExhaustType Exhaust);

    // Direct visual & tuning edits
    void SetPaint(const FColor4& Primary, const FColor4& Secondary, EPaintFinish Finish);
    void SetRimStyle(ERimStyle Style, const FColor4& Color, float SizeInches);
    void SetDecal(EDecalStyle Style, const FColor4& Color);
    void SetNeon(bool bEnabled, const FColor4& Color);
    void SetWindowTint(float Opacity);
    void SetSuspensionSetup(float RideHeightMm, float FrontCamberDeg, float RearCamberDeg, float SpringScale, float DamperScale);
    void SetPerformanceTuning(float FinalDriveScale, float BrakeBiasFront, float DiffLock, float TirePressurePSI, float RearWingAngleDeg);

    // Dynamic Stats & Comparison
    FVehiclePerformanceStats ComputeSelectedStats() const;
    FVehiclePerformanceStats PreviewUpgradeStats(EUpgradeStage Engine, EUpgradeStage Turbo, EUpgradeStage Brakes, EUpgradeStage Trans, EUpgradeStage Susp) const;
    FVehicleComparisonResult CompareVehicles(const std::string& VehicleAId, const std::string& VehicleBId) const;

private:
    int32_t Credits = 0;
    std::set<std::string> OwnedVehicles;
    std::map<std::string, FVehicleCustomizationProfile> Profiles;
    std::string SelectedVehicleId;

    FGarageShowroomCameraState Showroom;
    float TargetOrbitYaw = 35.0f;
    float TargetOrbitPitch = 14.0f;
    float TargetZoom = 4.9f;
    float InteriorBlendAlpha = 0.0f;
};

} // namespace ApexVehicle
