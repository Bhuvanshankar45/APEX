#pragma once

/**
 * VehicleEngineCompat.h
 * Dual-target math and engine compatibility layer for the Apex Vehicle Gameplay Module.
 *
 * - In Unreal Engine 5 builds (WITH_UNREAL_ENGINE / UE_GAME / UE_EDITOR), wraps UE core types
 *   and UCLASS/UPROPERTY metadata cleanly.
 * - In standalone C++20 builds (unit tests, integration tests, headless track simulation),
 *   provides deterministic, zero-dependency IEEE-754 equivalents using UE5 coordinate conventions:
 *   Left-handed Z-up (+X Forward, +Y Right, +Z Up).
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#if defined(UE_BUILD_DEVELOPMENT) || defined(UE_BUILD_DEBUG) || defined(UE_BUILD_SHIPPING) || defined(WITH_ENGINE)
#ifndef WITH_UNREAL_ENGINE
#define WITH_UNREAL_ENGINE 1
#endif
#endif

#ifdef WITH_UNREAL_ENGINE
#include "CoreMinimal.h"
#include "Math/Quat.h"
#include "Math/Rotator.h"
#include "Math/UnrealMathUtility.h"
#include "Math/Vector.h"
#define VEH_API VEHICLEGAMEPLAY_API
#else
#define VEH_API
#endif

namespace ApexVehicle
{

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr float kGravity = 9.80665f;
constexpr float kAirDensity = 1.225f;
constexpr float kMetersToUE = 100.0f;
constexpr float kUEToMeters = 0.01f;

inline float Clamp(float Value, float MinVal, float MaxVal)
{
    return std::max(MinVal, std::min(Value, MaxVal));
}

inline float Lerp(float A, float B, float Alpha)
{
    return A + (B - A) * Alpha;
}

inline float SmoothStep(float Alpha)
{
    const float T = Clamp(Alpha, 0.0f, 1.0f);
    return T * T * (3.0f - 2.0f * T);
}

inline float SmootherStep(float Alpha)
{
    const float T = Clamp(Alpha, 0.0f, 1.0f);
    return T * T * T * (T * (T * 6.0f - 15.0f) + 10.0f);
}

inline float MoveTowards(float Current, float Target, float MaxDelta)
{
    if (std::abs(Target - Current) <= MaxDelta)
    {
        return Target;
    }
    return Current + ((Target > Current) ? MaxDelta : -MaxDelta);
}

inline float MsToKmh(float MetersPerSec) { return MetersPerSec * 3.6f; }
inline float KmhToMs(float KmPerHour) { return KmPerHour / 3.6f; }
inline float MsToMph(float MetersPerSec) { return MetersPerSec * 2.23693629f; }

/** 3D vector following UE5 axes: X=Forward, Y=Right, Z=Up */
struct FVec3
{
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;

    constexpr FVec3() = default;
    constexpr FVec3(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}

    static constexpr FVec3 Zero() { return FVec3(0.0f, 0.0f, 0.0f); }
    static constexpr FVec3 Forward() { return FVec3(1.0f, 0.0f, 0.0f); }
    static constexpr FVec3 Right() { return FVec3(0.0f, 1.0f, 0.0f); }
    static constexpr FVec3 Up() { return FVec3(0.0f, 0.0f, 1.0f); }

    FVec3 operator+(const FVec3& O) const { return FVec3(X + O.X, Y + O.Y, Z + O.Z); }
    FVec3 operator-(const FVec3& O) const { return FVec3(X - O.X, Y - O.Y, Z - O.Z); }
    FVec3 operator-() const { return FVec3(-X, -Y, -Z); }
    FVec3 operator*(float S) const { return FVec3(X * S, Y * S, Z * S); }
    FVec3 operator/(float S) const { return (std::abs(S) > 1e-8f) ? FVec3(X / S, Y / S, Z / S) : Zero(); }

    FVec3& operator+=(const FVec3& O) { X += O.X; Y += O.Y; Z += O.Z; return *this; }
    FVec3& operator-=(const FVec3& O) { X -= O.X; Y -= O.Y; Z -= O.Z; return *this; }
    FVec3& operator*=(float S) { X *= S; Y *= S; Z *= S; return *this; }

    float Dot(const FVec3& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
    FVec3 Cross(const FVec3& O) const
    {
        return FVec3(
            Y * O.Z - Z * O.Y,
            Z * O.X - X * O.Z,
            X * O.Y - Y * O.X
        );
    }

    float SizeSquared() const { return X * X + Y * Y + Z * Z; }
    float Size() const { return std::sqrt(SizeSquared()); }
    float Size2D() const { return std::sqrt(X * X + Y * Y); }

    FVec3 Normalized() const
    {
        const float Len = Size();
        return (Len > 1e-6f) ? (*this / Len) : Zero();
    }

    static FVec3 Lerp(const FVec3& A, const FVec3& B, float Alpha)
    {
        return A + (B - A) * Alpha;
    }

    static FVec3 CubicHermite(const FVec3& P0, const FVec3& V0, const FVec3& P1, const FVec3& V1, float T)
    {
        const float T2 = T * T;
        const float T3 = T2 * T;
        const float H00 = 2.0f * T3 - 3.0f * T2 + 1.0f;
        const float H10 = T3 - 2.0f * T2 + T;
        const float H01 = -2.0f * T3 + 3.0f * T2;
        const float H11 = T3 - T2;
        return P0 * H00 + V0 * H10 + P1 * H01 + V1 * H11;
    }

#ifdef WITH_UNREAL_ENGINE
    FVector ToUE() const { return FVector(X, Y, Z); }
    FVector ToUECentimeters() const { return FVector(X * kMetersToUE, Y * kMetersToUE, Z * kMetersToUE); }
    static FVec3 FromUE(const FVector& V) { return FVec3(static_cast<float>(V.X), static_cast<float>(V.Y), static_cast<float>(V.Z)); }
    static FVec3 FromUECentimeters(const FVector& V) { return FVec3(static_cast<float>(V.X) * kUEToMeters, static_cast<float>(V.Y) * kUEToMeters, static_cast<float>(V.Z) * kUEToMeters); }
#endif
};

inline FVec3 operator*(float S, const FVec3& V) { return V * S; }

/** Euler angles in degrees matching UE5 FRotator (Pitch=Y-axis, Yaw=Z-axis, Roll=X-axis) */
struct FRotator3
{
    float Pitch = 0.0f;
    float Yaw = 0.0f;
    float Roll = 0.0f;

    constexpr FRotator3() = default;
    constexpr FRotator3(float InPitch, float InYaw, float InRoll)
        : Pitch(InPitch), Yaw(InYaw), Roll(InRoll) {}

    static float NormalizeAxis(float AngleDeg)
    {
        float A = std::fmod(AngleDeg, 360.0f);
        if (A > 180.0f) A -= 360.0f;
        if (A <= -180.0f) A += 360.0f;
        return A;
    }

#ifdef WITH_UNREAL_ENGINE
    FRotator ToUE() const { return FRotator(Pitch, Yaw, Roll); }
    static FRotator3 FromUE(const FRotator& R)
    {
        return FRotator3(static_cast<float>(R.Pitch), static_cast<float>(R.Yaw), static_cast<float>(R.Roll));
    }
#endif
};

/** Unit quaternion matching UE5 right-handed/left-handed Z-up yaw/pitch/roll conventions */
struct FQuat4
{
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;
    float W = 1.0f;

    constexpr FQuat4() = default;
    constexpr FQuat4(float InX, float InY, float InZ, float InW) : X(InX), Y(InY), Z(InZ), W(InW) {}

    static constexpr FQuat4 Identity() { return FQuat4(0.0f, 0.0f, 0.0f, 1.0f); }

    FQuat4 Normalized() const
    {
        const float Len = std::sqrt(X * X + Y * Y + Z * Z + W * W);
        if (Len < 1e-8f) return Identity();
        return FQuat4(X / Len, Y / Len, Z / Len, W / Len);
    }

    FQuat4 Conjugate() const { return FQuat4(-X, -Y, -Z, W); }

    FQuat4 operator*(const FQuat4& Q) const
    {
        return FQuat4(
            W * Q.X + X * Q.W + Y * Q.Z - Z * Q.Y,
            W * Q.Y - X * Q.Z + Y * Q.W + Z * Q.X,
            W * Q.Z + X * Q.Y - Y * Q.X + Z * Q.W,
            W * Q.W - X * Q.X - Y * Q.Y - Z * Q.Z
        );
    }

    FVec3 RotateVector(const FVec3& V) const
    {
        const FVec3 QVec(X, Y, Z);
        const FVec3 T = 2.0f * QVec.Cross(V);
        return V + W * T + QVec.Cross(T);
    }

    FVec3 UnrotateVector(const FVec3& V) const
    {
        return Conjugate().RotateVector(V);
    }

    FVec3 GetForwardVector() const { return RotateVector(FVec3::Forward()); }
    FVec3 GetRightVector() const { return RotateVector(FVec3::Right()); }
    FVec3 GetUpVector() const { return RotateVector(FVec3::Up()); }

    static FQuat4 FromAxisAngle(const FVec3& Axis, float AngleRad)
    {
        const FVec3 N = Axis.Normalized();
        const float Half = 0.5f * AngleRad;
        const float S = std::sin(Half);
        return FQuat4(N.X * S, N.Y * S, N.Z * S, std::cos(Half)).Normalized();
    }

    /** Constructs quaternion from Pitch (deg, around +Y), Yaw (deg, around +Z), Roll (deg, around +X) */
    static FQuat4 FromRotator(const FRotator3& R)
    {
        // Compose Yaw (Z) * Pitch (Y) * Roll (X)
        const FQuat4 QYaw = FromAxisAngle(FVec3::Up(), R.Yaw * kDegToRad);
        const FQuat4 QPitch = FromAxisAngle(FVec3::Right(), -R.Pitch * kDegToRad);
        const FQuat4 QRoll = FromAxisAngle(FVec3::Forward(), R.Roll * kDegToRad);
        return (QYaw * QPitch * QRoll).Normalized();
    }

    FRotator3 ToRotator() const
    {
        const FVec3 Fwd = GetForwardVector();
        const FVec3 Right = GetRightVector();
        const FVec3 Up = GetUpVector();

        const float YawRad = std::atan2(Fwd.Y, Fwd.X);
        const float Horiz = std::sqrt(Fwd.X * Fwd.X + Fwd.Y * Fwd.Y);
        const float PitchRad = std::atan2(Fwd.Z, Horiz);

        // Compute roll from local right/up around forward axis
        const FVec3 WorldUp(0.0f, 0.0f, 1.0f);
        const FVec3 FlatRight = WorldUp.Cross(Fwd).Normalized();
        float RollRad = 0.0f;
        if (FlatRight.SizeSquared() > 1e-6f)
        {
            const float CosR = Clamp(FlatRight.Dot(Right), -1.0f, 1.0f);
            const float SinR = Clamp(FlatRight.Dot(Up), -1.0f, 1.0f);
            RollRad = std::atan2(-SinR, CosR);
        }
        return FRotator3(PitchRad * kRadToDeg, YawRad * kRadToDeg, RollRad * kRadToDeg);
    }

    static FQuat4 Slerp(const FQuat4& A, const FQuat4& B, float Alpha)
    {
        FQuat4 Qa = A.Normalized();
        FQuat4 Qb = B.Normalized();
        float Dot = Qa.X * Qb.X + Qa.Y * Qb.Y + Qa.Z * Qb.Z + Qa.W * Qb.W;
        if (Dot < 0.0f)
        {
            Qb = FQuat4(-Qb.X, -Qb.Y, -Qb.Z, -Qb.W);
            Dot = -Dot;
        }
        if (Dot > 0.9995f)
        {
            return FQuat4(
                Lerp(Qa.X, Qb.X, Alpha),
                Lerp(Qa.Y, Qb.Y, Alpha),
                Lerp(Qa.Z, Qb.Z, Alpha),
                Lerp(Qa.W, Qb.W, Alpha)
            ).Normalized();
        }
        const float Theta0 = std::acos(Clamp(Dot, -1.0f, 1.0f));
        const float Theta = Theta0 * Alpha;
        const float SinTheta = std::sin(Theta);
        const float SinTheta0 = std::sin(Theta0);
        const float S0 = std::cos(Theta) - Dot * SinTheta / SinTheta0;
        const float S1 = SinTheta / SinTheta0;
        return FQuat4(
            S0 * Qa.X + S1 * Qb.X,
            S0 * Qa.Y + S1 * Qb.Y,
            S0 * Qa.Z + S1 * Qb.Z,
            S0 * Qa.W + S1 * Qb.W
        ).Normalized();
    }

#ifdef WITH_UNREAL_ENGINE
    FQuat ToUE() const { return FQuat(X, Y, Z, W); }
    static FQuat4 FromUE(const FQuat& Q)
    {
        return FQuat4(static_cast<float>(Q.X), static_cast<float>(Q.Y), static_cast<float>(Q.Z), static_cast<float>(Q.W));
    }
#endif
};

/** RGBA linear color */
struct FColor4
{
    float R = 1.0f;
    float G = 1.0f;
    float B = 1.0f;
    float A = 1.0f;

    constexpr FColor4() = default;
    constexpr FColor4(float InR, float InG, float InB, float InA = 1.0f)
        : R(InR), G(InG), B(InB), A(InA) {}

    static FColor4 Lerp(const FColor4& C0, const FColor4& C1, float Alpha)
    {
        return FColor4(
            ApexVehicle::Lerp(C0.R, C1.R, Alpha),
            ApexVehicle::Lerp(C0.G, C1.G, Alpha),
            ApexVehicle::Lerp(C0.B, C1.B, Alpha),
            ApexVehicle::Lerp(C0.A, C1.A, Alpha)
        );
    }

#ifdef WITH_UNREAL_ENGINE
    FLinearColor ToUE() const { return FLinearColor(R, G, B, A); }
    static FColor4 FromUE(const FLinearColor& C) { return FColor4(C.R, C.G, C.B, C.A); }
#endif
};

} // namespace ApexVehicle
