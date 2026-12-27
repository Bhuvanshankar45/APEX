#include "VehicleNetworkSync.h"

namespace ApexVehicle
{

void FVehicleNetworkInterpolator::Reset()
{
    Buffer.clear();
}

void FVehicleNetworkInterpolator::PushSnapshot(const FVehicleNetworkSnapshot& Snapshot)
{
    // Discard stale out-of-order packets older than already-buffered newest if sequence regresses significantly
    if (!Buffer.empty() && Snapshot.ServerTimestampSec <= Buffer.back().ServerTimestampSec)
    {
        if (Snapshot.ServerTimestampSec == Buffer.back().ServerTimestampSec)
        {
            Buffer.back() = Snapshot;
            return;
        }
        // Insert sorted
        auto It = Buffer.begin();
        while (It != Buffer.end() && It->ServerTimestampSec < Snapshot.ServerTimestampSec) ++It;
        Buffer.insert(It, Snapshot);
    }
    else
    {
        Buffer.push_back(Snapshot);
    }

    while (Buffer.size() > Config.MaxBufferedSnapshots)
    {
        Buffer.pop_front();
    }
}

FVehicleNetworkSnapshot FVehicleNetworkInterpolator::SampleAtTime(double RenderTimestampSec) const
{
    if (Buffer.empty())
    {
        return FVehicleNetworkSnapshot{};
    }
    if (Buffer.size() == 1)
    {
        return Buffer.front();
    }

    const double TargetTime = RenderTimestampSec - Config.InterpolationDelaySec;

    // Before oldest buffered snapshot
    if (TargetTime <= Buffer.front().ServerTimestampSec)
    {
        return Buffer.front();
    }

    // Beyond newest snapshot -> bounded linear/velocity extrapolation
    if (TargetTime >= Buffer.back().ServerTimestampSec)
    {
        const FVehicleNetworkSnapshot& Latest = Buffer.back();
        const double ExtrapDt = Clamp(static_cast<float>(TargetTime - Latest.ServerTimestampSec),
                                      0.0f,
                                      static_cast<float>(Config.MaxExtrapolationSec));
        FVehicleNetworkSnapshot Out = Latest;
        Out.PositionMeters = Latest.PositionMeters + Latest.LinearVelocityMs * ExtrapDt;
        const float YawStep = Latest.AngularVelocityRadSec.Z * ExtrapDt;
        Out.Rotation = (FQuat4::FromAxisAngle(FVec3::Up(), YawStep) * Latest.Rotation).Normalized();
        for (int w = 0; w < 4; ++w)
        {
            Out.WheelSpinRad[w] = std::fmod(Latest.WheelSpinRad[w] + (Latest.SpeedMs / 0.34f) * ExtrapDt, 2.0f * kPi);
        }
        return Out;
    }

    // Find bracketing pair [A, B]
    size_t IdxB = 1;
    while (IdxB < Buffer.size() && Buffer[IdxB].ServerTimestampSec < TargetTime)
    {
        ++IdxB;
    }
    const FVehicleNetworkSnapshot& A = Buffer[IdxB - 1];
    const FVehicleNetworkSnapshot& B = Buffer[IdxB];
    const double Span = std::max(1e-5, B.ServerTimestampSec - A.ServerTimestampSec);
    const float Alpha = Clamp(static_cast<float>((TargetTime - A.ServerTimestampSec) / Span), 0.0f, 1.0f);

    FVehicleNetworkSnapshot Out = B;
    Out.ServerTimestampSec = TargetTime;
    Out.PositionMeters = FVec3::CubicHermite(
        A.PositionMeters,
        A.LinearVelocityMs * static_cast<float>(Span),
        B.PositionMeters,
        B.LinearVelocityMs * static_cast<float>(Span),
        Alpha);
    Out.Rotation = FQuat4::Slerp(A.Rotation, B.Rotation, Alpha);
    Out.LinearVelocityMs = FVec3::Lerp(A.LinearVelocityMs, B.LinearVelocityMs, Alpha);
    Out.AngularVelocityRadSec = FVec3::Lerp(A.AngularVelocityRadSec, B.AngularVelocityRadSec, Alpha);

    Out.SteeringInput = Lerp(A.SteeringInput, B.SteeringInput, Alpha);
    Out.ThrottleInput = Lerp(A.ThrottleInput, B.ThrottleInput, Alpha);
    Out.BrakeInput = Lerp(A.BrakeInput, B.BrakeInput, Alpha);
    Out.EngineRPM = Lerp(A.EngineRPM, B.EngineRPM, Alpha);
    Out.TurboBoostBar = Lerp(A.TurboBoostBar, B.TurboBoostBar, Alpha);
    Out.NitroRemaining = Lerp(A.NitroRemaining, B.NitroRemaining, Alpha);
    Out.SpeedMs = Lerp(A.SpeedMs, B.SpeedMs, Alpha);
    Out.DriftAngleDeg = Lerp(A.DriftAngleDeg, B.DriftAngleDeg, Alpha);
    Out.OverallIntegrity = Lerp(A.OverallIntegrity, B.OverallIntegrity, Alpha);

    Out.bHandbrake = (Alpha < 0.5f) ? A.bHandbrake : B.bHandbrake;
    Out.bNitroActive = (Alpha < 0.5f) ? A.bNitroActive : B.bNitroActive;
    Out.Gear = (Alpha < 0.5f) ? A.Gear : B.Gear;
    Out.bIsDrifting = (Alpha < 0.5f) ? A.bIsDrifting : B.bIsDrifting;

    for (int w = 0; w < 4; ++w)
    {
        Out.WheelSteerDeg[w] = Lerp(A.WheelSteerDeg[w], B.WheelSteerDeg[w], Alpha);
        Out.WheelSuspensionOffsetM[w] = Lerp(A.WheelSuspensionOffsetM[w], B.WheelSuspensionOffsetM[w], Alpha);
        // Handle 2*Pi wraparound smoothly on wheel spin
        float Diff = B.WheelSpinRad[w] - A.WheelSpinRad[w];
        if (Diff > kPi) Diff -= 2.0f * kPi;
        if (Diff < -kPi) Diff += 2.0f * kPi;
        Out.WheelSpinRad[w] = A.WheelSpinRad[w] + Diff * Alpha;
    }

    return Out;
}

std::vector<uint8_t> FVehicleNetworkInterpolator::SerializeBinary(const FVehicleNetworkSnapshot& S)
{
    std::vector<uint8_t> Bytes(sizeof(FVehicleNetworkSnapshot));
    std::memcpy(Bytes.data(), &S, sizeof(FVehicleNetworkSnapshot));
    return Bytes;
}

bool FVehicleNetworkInterpolator::DeserializeBinary(const std::vector<uint8_t>& Bytes, FVehicleNetworkSnapshot& OutS)
{
    if (Bytes.size() != sizeof(FVehicleNetworkSnapshot)) return false;
    std::memcpy(&OutS, Bytes.data(), sizeof(FVehicleNetworkSnapshot));
    return true;
}

} // namespace ApexVehicle
