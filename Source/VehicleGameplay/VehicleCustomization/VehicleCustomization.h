#pragma once

/**
 * VehicleCustomization.h
 * Complete visual and performance customization + tuning system.
 * Every visual option feeds directly into mesh/material descriptors, and every upgrade/tuning
 * option feeds directly into a resolved FVehicleDefinition used by the physics solver.
 */

#include "../Vehicles/VehicleDefinition.h"

namespace ApexVehicle
{

struct FVehicleCustomizationProfile
{
    std::string VehicleId;

    // Visual Customization
    FColor4 PrimaryPaint = FColor4(0.88f, 0.12f, 0.10f, 1.0f);
    FColor4 SecondaryPaint = FColor4(0.12f, 0.12f, 0.14f, 1.0f);
    EPaintFinish PaintFinish = EPaintFinish::GlossMetallic;
    EBodyKitType BodyKit = EBodyKitType::Stock;
    ESpoilerType Spoiler = ESpoilerType::None;
    ERimStyle RimStyle = ERimStyle::StockFiveSpoke;
    FColor4 RimColor = FColor4(0.75f, 0.77f, 0.80f, 1.0f);
    float RimSizeInches = 19.0f; // 17..22
    ETireCompound TireCompound = ETireCompound::Sport;
    EExhaustType ExhaustType = EExhaustType::StockSingle;
    EDecalStyle DecalStyle = EDecalStyle::None;
    FColor4 DecalColor = FColor4(1.0f, 1.0f, 1.0f, 1.0f);
    bool bNeonEnabled = false;
    FColor4 NeonColor = FColor4(0.0f, 0.85f, 1.0f, 1.0f);
    float WindowTintOpacity = 0.35f; // 0.0 (clear) .. 0.95 (limo)

    // Suspension visual & physical adjustments
    float RideHeightOffsetMm = 0.0f;  // [-35 .. +25] mm
    float FrontCamberDeg = -1.2f;     // [-6.0 .. 0.0] deg
    float RearCamberDeg = -1.5f;      // [-6.0 .. 0.0] deg
    float SpringStiffnessScale = 1.0f;// [0.75 .. 1.45]
    float DamperStiffnessScale = 1.0f;// [0.75 .. 1.45]

    // Performance Upgrades
    EUpgradeStage EngineUpgrade = EUpgradeStage::Stock;
    EUpgradeStage TurboUpgrade = EUpgradeStage::Stock;
    EUpgradeStage BrakeUpgrade = EUpgradeStage::Stock;
    EUpgradeStage TransmissionUpgrade = EUpgradeStage::Stock;
    EUpgradeStage SuspensionUpgrade = EUpgradeStage::Stock;

    // Fine Performance Tuning
    float FinalDriveScale = 1.0f;     // [0.80 .. 1.25] (lower = higher top speed, higher = faster accel)
    float BrakeBiasFront = 0.64f;     // [0.45 .. 0.78]
    float DifferentialLock = 0.50f;   // [0.10 .. 1.00]
    float TirePressurePSI = 32.0f;    // [24.0 .. 42.0]
    float RearWingAngleDeg = 12.0f;   // [0.0 .. 30.0]
};

/** Material & visual appearance descriptor pushed to UE5 Dynamic Material Instances */
struct FVehicleVisualAppearance
{
    FColor4 BodyColor;
    FColor4 SecondaryColor;
    float Metallic = 0.6f;
    float Roughness = 0.18f;
    float ClearCoat = 1.0f;
    float Pearlescence = 0.0f;

    EBodyKitType BodyKit = EBodyKitType::Stock;
    ESpoilerType Spoiler = ESpoilerType::None;
    ERimStyle RimStyle = ERimStyle::StockFiveSpoke;
    FColor4 RimColor;
    float RimRadiusScale = 1.0f;
    ETireCompound TireCompound = ETireCompound::Sport;
    EExhaustType ExhaustType = EExhaustType::StockSingle;
    EDecalStyle DecalStyle = EDecalStyle::None;
    FColor4 DecalColor;
    bool bNeonEnabled = false;
    FColor4 NeonColor;
    float WindowTintOpacity = 0.35f;
    float RideHeightOffsetMeters = 0.0f;
    float FrontCamberDeg = -1.2f;
    float RearCamberDeg = -1.5f;
    float CaliperColorR = 0.85f;
    float CaliperColorG = 0.10f;
    float CaliperColorB = 0.10f;
};

class VEH_API FVehicleCustomizationSystem
{
public:
    static FVehicleCustomizationProfile CreateDefaultProfile(const FVehicleDefinition& BaseDef);

    /** Applies all upgrades, tire compound, aero bodykit/spoiler, suspension, and tuning to produce final physics spec */
    static FVehicleDefinition BuildCustomizedDefinition(
        const FVehicleDefinition& BaseDef,
        const FVehicleCustomizationProfile& Profile);

    /** Computes exact visual material & attachment parameters */
    static FVehicleVisualAppearance BuildVisualAppearance(const FVehicleCustomizationProfile& Profile);

    /** Deterministic 64-bit hash so network peers detect visual customization changes */
    static uint64_t ComputeCustomizationHash(const FVehicleCustomizationProfile& Profile);

    /** Cost in garage credits for a given upgrade stage or part */
    static int32_t GetUpgradeStageCost(EUpgradeStage Stage, int32_t BaseCarPrice);
    static int32_t GetBodyKitCost(EBodyKitType Kit);
    static int32_t GetSpoilerCost(ESpoilerType Spoiler);
    static int32_t GetTireCompoundCost(ETireCompound Compound);
    static int32_t GetExhaustCost(EExhaustType Exhaust);

    /** Simple JSON serialization for saving/loading builds */
    static std::string SerializeToJson(const FVehicleCustomizationProfile& Profile);
    static bool DeserializeFromJson(const std::string& Json, FVehicleCustomizationProfile& OutProfile);
};

} // namespace ApexVehicle
