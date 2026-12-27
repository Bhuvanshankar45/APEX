#include "VehicleControllerInstance.h"

namespace ApexVehicle
{

bool FVehicleControllerInstance::InitializeVehicle(const FVehicleInitParams& Params)
{
    const FVehicleDefinition* Found = FVehicleCatalog::FindById(Params.VehicleId);
    if (!Found) return false;

    BaseSpec = *Found;
    NetworkId = Params.NetworkId;
    Authority = Params.Authority;
    Customization = Params.bHasCustomProfile
        ? Params.Customization
        : FVehicleCustomizationSystem::CreateDefaultProfile(BaseSpec);
    Customization.VehicleId = BaseSpec.Id;

    ResolvedSpec = FVehicleCustomizationSystem::BuildCustomizedDefinition(BaseSpec, Customization);
    VisualAppearance = FVehicleCustomizationSystem::BuildVisualAppearance(Customization);
    MeshSet = FVehicleProceduralMeshGenerator::GenerateVehicleMeshes(ResolvedSpec, VisualAppearance);

    Physics.Initialize(ResolvedSpec, Params.StartPositionMeters, Params.StartRotation);
    RemotePresentationState = Physics.GetState();
    NetworkInterpolator.Reset();
    RemoteClockSec = 0.0;

    CameraSystem.Initialize(ResolvedSpec, Physics.GetState());
    AudioEngine.Initialize(ResolvedSpec);
    EffectsSystem.Initialize(ResolvedSpec);
    DirectInput = FVehicleInputState{};
    bInitialized = true;
    return true;
}

void FVehicleControllerInstance::SetThrottle(float ThrottleAmount)
{
    if (Authority != EVehicleControlAuthority::LocalSimulated) return;
    DirectInput.Throttle = Clamp(ThrottleAmount, 0.0f, 1.0f);
}

void FVehicleControllerInstance::SetBrake(float BrakeAmount)
{
    if (Authority != EVehicleControlAuthority::LocalSimulated) return;
    DirectInput.Brake = Clamp(BrakeAmount, 0.0f, 1.0f);
}

void FVehicleControllerInstance::SetSteering(float SteeringAmount)
{
    if (Authority != EVehicleControlAuthority::LocalSimulated) return;
    DirectInput.Steering = Clamp(SteeringAmount, -1.0f, 1.0f);
}

void FVehicleControllerInstance::SetHandbrake(bool bEngaged)
{
    if (Authority != EVehicleControlAuthority::LocalSimulated) return;
    DirectInput.bHandbrake = bEngaged;
}

void FVehicleControllerInstance::ActivateNitro(bool bActive)
{
    if (Authority != EVehicleControlAuthority::LocalSimulated) return;
    DirectInput.bNitro = bActive;
}

void FVehicleControllerInstance::ShiftUp()
{
    if (Authority != EVehicleControlAuthority::LocalSimulated) return;
    bPendingShiftUp = true;
}

void FVehicleControllerInstance::ShiftDown()
{
    if (Authority != EVehicleControlAuthority::LocalSimulated) return;
    bPendingShiftDown = true;
}

void FVehicleControllerInstance::SetTransmissionMode(ETransmissionMode Mode)
{
    Physics.SetTransmissionMode(Mode);
}

void FVehicleControllerInstance::SetControlAuthority(EVehicleControlAuthority NewAuthority)
{
    if (Authority == NewAuthority) return;
    Authority = NewAuthority;
    if (Authority == EVehicleControlAuthority::RemoteInterpolated)
    {
        // Clear local control inputs so there is zero fighting with network snapshots
        DirectInput = FVehicleInputState{};
        RemotePresentationState = Physics.GetState();
    }
    else
    {
        // Hand back control cleanly from last interpolated remote state
        Physics.ResetAtTransform(RemotePresentationState.PositionMeters, RemotePresentationState.Rotation);
    }
}

void FVehicleControllerInstance::ProcessRawDeviceInput(float DeltaTimeSec, const FRawDeviceInput& RawInput)
{
    if (Authority != EVehicleControlAuthority::LocalSimulated) return;
    DirectInput = InputProcessor.ProcessInput(DeltaTimeSec, RawInput, Physics.GetState().SpeedMs);
    if (DirectInput.bCameraCycleRequested)
    {
        CameraSystem.CycleCameraMode();
    }
}

void FVehicleControllerInstance::TickVehicle(float DeltaTimeSec)
{
    if (!bInitialized) return;

    if (Authority == EVehicleControlAuthority::LocalSimulated)
    {
        FVehicleInputState StepInput = DirectInput;
        if (bPendingShiftUp) { StepInput.bShiftUpRequested = true; bPendingShiftUp = false; }
        if (bPendingShiftDown) { StepInput.bShiftDownRequested = true; bPendingShiftDown = false; }

        Physics.Step(DeltaTimeSec, StepInput);
        const auto& PhysState = Physics.GetState();
        LastCameraOutput = CameraSystem.Update(DeltaTimeSec, PhysState);
        LastAudioState = AudioEngine.Update(DeltaTimeSec, PhysState);
        LastEffectsState = EffectsSystem.Update(DeltaTimeSec, PhysState);
    }
    else
    {
        // RemoteInterpolated: never step local rigid-body physics; advance network interpolator only
        RemoteClockSec += Clamp(DeltaTimeSec, 0.0f, 0.1f);
        if (NetworkInterpolator.HasSnapshots())
        {
            const FVehicleNetworkSnapshot Sampled = NetworkInterpolator.SampleAtTime(RemoteClockSec);
            SyncRemoteStateToPresentation(Sampled);
        }
        LastAudioState = AudioEngine.Update(DeltaTimeSec, RemotePresentationState);
        LastEffectsState = EffectsSystem.Update(DeltaTimeSec, RemotePresentationState);
    }
}

void FVehicleControllerInstance::SyncRemoteStateToPresentation(const FVehicleNetworkSnapshot& S)
{
    RemotePresentationState.PositionMeters = S.PositionMeters;
    RemotePresentationState.Rotation = S.Rotation;
    RemotePresentationState.LinearVelocityMs = S.LinearVelocityMs;
    RemotePresentationState.AngularVelocityRadSec = S.AngularVelocityRadSec;
    RemotePresentationState.SpeedMs = S.SpeedMs;
    RemotePresentationState.SpeedKmh = MsToKmh(S.SpeedMs);
    RemotePresentationState.EngineRPM = S.EngineRPM;
    RemotePresentationState.CurrentGear = S.Gear;
    RemotePresentationState.TurboBoostBar = S.TurboBoostBar;
    RemotePresentationState.NitroUnits = S.NitroRemaining * ResolvedSpec.Nitro.CapacityUnits;
    RemotePresentationState.bNitroActive = S.bNitroActive;
    RemotePresentationState.DriftAngleDeg = S.DriftAngleDeg;
    RemotePresentationState.bIsDrifting = S.bIsDrifting;
    RemotePresentationState.VisualSteerWheelAngleDeg = S.SteeringInput * 270.0f;
    RemotePresentationState.LastInput.Throttle = S.ThrottleInput;
    RemotePresentationState.LastInput.Brake = S.BrakeInput;
    RemotePresentationState.LastInput.Steering = S.SteeringInput;
    RemotePresentationState.LastInput.bHandbrake = S.bHandbrake;
    RemotePresentationState.Lighting.bHeadlightsLow = S.bHeadlightsOn;
    RemotePresentationState.Lighting.bBrakeLights = S.bBrakeLightsOn;
    RemotePresentationState.Lighting.bLeftIndicator = S.bLeftIndicator;
    RemotePresentationState.Lighting.bRightIndicator = S.bRightIndicator;
    RemotePresentationState.Lighting.bHazards = S.bHazards;
    RemotePresentationState.Damage.OverallIntegrity = S.OverallIntegrity;

    for (int w = 0; w < 4; ++w)
    {
        RemotePresentationState.Wheels[w].SteerAngleDeg = S.WheelSteerDeg[w];
        RemotePresentationState.Wheels[w].SpinAngleRad = S.WheelSpinRad[w];
        RemotePresentationState.Wheels[w].SuspensionOffsetMeters = S.WheelSuspensionOffsetM[w];
    }
}

void FVehicleControllerInstance::PushRemoteNetworkSnapshot(const FVehicleNetworkSnapshot& Snapshot)
{
    if (Authority != EVehicleControlAuthority::RemoteInterpolated) return;
    if (!NetworkInterpolator.HasSnapshots())
    {
        RemoteClockSec = Snapshot.ServerTimestampSec;
    }
    else if (Snapshot.ServerTimestampSec > RemoteClockSec + 0.35)
    {
        // Resync clock if remote stream jumped ahead significantly
        RemoteClockSec = Snapshot.ServerTimestampSec;
    }
    NetworkInterpolator.PushSnapshot(Snapshot);
}

FVehicleNetworkSnapshot FVehicleControllerInstance::ExportNetworkSnapshot(double TimestampSec) const
{
    const FVehiclePhysicsState& P = GetActivePresentationState();
    FVehicleNetworkSnapshot S;
    S.VehicleNetworkId = NetworkId;
    S.ServerTimestampSec = TimestampSec;
    S.PositionMeters = P.PositionMeters;
    S.Rotation = P.Rotation;
    S.LinearVelocityMs = P.LinearVelocityMs;
    S.AngularVelocityRadSec = P.AngularVelocityRadSec;
    S.SteeringInput = P.LastInput.Steering;
    S.ThrottleInput = P.LastInput.Throttle;
    S.BrakeInput = P.LastInput.Brake;
    S.bHandbrake = P.LastInput.bHandbrake;
    S.bNitroActive = P.bNitroActive;
    S.Gear = P.CurrentGear;
    S.EngineRPM = P.EngineRPM;
    S.TurboBoostBar = P.TurboBoostBar;
    S.NitroRemaining = Clamp(P.NitroUnits / std::max(1.0f, ResolvedSpec.Nitro.CapacityUnits), 0.0f, 1.0f);
    S.SpeedMs = P.SpeedMs;
    S.DriftAngleDeg = P.DriftAngleDeg;
    S.bIsDrifting = P.bIsDrifting;
    for (int w = 0; w < 4; ++w)
    {
        S.WheelSteerDeg[w] = P.Wheels[w].SteerAngleDeg;
        S.WheelSpinRad[w] = P.Wheels[w].SpinAngleRad;
        S.WheelSuspensionOffsetM[w] = P.Wheels[w].SuspensionOffsetMeters;
    }
    S.bHeadlightsOn = P.Lighting.bHeadlightsLow;
    S.bBrakeLightsOn = P.Lighting.bBrakeLights;
    S.bLeftIndicator = P.Lighting.bLeftIndicator;
    S.bRightIndicator = P.Lighting.bRightIndicator;
    S.bHazards = P.Lighting.bHazards;
    S.OverallIntegrity = P.Damage.OverallIntegrity;
    S.CustomizationHash = FVehicleCustomizationSystem::ComputeCustomizationHash(Customization);
    return S;
}

void FVehicleControllerInstance::ApplyCustomization(const FVehicleCustomizationProfile& Profile)
{
    Customization = Profile;
    Customization.VehicleId = BaseSpec.Id;
    ResolvedSpec = FVehicleCustomizationSystem::BuildCustomizedDefinition(BaseSpec, Customization);
    VisualAppearance = FVehicleCustomizationSystem::BuildVisualAppearance(Customization);
    MeshSet = FVehicleProceduralMeshGenerator::GenerateVehicleMeshes(ResolvedSpec, VisualAppearance);
    Physics.UpdateSpecPreservingState(ResolvedSpec);
    AudioEngine.UpdateSpec(ResolvedSpec);
    EffectsSystem.UpdateSpec(ResolvedSpec);
}

const FVehiclePhysicsState& FVehicleControllerInstance::GetActivePresentationState() const
{
    return (Authority == EVehicleControlAuthority::LocalSimulated)
        ? Physics.GetState()
        : RemotePresentationState;
}

float FVehicleControllerInstance::GetVehicleSpeed() const
{
    return GetActivePresentationState().SpeedMs;
}

float FVehicleControllerInstance::GetVehicleRPM() const
{
    return GetActivePresentationState().EngineRPM;
}

int32_t FVehicleControllerInstance::GetVehicleGear() const
{
    return GetActivePresentationState().CurrentGear;
}

FVec3 FVehicleControllerInstance::GetVehiclePosition() const
{
    return GetActivePresentationState().PositionMeters;
}

FQuat4 FVehicleControllerInstance::GetVehicleRotation() const
{
    return GetActivePresentationState().Rotation;
}

FVehicleHUDState FVehicleControllerInstance::BuildCurrentHUDState() const
{
    return HUDModel.BuildHUDState(ResolvedSpec, GetActivePresentationState(), RaceTelemetry);
}

} // namespace ApexVehicle
