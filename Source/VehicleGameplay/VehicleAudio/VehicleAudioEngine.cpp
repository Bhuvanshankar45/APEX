#include "VehicleAudioEngine.h"

namespace ApexVehicle
{

void FVehicleAudioEngine::Initialize(const FVehicleDefinition& InSpec)
{
    Spec = InSpec;
    CurrentState = FVehicleAudioFrameState{};
    EnginePhase = 0.0;
    TurboPhase = 0.0;
    ScreechPhase = 0.0;
}

FVehicleAudioFrameState FVehicleAudioEngine::Update(float DeltaTimeSec, const FVehiclePhysicsState& P)
{
    const float Dt = Clamp(DeltaTimeSec, 0.0001f, 0.1f);
    const float RPMNorm = Clamp((P.EngineRPM - Spec.Engine.IdleRPM) / std::max(1000.0f, Spec.Engine.RedlineRPM - Spec.Engine.IdleRPM), 0.0f, 1.1f);

    // Firing frequency = (RPM / 60) * (Cylinders / 2) for 4-stroke engine
    const float FiringHz = (P.EngineRPM / 60.0f) * (static_cast<float>(Spec.Engine.CylinderCount) * 0.5f);
    CurrentState.EngineFundamentalHz = std::max(Spec.Audio.BasePitchHz * 0.5f, FiringHz * 0.35f);
    CurrentState.EngineLoad = Clamp(P.LastInput.Throttle, 0.0f, 1.0f);
    CurrentState.EngineGain = Clamp(0.24f + RPMNorm * 0.48f + CurrentState.EngineLoad * 0.25f, 0.15f, 1.0f);
    CurrentState.ExhaustBassGain = Clamp(Spec.Audio.ExhaustBassGain * (0.45f + CurrentState.EngineLoad * 0.55f), 0.1f, 1.0f);
    CurrentState.RedlineCutBuzz = (P.EngineRPM >= Spec.Engine.RedlineRPM) ? 1.0f : 0.0f;

    // Turbocharger whine & BOV
    if (Spec.Turbo.bEquipped && Spec.Turbo.MaxBoostBar > 0.05f)
    {
        const float BoostFrac = Clamp(P.TurboBoostBar / Spec.Turbo.MaxBoostBar, 0.0f, 1.0f);
        CurrentState.TurboWhineHz = Lerp(1600.0f, 5200.0f, BoostFrac);
        CurrentState.TurboWhineGain = BoostFrac * Spec.Audio.TurboWhineGain * 0.55f;
    }
    else
    {
        CurrentState.TurboWhineGain = 0.0f;
    }

    if (P.Events.bBlowOffValveTriggered)
    {
        CurrentState.BlowOffValveEnvelope = 1.0f;
    }
    else
    {
        CurrentState.BlowOffValveEnvelope = std::max(0.0f, CurrentState.BlowOffValveEnvelope - Dt * 4.5f);
    }

    if (P.Events.bGearShifted)
    {
        CurrentState.GearShiftEnvelope = 1.0f;
    }
    else
    {
        CurrentState.GearShiftEnvelope = std::max(0.0f, CurrentState.GearShiftEnvelope - Dt * 7.5f);
    }

    if (P.Events.bExhaustBackfireTriggered)
    {
        CurrentState.BackfireEnvelope = Clamp(Spec.Audio.ExhaustCrackleTendency, 0.2f, 1.0f);
    }
    else
    {
        CurrentState.BackfireEnvelope = std::max(0.0f, CurrentState.BackfireEnvelope - Dt * 6.5f);
    }

    // Tire screech & gravel noise across 4 wheels
    float MaxAsphaltSlip = 0.0f;
    float MaxGravelSlip = 0.0f;
    for (int w = 0; w < 4; ++w)
    {
        const auto& W = P.Wheels[w];
        if (!W.bGrounded) continue;
        const float CombinedSlip = std::abs(W.LongitudinalSlip) + std::abs(W.LateralSlipAngleDeg) / 22.0f;
        if (W.Surface == ESurfaceType::Gravel || W.Surface == ESurfaceType::Dirt)
        {
            MaxGravelSlip = std::max(MaxGravelSlip, Clamp((P.SpeedMs / 18.0f) * (0.4f + CombinedSlip), 0.0f, 1.0f));
        }
        else if (W.Surface != ESurfaceType::Ice)
        {
            const float SlipOverThresh = Clamp((CombinedSlip - 0.36f) * 1.4f, 0.0f, 1.0f);
            const float SurfaceScale = (W.Surface == ESurfaceType::WetAsphalt) ? 0.55f : 1.0f;
            MaxAsphaltSlip = std::max(MaxAsphaltSlip, SlipOverThresh * SurfaceScale * Clamp(P.SpeedMs / 8.0f, 0.0f, 1.0f));
        }
    }

    CurrentState.TireScreechGain = Lerp(CurrentState.TireScreechGain, MaxAsphaltSlip, Clamp(Dt * 14.0f, 0.0f, 1.0f));
    CurrentState.TireScreechPitch = Lerp(0.88f, 1.24f, Clamp(P.SpeedKmh / 180.0f, 0.0f, 1.0f));
    CurrentState.GravelNoiseGain = Lerp(CurrentState.GravelNoiseGain, MaxGravelSlip, Clamp(Dt * 12.0f, 0.0f, 1.0f));

    // Wind rush above 60 km/h
    const float WindNorm = Clamp((P.SpeedKmh - 60.0f) / 260.0f, 0.0f, 1.0f);
    CurrentState.WindNoiseGain = WindNorm * WindNorm * 0.45f;
    CurrentState.NitroWhooshGain = P.bNitroActive ? 0.72f : std::max(0.0f, CurrentState.NitroWhooshGain - Dt * 4.0f);

    if (P.Events.bCollisionThisFrame)
    {
        CurrentState.CollisionThudEnvelope = std::max(CurrentState.CollisionThudEnvelope, P.Events.LastCollisionSeverity);
    }
    else
    {
        CurrentState.CollisionThudEnvelope = std::max(0.0f, CurrentState.CollisionThudEnvelope - Dt * 5.0f);
    }

    return CurrentState;
}

void FVehicleAudioEngine::SynthesizeAudioBlock(float* OutMonoSamples, int32_t SampleCount, int32_t SampleRateHz)
{
    if (!OutMonoSamples || SampleCount <= 0 || SampleRateHz <= 0) return;

    const double InvSR = 1.0 / static_cast<double>(SampleRateHz);
    const double TwoPi = 2.0 * static_cast<double>(kPi);

    for (int32_t i = 0; i < SampleCount; ++i)
    {
        // Fast xorshift32 white noise in [-1, 1]
        NoiseSeed ^= NoiseSeed << 13;
        NoiseSeed ^= NoiseSeed >> 17;
        NoiseSeed ^= NoiseSeed << 5;
        const float WhiteNoise = (static_cast<float>(NoiseSeed & 0xFFFFu) / 32767.5f) - 1.0f;

        // Multi-harmonic combustion tone (fundamental + 2nd + 3rd + sub-octave exhaust rumble)
        EnginePhase += static_cast<double>(CurrentState.EngineFundamentalHz) * InvSR;
        if (EnginePhase >= 1.0) EnginePhase -= std::floor(EnginePhase);
        const double P = EnginePhase * TwoPi;

        const float SubHarm = std::sin(static_cast<float>(P * 0.5)) * 0.45f * CurrentState.ExhaustBassGain;
        const float Fund = std::sin(static_cast<float>(P)) * 0.65f;
        const float Harm2 = std::sin(static_cast<float>(P * 2.0)) * (0.28f + 0.25f * CurrentState.EngineLoad);
        const float Harm3 = std::sin(static_cast<float>(P * 3.0)) * (0.14f + 0.18f * CurrentState.EngineLoad);
        float EngineSample = (SubHarm + Fund + Harm2 + Harm3) * CurrentState.EngineGain * 0.35f;

        // Turbo whine
        TurboPhase += static_cast<double>(CurrentState.TurboWhineHz) * InvSR;
        if (TurboPhase >= 1.0) TurboPhase -= std::floor(TurboPhase);
        const float TurboSample = std::sin(static_cast<float>(TurboPhase * TwoPi)) * CurrentState.TurboWhineGain * 0.16f;

        // Tire screech (modulated dual band tone + slight noise)
        ScreechPhase += static_cast<double>(1180.0f * CurrentState.TireScreechPitch) * InvSR;
        if (ScreechPhase >= 1.0) ScreechPhase -= std::floor(ScreechPhase);
        const float ScreechSample = (std::sin(static_cast<float>(ScreechPhase * TwoPi)) * 0.7f +
                                     std::sin(static_cast<float>(ScreechPhase * TwoPi * 1.43)) * 0.3f +
                                     WhiteNoise * 0.15f) * CurrentState.TireScreechGain * 0.22f;

        // BOV flutter + Backfire pop + Gravel + Wind + Nitro + Collision thud
        const float BOVSample = WhiteNoise * CurrentState.BlowOffValveEnvelope *
                                (0.5f + 0.5f * std::sin(static_cast<float>(TurboPhase * 18.0))) * 0.20f;
        const float BackfireSample = WhiteNoise * CurrentState.BackfireEnvelope * 0.35f;
        const float WindAndGravel = WhiteNoise * (CurrentState.WindNoiseGain * 0.15f + CurrentState.GravelNoiseGain * 0.25f + CurrentState.NitroWhooshGain * 0.18f);
        const float ShiftClunk = std::sin(static_cast<float>(EnginePhase * TwoPi * 0.75)) * CurrentState.GearShiftEnvelope * 0.20f;
        const float CrashSample = (WhiteNoise * 0.65f + SubHarm * 0.8f) * CurrentState.CollisionThudEnvelope * 0.45f;

        const float Mixed = EngineSample + TurboSample + ScreechSample + BOVSample + BackfireSample + WindAndGravel + ShiftClunk + CrashSample;
        OutMonoSamples[i] = Clamp(std::tanh(Mixed), -0.98f, 0.98f);
    }
}

} // namespace ApexVehicle
