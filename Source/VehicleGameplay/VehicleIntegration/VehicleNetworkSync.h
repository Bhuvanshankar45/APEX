#pragma once

/**
 * VehicleNetworkSync.h
 * Remote vehicle snapshot buffering, Cubic Hermite + SLERP interpolation,
 * bounded packet-loss extrapolation, and binary snapshot serialization.
 * Strictly isolated from local physics so local and remote controllers never conflict.
 */

#include "VehicleTypes.h"
#include <deque>

namespace ApexVehicle
{

struct FNetworkSyncConfig
{
    double InterpolationDelaySec = 0.085; // 85ms jitter buffer
    double MaxExtrapolationSec = 0.200;   // Bounded 200ms prediction if packets drop
    size_t MaxBufferedSnapshots = 32;
};

class VEH_API FVehicleNetworkInterpolator
{
public:
    void Configure(const FNetworkSyncConfig& InConfig) { Config = InConfig; }
    void Reset();

    void PushSnapshot(const FVehicleNetworkSnapshot& Snapshot);
    bool HasSnapshots() const { return !Buffer.empty(); }
    size_t GetBufferedCount() const { return Buffer.size(); }

    /** Sample smooth interpolated state at the given network/render clock time */
    FVehicleNetworkSnapshot SampleAtTime(double RenderTimestampSec) const;

    /** Compact engine-agnostic binary serialization (for custom UDP/WebRTC/Unreal net channels) */
    static std::vector<uint8_t> SerializeBinary(const FVehicleNetworkSnapshot& S);
    static bool DeserializeBinary(const std::vector<uint8_t>& Bytes, FVehicleNetworkSnapshot& OutS);

private:
    FNetworkSyncConfig Config;
    std::deque<FVehicleNetworkSnapshot> Buffer;
};

} // namespace ApexVehicle
