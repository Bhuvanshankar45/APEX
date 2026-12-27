#include "VehicleEffectsSystem.h"

namespace ApexVehicle
{

void FVehicleEffectsSystem::Initialize(const FVehicleDefinition& InSpec)
{
    Spec = InSpec;
    CurrentState = FVehicleEffectsFrameState{};
    bHasPrevSkidPoint.fill(false);
    BackfireFlashTimer = 0.0f;
}

FVehicleEffectsFrameState FVehicleEffectsSystem::Update(float DeltaTimeSec, const FVehiclePhysicsState& P)
{
    const float Dt = Clamp(DeltaTimeSec, 0.0001f, 0.1f);
    CurrentState.NewSkidmarks.clear();
    CurrentState.NewSparkBursts.clear();

    for (int w = 0; w < 4; ++w)
    {
        const FWheelTelemetry& WT = P.Wheels[w];
        FWheelVFXState& OutW = CurrentState.Wheels[w];

        OutW.BrakeRotorGlow = Clamp((WT.BrakeTemperature - 0.25f) * 1.4f, 0.0f, 1.0f);

        const float SlipScore = std::abs(WT.LongitudinalSlip) + std::abs(WT.LateralSlipAngleDeg) / 20.0f;
        const bool bHighSlip = WT.bGrounded && (SlipScore > 0.42f) && (P.SpeedMs > 4.5f);
        const bool bOffroad = WT.bGrounded && (WT.Surface == ESurfaceType::Gravel || WT.Surface == ESurfaceType::Dirt);

        if (bOffroad)
        {
            OutW.DustEmissionRate = Clamp(P.SpeedMs * 3.8f, 0.0f, 120.0f);
            OutW.DriftSmokeEmissionRate = 0.0f;
            OutW.DriftSmokeOpacity = 0.0f;
            OutW.bEmitSkidmark = (SlipScore > 0.55f);
            OutW.SkidmarkOpacity = OutW.bEmitSkidmark ? 0.35f : 0.0f;
        }
        else if (bHighSlip && WT.Surface != ESurfaceType::Ice)
        {
            const float SmokeStrength = Clamp((SlipScore - 0.42f) * 1.15f, 0.0f, 1.0f);
            OutW.DriftSmokeEmissionRate = SmokeStrength * 95.0f;
            OutW.DriftSmokeOpacity = SmokeStrength * 0.72f;
            OutW.DustEmissionRate = 0.0f;
            OutW.bEmitSkidmark = true;
            OutW.SkidmarkOpacity = Clamp(SmokeStrength * 0.85f, 0.15f, 0.85f);
        }
        else
        {
            OutW.DriftSmokeEmissionRate = 0.0f;
            OutW.DriftSmokeOpacity = 0.0f;
            OutW.DustEmissionRate = 0.0f;
            OutW.bEmitSkidmark = false;
            OutW.SkidmarkOpacity = 0.0f;
        }

        if (OutW.bEmitSkidmark)
        {
            if (bHasPrevSkidPoint[w] && (WT.WorldContactPoint - PrevSkidPoints[w]).Size() > 0.20f)
            {
                CurrentState.NewSkidmarks.push_back({
                    w,
                    PrevSkidPoints[w],
                    WT.WorldContactPoint,
                    Spec.Tires.WidthMeters,
                    OutW.SkidmarkOpacity
                });
                PrevSkidPoints[w] = WT.WorldContactPoint;
            }
            else if (!bHasPrevSkidPoint[w])
            {
                bHasPrevSkidPoint[w] = true;
                PrevSkidPoints[w] = WT.WorldContactPoint;
            }
        }
        else
        {
            bHasPrevSkidPoint[w] = false;
        }
    }

    // Nitro exhaust flames + backfire flash
    if (P.bNitroActive)
    {
        const float Flicker = 0.82f + 0.18f * std::sin(static_cast<float>(P.SimulationTimeSec) * 65.0f);
        CurrentState.NitroFlameIntensity = Flicker;
        CurrentState.NitroFlameLengthMeters = 0.65f * Flicker;
    }
    else
    {
        CurrentState.NitroFlameIntensity = std::max(0.0f, CurrentState.NitroFlameIntensity - Dt * 8.0f);
        CurrentState.NitroFlameLengthMeters = std::max(0.0f, CurrentState.NitroFlameLengthMeters - Dt * 4.5f);
    }

    if (P.Events.bExhaustBackfireTriggered)
    {
        BackfireFlashTimer = 0.12f;
    }
    BackfireFlashTimer = std::max(0.0f, BackfireFlashTimer - Dt);
    CurrentState.ExhaustBackfireFlash = (BackfireFlashTimer > 0.0f) ? (BackfireFlashTimer / 0.12f) : 0.0f;

    // Collision sparks
    if (P.Events.bCollisionThisFrame)
    {
        CurrentState.NewSparkBursts.push_back({
            P.Events.LastCollisionPoint,
            P.Events.LastCollisionNormal,
            static_cast<int32_t>(14 + P.Events.LastCollisionSeverity * 42),
            P.Events.LastCollisionSeverity
        });
    }

    // Speed lines / wind streaks above 160 km/h or during nitro
    const float SpeedNorm = Clamp((P.SpeedKmh - 160.0f) / 190.0f, 0.0f, 1.0f);
    CurrentState.SpeedLinesIntensity = Clamp(SpeedNorm + (P.bNitroActive ? 0.35f : 0.0f), 0.0f, 1.0f);

    return CurrentState;
}

} // namespace ApexVehicle
