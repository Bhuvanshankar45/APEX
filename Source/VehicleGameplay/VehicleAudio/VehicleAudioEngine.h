#pragma once

/**
 * VehicleAudioEngine.h
 * Procedural and parameter-driven vehicle audio engine:
 * - Multi-harmonic RPM & load-sensitive engine sound
 * - Turbocharger compressor whine & blow-off valve flutter
 * - Gear shift mechanical clunk
 * - Exhaust rumble & deceleration backfire pops
 * - Surface-aware tire screeching & gravel crunch
 * - Collision impact audio & aerodynamic wind rush
 */

#include "../VehiclePhysics/VehiclePhysicsSolver.h"

namespace ApexVehicle
{

struct FVehicleAudioFrameState
{
    // Engine
    float EngineFundamentalHz = 45.0f;
    float EngineGain = 0.35f;
    float EngineLoad = 0.0f;       // [0..1]
    float ExhaustBassGain = 0.5f;
    float RedlineCutBuzz = 0.0f;

    // Turbo & Exhaust events
    float TurboWhineHz = 1800.0f;
    float TurboWhineGain = 0.0f;
    float BlowOffValveEnvelope = 0.0f;
    float GearShiftEnvelope = 0.0f;
    float BackfireEnvelope = 0.0f;

    // Tires & Wind & Collision
    float TireScreechGain = 0.0f;
    float TireScreechPitch = 1.0f;
    float GravelNoiseGain = 0.0f;
    float WindNoiseGain = 0.0f;
    float CollisionThudEnvelope = 0.0f;
    float NitroWhooshGain = 0.0f;
};

class VEH_API FVehicleAudioEngine
{
public:
    void Initialize(const FVehicleDefinition& InSpec);
    void UpdateSpec(const FVehicleDefinition& NewSpec) { Spec = NewSpec; }

    FVehicleAudioFrameState Update(float DeltaTimeSec, const FVehiclePhysicsState& Physics);
    const FVehicleAudioFrameState& GetFrameState() const { return CurrentState; }

    /**
     * Synthesize real-time mono float PCM samples [-1..1] at SampleRateHz.
     * Directly feeds UE5 USoundWaveProcedural::QueueAudio or standalone WAV verification.
     */
    void SynthesizeAudioBlock(float* OutMonoSamples, int32_t SampleCount, int32_t SampleRateHz);

private:
    FVehicleDefinition Spec;
    FVehicleAudioFrameState CurrentState;

    // Procedural oscillator phases
    double EnginePhase = 0.0;
    double TurboPhase = 0.0;
    double ScreechPhase = 0.0;
    uint32_t NoiseSeed = 0x13579BDFu;
};

} // namespace ApexVehicle
