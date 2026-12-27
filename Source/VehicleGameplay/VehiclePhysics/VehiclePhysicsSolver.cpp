#include "VehiclePhysicsSolver.h"

namespace ApexVehicle
{

namespace
{

constexpr float kFixedSubstepDt = 1.0f / 120.0f;

float SmoothSign(float V, float Eps = 0.1f)
{
    return V / (std::abs(V) + Eps);
}

/** Pacejka-like Magic Formula curve with controlled high-slip drift retention */
float EvaluateTireCurve(float NormalizedSlip, float PeakMu, float DriftRetention)
{
    const float AbsS = std::abs(NormalizedSlip);
    const float SignS = (NormalizedSlip >= 0.0f) ? 1.0f : -1.0f;
    if (AbsS < 1e-5f) return 0.0f;

    // Peaks around NormalizedSlip == 1.0, then transitions smoothly toward DriftRetention * PeakMu
    constexpr float B = 1.65f;
    constexpr float C = 1.45f;
    const float BaseCurve = std::sin(C * std::atan(B * AbsS));
    const float HighSlipBlend = SmoothStep((AbsS - 1.2f) / 2.2f);
    const float EffectiveFactor = Lerp(BaseCurve, DriftRetention, HighSlipBlend * 0.78f);
    return SignS * PeakMu * EffectiveFactor;
}

} // namespace

float FVehiclePhysicsSolver::GetSurfaceFrictionMultiplier(ESurfaceType Surface)
{
    switch (Surface)
    {
    case ESurfaceType::Asphalt:    return 1.00f;
    case ESurfaceType::WetAsphalt: return 0.76f;
    case ESurfaceType::Curb:       return 0.90f;
    case ESurfaceType::Gravel:     return 0.66f;
    case ESurfaceType::Dirt:       return 0.60f;
    case ESurfaceType::Ice:        return 0.28f;
    }
    return 1.00f;
}

float FVehiclePhysicsSolver::GetSurfaceRollingResistanceMultiplier(ESurfaceType Surface)
{
    switch (Surface)
    {
    case ESurfaceType::Asphalt:    return 1.00f;
    case ESurfaceType::WetAsphalt: return 1.20f;
    case ESurfaceType::Curb:       return 1.35f;
    case ESurfaceType::Gravel:     return 2.60f;
    case ESurfaceType::Dirt:       return 3.10f;
    case ESurfaceType::Ice:        return 0.85f;
    }
    return 1.00f;
}

void FVehiclePhysicsSolver::Initialize(const FVehicleDefinition& InSpec, const FVec3& StartPosMeters, const FQuat4& StartRot)
{
    Spec = InSpec;
    ResetAtTransform(StartPosMeters, StartRot);
}

void FVehiclePhysicsSolver::UpdateSpecPreservingState(const FVehicleDefinition& NewSpec)
{
    const float OldMaxNitro = std::max(1.0f, Spec.Nitro.CapacityUnits);
    const float NitroRatio = Clamp(State.NitroUnits / OldMaxNitro, 0.0f, 1.0f);
    Spec = NewSpec;
    State.NitroUnits = NitroRatio * Spec.Nitro.CapacityUnits;
    State.EngineRPM = Clamp(State.EngineRPM, Spec.Engine.IdleRPM, Spec.Engine.RevLimiterRPM);
}

void FVehiclePhysicsSolver::ResetAtTransform(const FVec3& PosMeters, const FQuat4& Rot)
{
    State = FVehiclePhysicsState{};
    State.PositionMeters = PosMeters;
    State.Rotation = Rot.Normalized();
    State.EngineRPM = Spec.Engine.IdleRPM;
    State.CurrentGear = 1;
    State.NitroUnits = Spec.Nitro.CapacityUnits;
    State.Lighting.bInteriorDashLights = true;
    SmoothedSteerInput = 0.0f;
    PreviousThrottle = 0.0f;
    PreviousTurboBoost = 0.0f;
    PrevForwardVelMs = 0.0f;
    PrevLateralVelMs = 0.0f;
    State.Damage.Reset();

    for (auto& W : State.Wheels)
    {
        W.bGrounded = true;
        W.Compression = 0.5f;
        W.NormalLoadNewtons = (Spec.Chassis.MassKg * kGravity) * 0.25f;
    }
}

void FVehiclePhysicsSolver::RepairAllDamage()
{
    State.Damage.Reset();
}

void FVehiclePhysicsSolver::Step(float DeltaTimeSec, const FVehicleInputState& Input)
{
    const float ClampedDt = Clamp(DeltaTimeSec, 0.0f, 0.1f);
    if (ClampedDt <= 0.0f) return;

    // Reset per-frame transient event flags (events accumulate across substeps this frame)
    State.Events.bGearShifted = false;
    State.Events.bBlowOffValveTriggered = false;
    State.Events.bExhaustBackfireTriggered = false;
    State.Events.bCollisionThisFrame = false;

    UpdateLighting(ClampedDt, Input);

    const int NumSteps = std::max(1, static_cast<int>(std::ceil(ClampedDt / kFixedSubstepDt)));
    const float SubDt = ClampedDt / static_cast<float>(NumSteps);
    for (int s = 0; s < NumSteps; ++s)
    {
        StepSubstep(SubDt, Input);
    }

    State.LastInput = Input;
}

void FVehiclePhysicsSolver::UpdateLighting(float Dt, const FVehicleInputState& Input)
{
    if (Input.bToggleHeadlightsRequested && !bPrevToggleHead)
    {
        State.Lighting.bHeadlightsLow = !State.Lighting.bHeadlightsLow;
        if (!State.Lighting.bHeadlightsLow) State.Lighting.bHeadlightsHigh = false;
    }
    if (Input.bToggleHighBeamRequested && !bPrevToggleHigh)
    {
        if (!State.Lighting.bHeadlightsLow) State.Lighting.bHeadlightsLow = true;
        State.Lighting.bHeadlightsHigh = !State.Lighting.bHeadlightsHigh;
    }
    if (Input.bLeftIndicatorRequested && !bPrevLeftInd)
    {
        State.Lighting.bLeftIndicator = !State.Lighting.bLeftIndicator;
        if (State.Lighting.bLeftIndicator) State.Lighting.bRightIndicator = false;
        State.Lighting.bHazards = false;
    }
    if (Input.bRightIndicatorRequested && !bPrevRightInd)
    {
        State.Lighting.bRightIndicator = !State.Lighting.bRightIndicator;
        if (State.Lighting.bRightIndicator) State.Lighting.bLeftIndicator = false;
        State.Lighting.bHazards = false;
    }
    if (Input.bHazardLightsRequested && !bPrevHazard)
    {
        State.Lighting.bHazards = !State.Lighting.bHazards;
    }

    bPrevToggleHead = Input.bToggleHeadlightsRequested;
    bPrevToggleHigh = Input.bToggleHighBeamRequested;
    bPrevLeftInd = Input.bLeftIndicatorRequested;
    bPrevRightInd = Input.bRightIndicatorRequested;
    bPrevHazard = Input.bHazardLightsRequested;

    if (State.Lighting.bLeftIndicator || State.Lighting.bRightIndicator || State.Lighting.bHazards)
    {
        State.Lighting.IndicatorTimer += Dt;
        if (State.Lighting.IndicatorTimer >= 0.42f)
        {
            State.Lighting.IndicatorTimer = 0.0f;
            State.Lighting.bIndicatorBlinkOn = !State.Lighting.bIndicatorBlinkOn;
        }
    }
    else
    {
        State.Lighting.IndicatorTimer = 0.0f;
        State.Lighting.bIndicatorBlinkOn = false;
    }

    const float BrakeSignal = (State.CurrentGear == -1) ? 0.0f : Input.Brake;
    State.Lighting.bBrakeLights = (BrakeSignal > 0.05f) || Input.bHandbrake;
    State.Lighting.BrakeLightIntensity = State.Lighting.bBrakeLights ? Clamp(std::max(BrakeSignal, Input.bHandbrake ? 0.85f : 0.0f), 0.2f, 1.0f) : 0.0f;
    State.Lighting.bReverseLights = (State.CurrentGear == -1);
}

void FVehiclePhysicsSolver::ProcessTransmission(float Dt, const FVehicleInputState& Input, float ForwardSpeedMs)
{
    if (Input.bToggleTransmissionRequested && !bPrevToggleTrans)
    {
        State.TransmissionMode = (State.TransmissionMode == ETransmissionMode::Automatic)
            ? ETransmissionMode::Manual
            : ETransmissionMode::Automatic;
    }
    bPrevToggleTrans = Input.bToggleTransmissionRequested;

    const int32_t MaxGear = static_cast<int32_t>(Spec.Transmission.ForwardGearRatios.size());
    const float DamageShiftPenalty = 1.0f + State.Damage.GetZone(EDamageZone::Transmission) * 1.25f;

    if (State.bIsShifting)
    {
        State.ShiftTimerSec -= Dt;
        if (State.ShiftTimerSec <= 0.0f)
        {
            State.bIsShifting = false;
            State.ShiftTimerSec = 0.0f;
        }
    }

    auto BeginShift = [&](int32_t TargetGear) {
        if (TargetGear == State.CurrentGear) return;
        TargetGear = std::max(-1, std::min(MaxGear, TargetGear));
        if (TargetGear == State.CurrentGear) return;

        const bool bUpshift = (TargetGear > State.CurrentGear);
        State.CurrentGear = TargetGear;
        State.bIsShifting = true;
        State.ShiftTimerSec = Spec.Transmission.ShiftTimeSec * DamageShiftPenalty;
        State.Events.bGearShifted = true;
        State.Events.NewGear = TargetGear;
        State.Events.bShiftWasUpshift = bUpshift;
    };

    const bool bShiftUpEdge = Input.bShiftUpRequested && !bPrevShiftUp;
    const bool bShiftDownEdge = Input.bShiftDownRequested && !bPrevShiftDown;
    bPrevShiftUp = Input.bShiftUpRequested;
    bPrevShiftDown = Input.bShiftDownRequested;

    if (State.TransmissionMode == ETransmissionMode::Manual)
    {
        if (bShiftUpEdge && !State.bIsShifting)
        {
            BeginShift(State.CurrentGear + 1);
        }
        else if (bShiftDownEdge && !State.bIsShifting)
        {
            BeginShift(State.CurrentGear - 1);
        }
        return;
    }

    // Automatic transmission logic (including seamless Reverse <-> Drive)
    if (State.CurrentGear == 0)
    {
        BeginShift(1);
        return;
    }

    if (State.CurrentGear == -1)
    {
        // Exit reverse when player taps throttle and speed is near 0 or moving forward
        if (Input.Throttle > 0.12f && ForwardSpeedMs > -1.2f)
        {
            BeginShift(1);
        }
        return;
    }

    // Enter reverse when nearly stopped and holding brake with no throttle
    if (State.CurrentGear == 1 && ForwardSpeedMs < 0.8f && Input.Brake > 0.25f && Input.Throttle < 0.05f)
    {
        BeginShift(-1);
        return;
    }

    if (!State.bIsShifting)
    {
        const float UpshiftRPM = Spec.Engine.RedlineRPM * Spec.Transmission.AutoUpshiftRPMRatio;
        const float DownshiftRPM = Spec.Engine.RedlineRPM *
            ((Input.Throttle > 0.85f) ? (Spec.Transmission.AutoDownshiftRPMRatio + 0.16f) : Spec.Transmission.AutoDownshiftRPMRatio);

        // Require actual road speed to reach at least 78% of this gear's upshift speed so wheelspin doesn't trigger false upshifts
        const float GearRatio = (State.CurrentGear >= 1 && State.CurrentGear <= MaxGear)
            ? Spec.Transmission.ForwardGearRatios[State.CurrentGear - 1]
            : 1.0f;
        const float ExpectedUpshiftRoadMs = (UpshiftRPM * (2.0f * kPi / 60.0f)) * Spec.Tires.RadiusMeters /
                                            std::max(0.5f, GearRatio * Spec.Transmission.FinalDriveRatio);

        if (State.EngineRPM >= UpshiftRPM &&
            ForwardSpeedMs >= ExpectedUpshiftRoadMs * 0.78f &&
            State.CurrentGear < MaxGear &&
            Input.Throttle > 0.15f)
        {
            BeginShift(State.CurrentGear + 1);
        }
        else if (State.EngineRPM <= DownshiftRPM && State.CurrentGear > 1 && ForwardSpeedMs > 3.5f)
        {
            BeginShift(State.CurrentGear - 1);
        }
    }
}

void FVehiclePhysicsSolver::StepSubstep(float Dt, const FVehicleInputState& Input)
{
    State.SimulationTimeSec += Dt;
    ABSPhaseTimer += Dt;
    BackfireCooldownSec = std::max(0.0f, BackfireCooldownSec - Dt);

    const float Throttle = Clamp(Input.Throttle, 0.0f, 1.0f);
    const float Brake = Clamp(Input.Brake, 0.0f, 1.0f);
    const float RawSteer = Clamp(Input.Steering, -1.0f, 1.0f);

    const FVec3 LocalVel = State.Rotation.UnrotateVector(State.LinearVelocityMs);
    const float ForwardSpeed = LocalVel.X;
    const float LateralSpeed = LocalVel.Y;
    const float TotalSpeed = State.LinearVelocityMs.Size();

    State.ForwardSpeedMs = ForwardSpeed;
    State.LateralSpeedMs = LateralSpeed;
    State.SpeedMs = TotalSpeed;
    State.SpeedKmh = MsToKmh(TotalSpeed);

    // Local accelerations for weight transfer
    const float RawAx = (ForwardSpeed - PrevForwardVelMs) / Dt;
    const float RawAy = (LateralSpeed - PrevLateralVelMs) / Dt;
    PrevForwardVelMs = ForwardSpeed;
    PrevLateralVelMs = LateralSpeed;

    State.LocalAccelerationMs2.X = Lerp(State.LocalAccelerationMs2.X, Clamp(RawAx, -30.0f, 30.0f), Clamp(Dt * 18.0f, 0.0f, 1.0f));
    State.LocalAccelerationMs2.Y = Lerp(State.LocalAccelerationMs2.Y, Clamp(RawAy, -35.0f, 35.0f), Clamp(Dt * 18.0f, 0.0f, 1.0f));

    // Steering with speed-sensitive reduction + damage alignment pull
    const float SpeedNorm = Clamp(TotalSpeed / KmhToMs(260.0f), 0.0f, 1.0f);
    const float SpeedSteerLimit = Lerp(1.0f, 1.0f - Assists.SpeedSensitiveSteering * 0.62f, SpeedNorm);
    const float TargetSteer = Clamp(RawSteer * SpeedSteerLimit + State.Damage.SteeringPullBias, -1.0f, 1.0f);
    SmoothedSteerInput = MoveTowards(SmoothedSteerInput, TargetSteer, Dt * 7.5f);
    State.VisualSteerWheelAngleDeg = SmoothedSteerInput * 270.0f;

    // Drift angle & stability assist
    if (TotalSpeed > 3.0f)
    {
        State.DriftAngleDeg = std::atan2(LateralSpeed, std::abs(ForwardSpeed) + 0.5f) * kRadToDeg;
    }
    else
    {
        State.DriftAngleDeg = 0.0f;
    }
    State.bIsDrifting = (std::abs(State.DriftAngleDeg) > 10.5f && TotalSpeed > 7.5f);
    if (State.bIsDrifting)
    {
        State.CurrentDriftDurationSec += Dt;
        State.SessionDriftScore += std::abs(State.DriftAngleDeg) * (TotalSpeed * 0.08f) * Dt;
    }
    else
    {
        State.CurrentDriftDurationSec = 0.0f;
    }

    // Transmission update
    ProcessTransmission(Dt, Input, ForwardSpeed);

    // Reverse throttle/brake swap in Automatic Reverse
    float EffectiveThrottle = Throttle;
    float EffectiveBrake = Brake;
    if (State.TransmissionMode == ETransmissionMode::Automatic && State.CurrentGear == -1)
    {
        EffectiveThrottle = Brake;
        EffectiveBrake = Throttle;
    }

    // Turbocharger spool & blow-off valve (holds boost cleanly across quick shifts; vents on throttle lift)
    if (Spec.Turbo.bEquipped)
    {
        const float FullBoostRPM = Spec.Turbo.MinSpoolRPM + (Spec.Engine.RedlineRPM - Spec.Turbo.MinSpoolRPM) * 0.42f;
        const float RPMFactor = Clamp((State.EngineRPM - Spec.Turbo.MinSpoolRPM) / std::max(400.0f, FullBoostRPM - Spec.Turbo.MinSpoolRPM), 0.0f, 1.0f);

        if (State.bIsShifting && EffectiveThrottle > 0.25f)
        {
            // Minimal pressure drop during fast gear shift
            State.TurboBoostBar = MoveTowards(State.TurboBoostBar, 0.0f, Spec.Turbo.SpoolRatePerSec * 0.25f * Dt);
        }
        else
        {
            const float TargetBoost = (EffectiveThrottle > 0.25f)
                ? Spec.Turbo.MaxBoostBar * RPMFactor * EffectiveThrottle
                : 0.0f;

            if (TargetBoost > State.TurboBoostBar)
            {
                State.TurboBoostBar = MoveTowards(State.TurboBoostBar, TargetBoost, Spec.Turbo.SpoolRatePerSec * Dt);
            }
            else
            {
                if (PreviousTurboBoost > 0.45f && EffectiveThrottle < 0.1f && PreviousThrottle > 0.35f)
                {
                    State.Events.bBlowOffValveTriggered = true;
                }
                State.TurboBoostBar = MoveTowards(State.TurboBoostBar, 0.0f, Spec.Turbo.SpoolRatePerSec * 1.9f * Dt);
            }
        }
        PreviousTurboBoost = State.TurboBoostBar;
    }
    else
    {
        State.TurboBoostBar = 0.0f;
    }

    // Exhaust backfire pop on high-RPM throttle lift
    if (PreviousThrottle > 0.55f && EffectiveThrottle < 0.08f &&
        State.EngineRPM > Spec.Engine.RedlineRPM * 0.62f && BackfireCooldownSec <= 0.0f)
    {
        State.Events.bExhaustBackfireTriggered = true;
        BackfireCooldownSec = 0.35f;
    }
    PreviousThrottle = EffectiveThrottle;

    // Nitro boost management
    const bool bCanUseNitro = Spec.Nitro.bEquipped && Input.bNitro && State.NitroUnits > 1.0f && EffectiveThrottle > 0.1f && State.CurrentGear > 0;
    State.bNitroActive = bCanUseNitro;
    if (State.bNitroActive)
    {
        State.NitroUnits = std::max(0.0f, State.NitroUnits - Spec.Nitro.ConsumptionPerSec * Dt);
    }
    else if (Spec.Nitro.bEquipped)
    {
        const float DriftBonus = State.bIsDrifting ? 2.2f : 1.0f;
        State.NitroUnits = std::min(Spec.Nitro.CapacityUnits, State.NitroUnits + Spec.Nitro.RechargePerSec * DriftBonus * Dt);
    }

    // Compute gear ratio & engine RPM coupling
    float GearRatio = 0.0f;
    if (State.CurrentGear == -1)
    {
        GearRatio = Spec.Transmission.ReverseGearRatio;
    }
    else if (State.CurrentGear > 0 && State.CurrentGear <= static_cast<int32_t>(Spec.Transmission.ForwardGearRatios.size()))
    {
        GearRatio = Spec.Transmission.ForwardGearRatios[State.CurrentGear - 1];
    }
    const float TotalDriveRatio = GearRatio * Spec.Transmission.FinalDriveRatio;

    // Average angular velocity of driven wheels
    auto IsWheelDriven = [&](int Idx) -> bool {
        if (Spec.Drivetrain == EDrivetrainType::AWD) return true;
        if (Spec.Drivetrain == EDrivetrainType::FWD) return (Idx == 0 || Idx == 1);
        return (Idx == 2 || Idx == 3);
    };

    float DrivenOmegaSum = 0.0f;
    int DrivenCount = 0;
    for (int w = 0; w < 4; ++w)
    {
        if (IsWheelDriven(w))
        {
            DrivenOmegaSum += State.Wheels[w].AngularVelocityRadPerSec;
            ++DrivenCount;
        }
    }
    const float AvgDrivenOmega = (DrivenCount > 0) ? (DrivenOmegaSum / static_cast<float>(DrivenCount)) : 0.0f;

    // Engine torque calculation with soft rev limiter taper above RedlineRPM
    const float EngineDamageScale = 1.0f - State.Damage.GetZone(EDamageZone::Engine) * 0.45f;
    const float BaseEngineTorque = Spec.Engine.SampleTorqueNm(State.EngineRPM);
    const float BoostMul = 1.0f + State.TurboBoostBar * Spec.Turbo.BoostTorqueScale;
    const float NitroMul = State.bNitroActive ? Spec.Nitro.PowerMultiplier : 1.0f;
    const float RevLimitAlpha = Clamp((State.EngineRPM - Spec.Engine.RedlineRPM) /
                                      std::max(50.0f, Spec.Engine.RevLimiterRPM - Spec.Engine.RedlineRPM), 0.0f, 1.0f);
    const float RevLimitCut = Lerp(1.0f, 0.10f, RevLimitAlpha);
    const float ShiftCut = State.bIsShifting ? 0.12f : 1.0f;

    float EngineTorque = 0.0f;
    if (EffectiveThrottle > 0.02f)
    {
        EngineTorque = BaseEngineTorque * EffectiveThrottle * BoostMul * NitroMul * EngineDamageScale * RevLimitCut * ShiftCut;
    }
    else
    {
        const float RPMFrac = Clamp((State.EngineRPM - Spec.Engine.IdleRPM) / std::max(1000.0f, Spec.Engine.RedlineRPM - Spec.Engine.IdleRPM), 0.0f, 1.0f);
        EngineTorque = -Spec.Engine.EngineBrakingNm * RPMFrac;
    }

    // TCS check across driven wheels
    bool bAnyTCSActive = false;
    if (Assists.bTCSEnabled && EffectiveThrottle > 0.25f && !Input.bHandbrake && State.CurrentGear > 0 && !State.bIsDrifting)
    {
        float MaxSlip = 0.0f;
        for (int w = 0; w < 4; ++w)
        {
            if (IsWheelDriven(w))
            {
                MaxSlip = std::max(MaxSlip, State.Wheels[w].LongitudinalSlip);
            }
        }
        const float SlipThreshold = (Spec.VehicleClass == EVehicleClass::DriftCar) ? 0.40f : 0.20f;
        if (MaxSlip > SlipThreshold)
        {
            const float Cut = Clamp((MaxSlip - SlipThreshold) * 1.4f, 0.0f, 0.55f);
            EngineTorque *= (1.0f - Cut);
            bAnyTCSActive = true;
        }
    }
    State.CurrentEngineTorqueNm = EngineTorque;

    // Update Engine RPM smoothly from wheel speed + free-revving blend
    if (State.CurrentGear == 0 || State.bIsShifting)
    {
        const float FreeRevAccel = (EngineTorque / std::max(0.08f, Spec.Engine.EngineInertia)) * (60.0f / (2.0f * kPi));
        State.EngineRPM = Clamp(State.EngineRPM + FreeRevAccel * Dt * 0.45f, Spec.Engine.IdleRPM, Spec.Engine.RevLimiterRPM);
    }
    else
    {
        const float WheelCoupledRPM = std::abs(AvgDrivenOmega * TotalDriveRatio) * (60.0f / (2.0f * kPi));
        const float LaunchFloorRPM = Spec.Engine.IdleRPM + EffectiveThrottle * 2400.0f;
        const float TargetRPM = Clamp(std::max(WheelCoupledRPM, LaunchFloorRPM), Spec.Engine.IdleRPM, Spec.Engine.RevLimiterRPM);
        const float CoupleRate = (WheelCoupledRPM > LaunchFloorRPM) ? 26.0f : 12.0f;
        State.EngineRPM = Lerp(State.EngineRPM, TargetRPM, Clamp(Dt * CoupleRate, 0.0f, 1.0f));
    }

    // Wheel mount offsets in local chassis space (FL=0, FR=1, RL=2, RR=3)
    const float FrontX = Spec.Chassis.WheelbaseMeters * (1.0f - Spec.Chassis.FrontWeightBias);
    const float RearX = -Spec.Chassis.WheelbaseMeters * Spec.Chassis.FrontWeightBias;
    const float HalfTrack = Spec.Chassis.TrackWidthMeters * 0.5f;
    const std::array<FVec3, 4> WheelLocalOffsets = {
        FVec3(FrontX, -HalfTrack, 0.0f),
        FVec3(FrontX,  HalfTrack, 0.0f),
        FVec3(RearX,  -HalfTrack, 0.0f),
        FVec3(RearX,   HalfTrack, 0.0f)
    };

    // Aerodynamic drag & downforce
    const float SpeedSq = TotalSpeed * TotalSpeed;
    const float DragForceN = 0.5f * kAirDensity * Spec.Chassis.DragCoefficient * Spec.Chassis.FrontalAreaSqM * SpeedSq;
    const float DownforceN = 0.5f * kAirDensity * Spec.Chassis.DownforceCoefficient * Spec.Chassis.FrontalAreaSqM * SpeedSq;

    // Static weight distribution + dynamic longitudinal & lateral weight transfer
    const float TotalMass = Spec.Chassis.MassKg;
    const float StaticFrontTotal = TotalMass * kGravity * Spec.Chassis.FrontWeightBias + DownforceN * 0.44f;
    const float StaticRearTotal = TotalMass * kGravity * (1.0f - Spec.Chassis.FrontWeightBias) + DownforceN * 0.56f;

    // Longitudinal transfer: accelerating shifts load to rear; braking shifts load to front
    const float LongTransferN = (TotalMass * State.LocalAccelerationMs2.X * Spec.Chassis.CoMHeightMeters) /
                                std::max(1.0f, Spec.Chassis.WheelbaseMeters);
    const float FrontAxleLoad = Clamp(StaticFrontTotal - LongTransferN, 150.0f, TotalMass * kGravity * 1.4f);
    const float RearAxleLoad = Clamp(StaticRearTotal + LongTransferN, 150.0f, TotalMass * kGravity * 1.4f);

    // Lateral transfer: turning right (+Ay) loads left wheels (-Y) or turning left loads right wheels
    const float LatTransferN = (TotalMass * State.LocalAccelerationMs2.Y * Spec.Chassis.CoMHeightMeters) /
                               std::max(0.8f, Spec.Chassis.TrackWidthMeters);

    const float SuspDamageFactor = 1.0f - State.Damage.GetZone(EDamageZone::Suspension) * 0.35f;

    // Ackermann steering geometry for FL & FR
    const float CenterSteerDeg = SmoothedSteerInput * Spec.Chassis.MaxSteeringAngleDeg;
    float SteerFLDeg = CenterSteerDeg;
    float SteerFRDeg = CenterSteerDeg;
    if (std::abs(CenterSteerDeg) > 0.25f)
    {
        const float SteerRad = std::abs(CenterSteerDeg) * kDegToRad;
        const float TurnRadius = Spec.Chassis.WheelbaseMeters / std::tan(SteerRad);
        const float InnerAngle = std::atan(Spec.Chassis.WheelbaseMeters / std::max(0.6f, TurnRadius - HalfTrack)) * kRadToDeg;
        const float OuterAngle = std::atan(Spec.Chassis.WheelbaseMeters / (TurnRadius + HalfTrack)) * kRadToDeg;
        const float InnerBlend = Lerp(std::abs(CenterSteerDeg), InnerAngle, Spec.Chassis.AckermannFactor);
        const float OuterBlend = Lerp(std::abs(CenterSteerDeg), OuterAngle, Spec.Chassis.AckermannFactor);
        if (CenterSteerDeg > 0.0f) // Turning right: FR is inner, FL is outer
        {
            SteerFRDeg = InnerBlend;
            SteerFLDeg = OuterBlend;
        }
        else // Turning left: FL is inner, FR is outer
        {
            SteerFLDeg = -InnerBlend;
            SteerFRDeg = -OuterBlend;
        }
    }

    FVec3 NetLocalForce = FVec3::Zero();
    float NetYawTorqueZ = 0.0f;
    float AvgGroundZ = 0.0f;
    int GroundedCount = 0;

    // Total drive torque at the wheels (considering AWD 40/60 split)
    const float TotalDriveWheelTorque = EngineTorque * TotalDriveRatio * Spec.Transmission.DrivetrainEfficiency;

    for (int w = 0; w < 4; ++w)
    {
        FWheelTelemetry& WT = State.Wheels[w];
        const bool bIsFront = (w < 2);
        const bool bIsLeft = (w == 0 || w == 2);

        WT.SteerAngleDeg = bIsFront ? (bIsLeft ? SteerFLDeg : SteerFRDeg) : 0.0f;
        WT.bTCSActive = IsWheelDriven(w) && bAnyTCSActive;
        WT.bABSActive = false;

        // Ground query under wheel
        const FVec3 WheelWorldPos = State.PositionMeters + State.Rotation.RotateVector(WheelLocalOffsets[w]);
        FGroundContactSample Ground;
        if (GroundQuery)
        {
            Ground = GroundQuery(WheelWorldPos);
        }
        WT.bGrounded = Ground.bHit;
        WT.Surface = Ground.Surface;
        WT.WorldContactPoint = FVec3(WheelWorldPos.X, WheelWorldPos.Y, Ground.GroundHeightMeters);

        if (Ground.bHit)
        {
            AvgGroundZ += Ground.GroundHeightMeters;
            ++GroundedCount;
        }

        // Normal load per wheel with lateral transfer
        const float BaseAxleHalf = (bIsFront ? FrontAxleLoad : RearAxleLoad) * 0.5f;
        const float LatSign = bIsLeft ? 1.0f : -1.0f;
        const float WheelNormalN = Ground.bHit
            ? Clamp(BaseAxleHalf + LatSign * LatTransferN * 0.5f, 100.0f, TotalMass * kGravity * 1.2f)
            : 0.0f;
        WT.NormalLoadNewtons = WheelNormalN;

        // Suspension compression visual state
        const float SpringK = bIsFront ? Spec.Suspension.FrontSpringStiffness : Spec.Suspension.RearSpringStiffness;
        const float TargetCompression = Clamp(WheelNormalN / std::max(10000.0f, SpringK * Spec.Suspension.MaxTravelMeters), 0.05f, 0.98f);
        WT.Compression = Lerp(WT.Compression, TargetCompression, Clamp(Dt * 22.0f, 0.0f, 1.0f));
        WT.SuspensionOffsetMeters = (WT.Compression - 0.5f) * Spec.Suspension.MaxTravelMeters;

        if (!Ground.bHit)
        {
            WT.LongitudinalForceN = 0.0f;
            WT.LateralForceN = 0.0f;
            WT.LongitudinalSlip = 0.0f;
            WT.LateralSlipAngleDeg = 0.0f;
            continue;
        }

        // Wheel point velocity in chassis frame: v_point = v_local + omega_z x r_local
        const float OmegaZ = State.AngularVelocityRadSec.Z;
        const float PtVelX = LocalVel.X - OmegaZ * WheelLocalOffsets[w].Y;
        const float PtVelY = LocalVel.Y + OmegaZ * WheelLocalOffsets[w].X;

        // Rotate into wheel's steered frame
        const float SteerRad = WT.SteerAngleDeg * kDegToRad;
        const float CosS = std::cos(SteerRad);
        const float SinS = std::sin(SteerRad);
        const float WheelVelLong = PtVelX * CosS + PtVelY * SinS;
        const float WheelVelLat = -PtVelX * SinS + PtVelY * CosS;

        // Drive torque allocation per wheel
        float WheelDriveTorque = 0.0f;
        if (IsWheelDriven(w))
        {
            if (Spec.Drivetrain == EDrivetrainType::AWD)
            {
                WheelDriveTorque = TotalDriveWheelTorque * (bIsFront ? 0.20f : 0.30f);
            }
            else
            {
                WheelDriveTorque = TotalDriveWheelTorque * 0.5f;
            }
        }

        // Brake & Handbrake torque with ABS modulation
        const float Bias = bIsFront ? Spec.Brakes.FrontBrakeBias : (1.0f - Spec.Brakes.FrontBrakeBias);
        float WheelBrakeTorque = EffectiveBrake * Spec.Brakes.MaxBrakeTorqueNm * Bias;
        if (!bIsFront && Input.bHandbrake)
        {
            WheelBrakeTorque = std::max(WheelBrakeTorque, Spec.Brakes.HandbrakeTorqueNm);
        }

        // Slip ratio & slip angle
        const float DenomLong = std::max(std::abs(WheelVelLong), 1.6f);
        const float WheelSurfaceSpeed = WT.AngularVelocityRadPerSec * Spec.Tires.RadiusMeters;
        float LongSlip = (WheelSurfaceSpeed - WheelVelLong) / DenomLong;

        // Per-wheel TCS torque limiting when wheelspin exceeds traction threshold
        if (bAnyTCSActive && IsWheelDriven(w) && LongSlip > 0.16f)
        {
            const float SlipExcess = Clamp((LongSlip - 0.16f) / 0.25f, 0.0f, 1.0f);
            WheelDriveTorque *= (1.0f - 0.85f * SlipExcess);
        }

        // ABS anti-lock modulation (only for foot brake, never overrides intentional handbrake drift lock!)
        if (Assists.bABSEnabled && Spec.Brakes.bABSSupported && EffectiveBrake > 0.1f && !Input.bHandbrake && TotalSpeed > 4.0f)
        {
            if (LongSlip < -0.10f)
            {
                WT.bABSActive = true;
                const float OverLock = Clamp((-LongSlip - 0.10f) / 0.10f, 0.0f, 1.0f);
                const float Pulse = 0.08f + 0.08f * std::sin(ABSPhaseTimer * 120.0f);
                WheelBrakeTorque *= Lerp(0.45f, Pulse, OverLock);
            }
        }

        const float LatSlipDeg = std::atan2(WheelVelLat, std::abs(WheelVelLong) + 0.8f) * kRadToDeg;
        WT.LongitudinalSlip = Clamp(LongSlip, -1.5f, 1.5f);
        WT.LateralSlipAngleDeg = LatSlipDeg;

        // Load-sensitive grip coefficient
        const float LoadRatio = WheelNormalN / (TotalMass * kGravity * 0.25f);
        const float LoadAdjustedMu = Spec.Tires.PeakGripMu * (1.0f - Spec.Tires.LoadSensitivity * (LoadRatio - 1.0f));
        const float SurfaceMu = GetSurfaceFrictionMultiplier(Ground.Surface);
        // Handbrake breaks rear lateral grip cleanly for realistic drift initiation
        const float HandbrakeLatDrop = (!bIsFront && Input.bHandbrake) ? 0.14f : 1.0f;
        const float EffectiveMu = Clamp(LoadAdjustedMu * SurfaceMu * SuspDamageFactor, 0.18f, 2.2f);

        const float NormLongSlip = LongSlip / std::max(0.04f, Spec.Tires.OptimalLongSlip);
        const float NormLatSlip = -LatSlipDeg / std::max(3.0f, Spec.Tires.OptimalLatSlipDeg);

        float FxWheel = EvaluateTireCurve(NormLongSlip, EffectiveMu, Spec.Tires.DriftGripRetention) * WheelNormalN;
        float FyWheel = EvaluateTireCurve(NormLatSlip, EffectiveMu * HandbrakeLatDrop, Spec.Tires.DriftGripRetention) * WheelNormalN;

        // Combined-slip friction ellipse clamping (high wheelspin/lock prioritizes longitudinal slip, enabling real power-oversteer)
        const float MaxFrictionN = EffectiveMu * WheelNormalN;
        const float CombinedMag = std::sqrt(FxWheel * FxWheel + FyWheel * FyWheel);
        if (CombinedMag > MaxFrictionN && CombinedMag > 1e-3f)
        {
            if (std::abs(LongSlip) > 0.25f)
            {
                FxWheel = Clamp(FxWheel, -MaxFrictionN * 0.94f, MaxFrictionN * 0.94f);
                const float RemLat = std::sqrt(std::max(0.0f, MaxFrictionN * MaxFrictionN - FxWheel * FxWheel));
                FyWheel = Clamp(FyWheel, -RemLat, RemLat);
            }
            else
            {
                const float Scale = MaxFrictionN / CombinedMag;
                FxWheel *= Scale;
                FyWheel *= Scale;
            }
        }

        // Rolling resistance opposing wheel travel
        const float RollResN = Spec.Tires.RollingResistanceCoeff *
                               GetSurfaceRollingResistanceMultiplier(Ground.Surface) *
                               WheelNormalN * SmoothSign(WheelVelLong, 0.4f);

        // Update wheel angular velocity including reflected powertrain inertia on driven wheels
        const float ReflectedInertia = IsWheelDriven(w)
            ? (Spec.Engine.EngineInertia * TotalDriveRatio * TotalDriveRatio * 0.35f)
            : 0.0f;
        const float WheelInertia = 1.65f + Clamp(ReflectedInertia, 0.0f, 18.0f);
        const float BrakeSign = (std::abs(WT.AngularVelocityRadPerSec) > 0.2f)
            ? ((WT.AngularVelocityRadPerSec > 0.0f) ? -1.0f : 1.0f)
            : 0.0f;
        const float ReactionTorque = -FxWheel * Spec.Tires.RadiusMeters;
        float NetWheelTorque = WheelDriveTorque + BrakeSign * WheelBrakeTorque + ReactionTorque;
        float NextOmega = WT.AngularVelocityRadPerSec + (NetWheelTorque / WheelInertia) * Dt;

        // Prevent single-step ABS overshoot below target anti-lock slip floor
        if (Assists.bABSEnabled && Spec.Brakes.bABSSupported && EffectiveBrake > 0.1f && !Input.bHandbrake && WheelVelLong > 4.0f)
        {
            const float MinAllowedOmega = (WheelVelLong * 0.84f) / Spec.Tires.RadiusMeters;
            if (NextOmega < MinAllowedOmega)
            {
                WT.bABSActive = true;
                NextOmega = MinAllowedOmega;
            }
        }
        WT.AngularVelocityRadPerSec = NextOmega;

        // Prevent brake torque from reversing wheel spin when stopped
        if (WheelBrakeTorque > 50.0f && std::abs(WheelVelLong) < 0.8f && std::abs(WheelDriveTorque) < 40.0f)
        {
            WT.AngularVelocityRadPerSec = MoveTowards(WT.AngularVelocityRadPerSec, 0.0f, Dt * 40.0f);
        }

        // Keep free wheels roughly rolling at ground speed while allowing slip from drive/brake
        if (!IsWheelDriven(w) && WheelBrakeTorque < 20.0f && Ground.bHit)
        {
            const float FreeRollOmega = WheelVelLong / Spec.Tires.RadiusMeters;
            WT.AngularVelocityRadPerSec = Lerp(WT.AngularVelocityRadPerSec, FreeRollOmega, Clamp(Dt * 35.0f, 0.0f, 1.0f));
        }

        WT.SpinAngleRad = std::fmod(WT.SpinAngleRad + WT.AngularVelocityRadPerSec * Dt, 2.0f * kPi);

        // Thermal build-up on brake rotors & tires
        const float TargetBrakeTemp = Clamp((WheelBrakeTorque / std::max(1000.0f, Spec.Brakes.MaxBrakeTorqueNm)) * (TotalSpeed / 40.0f), 0.0f, 1.0f);
        WT.BrakeTemperature = Lerp(WT.BrakeTemperature, TargetBrakeTemp, Dt * (TargetBrakeTemp > WT.BrakeTemperature ? 3.5f : 0.7f));
        const float SlipHeat = Clamp((std::abs(LongSlip) + std::abs(LatSlipDeg) / 25.0f) * 0.5f, 0.2f, 1.0f);
        WT.TireTemperature = Lerp(WT.TireTemperature, SlipHeat, Dt * 0.8f);

        WT.LongitudinalForceN = FxWheel;
        WT.LateralForceN = FyWheel;

        // Transform wheel forces back into chassis local frame
        const float FxChassis = (FxWheel * CosS - FyWheel * SinS) - RollResN * CosS;
        const float FyChassis = (FxWheel * SinS + FyWheel * CosS);

        NetLocalForce.X += FxChassis;
        NetLocalForce.Y += FyChassis;

        // Yaw torque tau_z = x * Fy - y * Fx
        NetYawTorqueZ += WheelLocalOffsets[w].X * FyChassis - WheelLocalOffsets[w].Y * FxChassis;
    }

    // Apply Nitro direct thrust & aerodynamic drag
    if (State.bNitroActive)
    {
        NetLocalForce.X += Spec.Nitro.DirectThrustNewtons;
    }
    if (TotalSpeed > 0.1f)
    {
        const FVec3 VelLocalDir = LocalVel / TotalSpeed;
        NetLocalForce.X -= VelLocalDir.X * DragForceN;
        NetLocalForce.Y -= VelLocalDir.Y * DragForceN;
    }

    // Drift stability assist (prevents uncontrolled spinout above 42 deg while allowing crisp 15-40 deg drifts)
    if (Assists.bDriftStabilityAssist && State.bIsDrifting && std::abs(State.DriftAngleDeg) > 40.0f)
    {
        const float Excess = Clamp((std::abs(State.DriftAngleDeg) - 40.0f) / 25.0f, 0.0f, 1.0f);
        const float YawDampTorque = -State.AngularVelocityRadSec.Z * TotalMass * (2.2f * Excess);
        NetYawTorqueZ += YawDampTorque;
    }
    // Natural aerodynamic & tire yaw damping at very low speed to prevent micro-oscillation
    if (TotalSpeed < 1.5f && EffectiveThrottle < 0.05f)
    {
        NetYawTorqueZ -= State.AngularVelocityRadSec.Z * TotalMass * 2.5f;
    }

    // Integrate linear velocity in world frame
    const FVec3 LocalAccel(NetLocalForce.X / TotalMass, NetLocalForce.Y / TotalMass, 0.0f);
    FVec3 WorldAccel = State.Rotation.RotateVector(LocalAccel);
    State.LinearVelocityMs += WorldAccel * Dt;

    // Stop creep when stationary with no throttle
    if (State.LinearVelocityMs.Size() < 0.08f && EffectiveThrottle < 0.02f && (EffectiveBrake > 0.05f || Input.bHandbrake))
    {
        State.LinearVelocityMs = FVec3::Zero();
        State.AngularVelocityRadSec.Z = 0.0f;
    }

    // Integrate yaw angular velocity
    const float YawInertia = TotalMass * (Spec.Chassis.LengthMeters * Spec.Chassis.LengthMeters + Spec.Chassis.WidthMeters * Spec.Chassis.WidthMeters) / 11.5f;
    State.AngularVelocityRadSec.Z += (NetYawTorqueZ / std::max(200.0f, YawInertia)) * Dt;
    State.AngularVelocityRadSec.Z = Clamp(State.AngularVelocityRadSec.Z, -4.5f, 4.5f);

    // Update world position & ground-hugging height
    State.PositionMeters += State.LinearVelocityMs * Dt;
    if (GroundedCount > 0)
    {
        const float TargetZ = (AvgGroundZ / static_cast<float>(GroundedCount)) + Spec.Tires.RadiusMeters * 0.10f;
        State.PositionMeters.Z = Lerp(State.PositionMeters.Z, TargetZ, Clamp(Dt * 25.0f, 0.0f, 1.0f));
        State.LinearVelocityMs.Z = 0.0f;
    }
    else
    {
        State.LinearVelocityMs.Z -= kGravity * Dt;
    }

    // Visual body pitch (squat/dive) & roll from weight transfer
    const float TargetPitchDeg = Clamp(-State.LocalAccelerationMs2.X * 0.24f, -4.5f, 4.5f);
    const float TargetRollDeg = Clamp(State.LocalAccelerationMs2.Y * 0.30f, -6.5f, 6.5f);
    State.ChassisPitchDeg = Lerp(State.ChassisPitchDeg, TargetPitchDeg, Clamp(Dt * 12.0f, 0.0f, 1.0f));
    State.ChassisRollDeg = Lerp(State.ChassisRollDeg, TargetRollDeg, Clamp(Dt * 12.0f, 0.0f, 1.0f));

    // Integrate yaw rotation cleanly around World Up
    const float DeltaYawRad = State.AngularVelocityRadSec.Z * Dt;
    const FQuat4 YawDeltaQ = FQuat4::FromAxisAngle(FVec3::Up(), DeltaYawRad);
    const FRotator3 BaseRot = (YawDeltaQ * State.Rotation).ToRotator();
    State.Rotation = FQuat4::FromRotator(FRotator3(State.ChassisPitchDeg, BaseRot.Yaw, State.ChassisRollDeg));
}

void FVehiclePhysicsSolver::ApplyCollisionImpact(
    const FVec3& ContactPointWorldMeters,
    const FVec3& ContactNormalWorld,
    float PenetrationDepthMeters,
    const FVec3& ObstacleVelocityMs,
    float ObstacleRestitution)
{
    const FVec3 N = ContactNormalWorld.Normalized();
    const FVec3 RelVel = State.LinearVelocityMs - ObstacleVelocityMs;
    const float VelAlongNormal = RelVel.Dot(N);

    // Push out of penetration
    if (PenetrationDepthMeters > 0.0f)
    {
        State.PositionMeters += N * PenetrationDepthMeters;
    }

    if (VelAlongNormal >= 0.0f) return; // Already separating

    const float ImpulseSpeed = -(1.0f + Clamp(ObstacleRestitution, 0.0f, 0.85f)) * VelAlongNormal;
    State.LinearVelocityMs += N * ImpulseSpeed;

    // Torque kick around Z from off-center collision
    const FVec3 RWorld = ContactPointWorldMeters - State.PositionMeters;
    const float TorqueZ = RWorld.X * (N.Y * ImpulseSpeed) - RWorld.Y * (N.X * ImpulseSpeed);
    State.AngularVelocityRadSec.Z += Clamp(TorqueZ * 0.14f, -2.5f, 2.5f);

    // Localized damage above minor bump threshold (> 3.5 m/s)
    const float ImpactSpeedMs = std::abs(VelAlongNormal);
    if (ImpactSpeedMs > 3.5f)
    {
        const float Severity = Clamp((ImpactSpeedMs - 3.5f) / 38.0f, 0.02f, 0.55f);
        const FVec3 LocalHit = State.Rotation.UnrotateVector(RWorld);

        auto AddZoneDmg = [&](EDamageZone Zone, float Amt) {
            float& D = State.Damage.ZoneDamage[static_cast<size_t>(Zone)];
            D = Clamp(D + Amt, 0.0f, 1.0f);
        };

        if (LocalHit.X >= 0.35f)
        {
            AddZoneDmg(EDamageZone::Front, Severity);
            AddZoneDmg(EDamageZone::Engine, Severity * 0.55f);
        }
        else if (LocalHit.X <= -0.35f)
        {
            AddZoneDmg(EDamageZone::Rear, Severity);
            AddZoneDmg(EDamageZone::Transmission, Severity * 0.45f);
        }

        if (LocalHit.Y < -0.25f)
        {
            AddZoneDmg(EDamageZone::Left, Severity);
            AddZoneDmg(EDamageZone::Suspension, Severity * 0.40f);
            State.Damage.SteeringPullBias = Clamp(State.Damage.SteeringPullBias - Severity * 0.08f, -0.15f, 0.15f);
        }
        else if (LocalHit.Y > 0.25f)
        {
            AddZoneDmg(EDamageZone::Right, Severity);
            AddZoneDmg(EDamageZone::Suspension, Severity * 0.40f);
            State.Damage.SteeringPullBias = Clamp(State.Damage.SteeringPullBias + Severity * 0.08f, -0.15f, 0.15f);
        }

        float SumDmg = 0.0f;
        for (float D : State.Damage.ZoneDamage) SumDmg += D;
        State.Damage.OverallIntegrity = Clamp(1.0f - (SumDmg / 4.2f), 0.10f, 1.0f);
        State.Damage.LastImpactPointLocal = LocalHit;
        State.Damage.LastImpactNormal = N;
        State.Damage.LastImpactImpulse = ImpulseSpeed * Spec.Chassis.MassKg;
        ++State.Damage.CollisionCounter;

        State.Events.bCollisionThisFrame = true;
        State.Events.LastCollisionSeverity = Clamp(Severity * 2.0f, 0.05f, 1.0f);
        State.Events.LastCollisionPoint = ContactPointWorldMeters;
        State.Events.LastCollisionNormal = N;
    }
}

} // namespace ApexVehicle
