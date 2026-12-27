#pragma once

/**
 * IVehicleController.h
 * Official Integration Contract between the Vehicle/Gameplay module and the
 * Multiplayer / Open-World / Race Infrastructure developer.
 *
 * Units:
 * - Position: Meters (FVec3, UE5 axes: +X Forward, +Y Right, +Z Up).
 *   Use kMetersToUE (100.0f) when mapping to Unreal Engine centimeters.
 * - Rotation: Unit Quaternion (FQuat4) / Euler Degrees (FRotator3).
 * - Speed: Meters per second (m/s) from GetVehicleSpeed() (and km/h helper).
 *
 * Multiplayer Authority Rule:
 * - LocalSimulated: Local physics solver runs and exports FVehicleNetworkSnapshot.
 * - RemoteInterpolated: Local physics is disabled; remote snapshots drive smooth
 *   Hermite + SLERP visual, wheel, audio, and VFX presentation without conflict.
 */

#include "VehicleTypes.h"
#include "../VehicleCustomization/VehicleCustomization.h"

namespace ApexVehicle
{

struct FVehicleInitParams
{
    std::string VehicleId = "supercar_apex_v10";
    uint32_t NetworkId = 0;
    EVehicleControlAuthority Authority = EVehicleControlAuthority::LocalSimulated;
    FVec3 StartPositionMeters = FVec3::Zero();
    FQuat4 StartRotation = FQuat4::Identity();
    FVehicleCustomizationProfile Customization;
    bool bHasCustomProfile = false;
};

class VEH_API IVehicleController
{
public:
    virtual ~IVehicleController() = default;

    // -------------------------------------------------------------------------
    // Required Core Integration Contract Methods
    // -------------------------------------------------------------------------

    /** Initialize or re-initialize the vehicle from catalog ID, authority, and spawn transform */
    virtual bool InitializeVehicle(const FVehicleInitParams& Params) = 0;

    /** Set normalized throttle input [0.0 .. 1.0] (ignored when Authority == RemoteInterpolated) */
    virtual void SetThrottle(float ThrottleAmount) = 0;

    /** Set normalized brake/reverse input [0.0 .. 1.0] */
    virtual void SetBrake(float BrakeAmount) = 0;

    /** Set normalized steering input [-1.0 (Left) .. +1.0 (Right)] */
    virtual void SetSteering(float SteeringAmount) = 0;

    /** Engage or release the rear handbrake */
    virtual void SetHandbrake(bool bEngaged) = 0;

    /** Activate or deactivate nitro boost */
    virtual void ActivateNitro(bool bActive) = 0;

    /** Current vehicle speed in meters/second (m/s). Multiply by 3.6 for km/h */
    virtual float GetVehicleSpeed() const = 0;

    /** Current engine RPM */
    virtual float GetVehicleRPM() const = 0;

    /** Current gear (-1 = Reverse, 0 = Neutral, 1..N = Forward gears) */
    virtual int32_t GetVehicleGear() const = 0;

    /** Current world position in meters (+X Forward, +Y Right, +Z Up) */
    virtual FVec3 GetVehiclePosition() const = 0;

    /** Current world orientation quaternion */
    virtual FQuat4 GetVehicleRotation() const = 0;

    // -------------------------------------------------------------------------
    // Companion Multiplayer & Subsystem Integration Methods
    // -------------------------------------------------------------------------

    virtual void TickVehicle(float DeltaTimeSec) = 0;

    virtual void SetControlAuthority(EVehicleControlAuthority NewAuthority) = 0;
    virtual EVehicleControlAuthority GetControlAuthority() const = 0;

    virtual void ShiftUp() = 0;
    virtual void ShiftDown() = 0;
    virtual void SetTransmissionMode(ETransmissionMode Mode) = 0;

    /** Export complete network snapshot for replication by the multiplayer developer */
    virtual FVehicleNetworkSnapshot ExportNetworkSnapshot(double TimestampSec) const = 0;

    /** Push an authoritative remote snapshot for smooth interpolated presentation */
    virtual void PushRemoteNetworkSnapshot(const FVehicleNetworkSnapshot& Snapshot) = 0;

    /** Apply visual & performance customization cleanly at runtime */
    virtual void ApplyCustomization(const FVehicleCustomizationProfile& Profile) = 0;
};

} // namespace ApexVehicle
