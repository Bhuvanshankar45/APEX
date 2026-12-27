#pragma once

/**
 * VehicleControllerInstance.h
 * Full concrete implementation of IVehicleController combining:
 * - Vehicles (Catalog + Procedural Interior/Exterior Mesh)
 * - VehiclePhysics (Sub-stepped solver)
 * - VehicleControllers (Input processor & FFB/haptics)
 * - VehicleCameras (5-mode camera rig)
 * - VehicleAudio (Procedural & parameter audio engine)
 * - VehicleEffects (Niagara/VFX frame state)
 * - VehicleCustomization (Visual + performance build)
 * - VehicleUI (Racing HUD & Mini-map integration)
 * - VehicleIntegration (Authority-isolated multiplayer snapshot sync)
 */

#include "IVehicleController.h"
#include "VehicleNetworkSync.h"
#include "../Vehicles/VehicleCatalog.h"
#include "../Vehicles/VehicleProceduralMesh.h"
#include "../VehiclePhysics/VehiclePhysicsSolver.h"
#include "../VehicleControllers/VehicleInputProcessor.h"
#include "../VehicleCameras/VehicleCameraSystem.h"
#include "../VehicleAudio/VehicleAudioEngine.h"
#include "../VehicleEffects/VehicleEffectsSystem.h"
#include "../VehicleUI/VehicleHUDModel.h"

namespace ApexVehicle
{

class VEH_API FVehicleControllerInstance : public IVehicleController
{
public:
    bool InitializeVehicle(const FVehicleInitParams& Params) override;

    void SetThrottle(float ThrottleAmount) override;
    void SetBrake(float BrakeAmount) override;
    void SetSteering(float SteeringAmount) override;
    void SetHandbrake(bool bEngaged) override;
    void ActivateNitro(bool bActive) override;

    float GetVehicleSpeed() const override;
    float GetVehicleRPM() const override;
    int32_t GetVehicleGear() const override;
    FVec3 GetVehiclePosition() const override;
    FQuat4 GetVehicleRotation() const override;

    void TickVehicle(float DeltaTimeSec) override;

    void SetControlAuthority(EVehicleControlAuthority NewAuthority) override;
    EVehicleControlAuthority GetControlAuthority() const override { return Authority; }

    void ShiftUp() override;
    void ShiftDown() override;
    void SetTransmissionMode(ETransmissionMode Mode) override;

    FVehicleNetworkSnapshot ExportNetworkSnapshot(double TimestampSec) const override;
    void PushRemoteNetworkSnapshot(const FVehicleNetworkSnapshot& Snapshot) override;
    void ApplyCustomization(const FVehicleCustomizationProfile& Profile) override;

    // Direct subsystem access for UE5 Pawn/Components & standalone tests
    void ProcessRawDeviceInput(float DeltaTimeSec, const FRawDeviceInput& RawInput);
    void SetRaceTelemetry(const FRaceTelemetryInput& Telemetry) { RaceTelemetry = Telemetry; }

    const FVehicleDefinition& GetBaseSpec() const { return BaseSpec; }
    const FVehicleDefinition& GetResolvedSpec() const { return ResolvedSpec; }
    const FVehicleCustomizationProfile& GetCustomization() const { return Customization; }
    const FVehicleVisualAppearance& GetVisualAppearance() const { return VisualAppearance; }
    const FVehicleCompleteMeshSet& GetMeshSet() const { return MeshSet; }

    FVehiclePhysicsSolver& GetPhysics() { return Physics; }
    const FVehiclePhysicsSolver& GetPhysics() const { return Physics; }
    FVehicleInputProcessor& GetInputProcessor() { return InputProcessor; }
    FVehicleCameraSystem& GetCameraSystem() { return CameraSystem; }
    FVehicleAudioEngine& GetAudioEngine() { return AudioEngine; }
    FVehicleEffectsSystem& GetEffectsSystem() { return EffectsSystem; }
    FVehicleHUDModel& GetHUDModel() { return HUDModel; }

    const FCameraOutputState& GetLastCameraOutput() const { return LastCameraOutput; }
    const FVehicleAudioFrameState& GetLastAudioState() const { return LastAudioState; }
    const FVehicleEffectsFrameState& GetLastEffectsState() const { return LastEffectsState; }
    FVehicleHUDState BuildCurrentHUDState() const;
    const FVehiclePhysicsState& GetActivePresentationState() const;

private:
    void SyncRemoteStateToPresentation(const FVehicleNetworkSnapshot& Snap);

    uint32_t NetworkId = 0;
    EVehicleControlAuthority Authority = EVehicleControlAuthority::LocalSimulated;
    bool bInitialized = false;

    FVehicleDefinition BaseSpec;
    FVehicleDefinition ResolvedSpec;
    FVehicleCustomizationProfile Customization;
    FVehicleVisualAppearance VisualAppearance;
    FVehicleCompleteMeshSet MeshSet;

    FVehicleInputState DirectInput;
    bool bPendingShiftUp = false;
    bool bPendingShiftDown = false;

    FVehiclePhysicsSolver Physics;
    FVehiclePhysicsState RemotePresentationState;
    FVehicleNetworkInterpolator NetworkInterpolator;
    double RemoteClockSec = 0.0;

    FVehicleInputProcessor InputProcessor;
    FVehicleCameraSystem CameraSystem;
    FVehicleAudioEngine AudioEngine;
    FVehicleEffectsSystem EffectsSystem;
    FVehicleHUDModel HUDModel;
    FRaceTelemetryInput RaceTelemetry;

    FCameraOutputState LastCameraOutput;
    FVehicleAudioFrameState LastAudioState;
    FVehicleEffectsFrameState LastEffectsState;
};

} // namespace ApexVehicle
