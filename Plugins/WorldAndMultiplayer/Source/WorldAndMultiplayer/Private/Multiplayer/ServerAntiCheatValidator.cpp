#include "Multiplayer/ServerAntiCheatValidator.h"

EAntiCheatVerdict UServerAntiCheatValidator::ValidateVehicleState(const FVehicleNetworkState& Incoming, FVehicleNetworkState& OutSanitized)
{
    OutSanitized = Incoming;
    const double NowMs = FPlatformTime::Seconds() * 1000.0;
    FPlayerValidationHistory& Hist = HistoryByPlayer.FindOrAdd(Incoming.PlayerId);

    // Rate limiting
    if ((NowMs - Hist.RateWindowStartMs) > 1000.0)
    {
        Hist.RateWindowStartMs = NowMs;
        Hist.PacketsThisSecond = 0;
    }
    if (++Hist.PacketsThisSecond > MaxPacketsPerSecond)
    {
        return EAntiCheatVerdict::RejectedRateLimit;
    }

    // Sequence monotonicity
    if (Incoming.SequenceNumber <= Hist.LastSequenceNumber)
    {
        return EAntiCheatVerdict::RejectedStaleSequence;
    }

    // Speed & teleportation check
    bool bCorrected = false;
    if (Incoming.Speed > MaxPlausibleSpeedKmh || Incoming.Speed < -120.0f)
    {
        OutSanitized.Speed = FMath::Clamp(Incoming.Speed, -100.0f, MaxPlausibleSpeedKmh);
        bCorrected = true;
    }

    if (Hist.LastTimestampMs > 0.0)
    {
        const double DtSec = FMath::Max(0.005, (NowMs - Hist.LastTimestampMs) / 1000.0);
        const float MaxStepCm = (MaxPlausibleSpeedKmh / 3.6f) * 100.0f * static_cast<float>(DtSec) * 1.30f;
        const float ActualDistCm = FVector::Dist(Hist.LastValidPosition, Incoming.Position);
        if (ActualDistCm > MaxStepCm && ActualDistCm > 1500.0f)
        {
            // Clamp back toward last valid position
            const FVector Dir = (Incoming.Position - Hist.LastValidPosition).GetSafeNormal();
            OutSanitized.Position = Hist.LastValidPosition + Dir * MaxStepCm;
            bCorrected = true;
        }
    }

    Hist.LastValidPosition = OutSanitized.Position;
    Hist.LastTimestampMs = NowMs;
    Hist.LastSequenceNumber = Incoming.SequenceNumber;
    OutSanitized.ServerTimestampMs = NowMs;

    if (bCorrected)
    {
        if (++Hist.ViolationCount >= KickViolationThreshold)
        {
            return EAntiCheatVerdict::KickThresholdExceeded;
        }
        return EAntiCheatVerdict::CorrectedSpeedOrTeleport;
    }
    return EAntiCheatVerdict::Accepted;
}

void UServerAntiCheatValidator::ResetPlayer(const FString& PlayerId)
{
    HistoryByPlayer.Remove(PlayerId);
}
