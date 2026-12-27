#include "VehicleInputProcessor.h"
#include <sstream>

namespace ApexVehicle
{

FControlLayoutConfig FControlLayoutConfig::CreateDefault()
{
    FControlLayoutConfig C;
    C.KeyBindings = {
        {EVehicleAction::Throttle, "W"},
        {EVehicleAction::BrakeReverse, "S"},
        {EVehicleAction::SteerLeft, "A"},
        {EVehicleAction::SteerRight, "D"},
        {EVehicleAction::Handbrake, "SpaceBar"},
        {EVehicleAction::Nitro, "LeftShift"},
        {EVehicleAction::ShiftUp, "E"},
        {EVehicleAction::ShiftDown, "Q"},
        {EVehicleAction::ToggleTransmission, "T"},
        {EVehicleAction::ToggleHeadlights, "L"},
        {EVehicleAction::ToggleHighBeam, "K"},
        {EVehicleAction::LeftIndicator, "Z"},
        {EVehicleAction::RightIndicator, "X"},
        {EVehicleAction::HazardLights, "H"},
        {EVehicleAction::CycleCamera, "C"}
    };
    C.GamepadBindings = {
        {EVehicleAction::Throttle, "Gamepad_RightTriggerAxis"},
        {EVehicleAction::BrakeReverse, "Gamepad_LeftTriggerAxis"},
        {EVehicleAction::Handbrake, "Gamepad_FaceButton_Bottom"},
        {EVehicleAction::Nitro, "Gamepad_FaceButton_Left"},
        {EVehicleAction::ShiftUp, "Gamepad_RightShoulder"},
        {EVehicleAction::ShiftDown, "Gamepad_LeftShoulder"},
        {EVehicleAction::CycleCamera, "Gamepad_FaceButton_Top"}
    };
    C.TouchButtons = {
        {EVehicleAction::SteerLeft, 0.10f, 0.80f, 1.0f, 0.78f, true},
        {EVehicleAction::SteerRight, 0.24f, 0.80f, 1.0f, 0.78f, true},
        {EVehicleAction::BrakeReverse, 0.74f, 0.82f, 1.0f, 0.78f, true},
        {EVehicleAction::Throttle, 0.89f, 0.78f, 1.15f, 0.82f, true},
        {EVehicleAction::Handbrake, 0.74f, 0.62f, 0.90f, 0.72f, true},
        {EVehicleAction::Nitro, 0.89f, 0.56f, 0.95f, 0.85f, true},
        {EVehicleAction::ShiftUp, 0.92f, 0.36f, 0.80f, 0.70f, true},
        {EVehicleAction::ShiftDown, 0.82f, 0.36f, 0.80f, 0.70f, true}
    };
    return C;
}

std::string FControlLayoutConfig::SerializeToJson() const
{
    std::ostringstream Os;
    Os << "{\n"
       << "  \"activeSource\": " << static_cast<int>(ActiveSource) << ",\n"
       << "  \"deadzone\": " << SteeringDeadzone << ",\n"
       << "  \"sensitivity\": " << SteeringSensitivity << ",\n"
       << "  \"linearity\": " << SteeringLinearity << ",\n"
       << "  \"wheelLockDeg\": " << SteeringWheelMaxLockDeg << ",\n"
       << "  \"tiltMaxDeg\": " << TiltMaxAngleDeg << ",\n"
       << "  \"tiltZeroDeg\": " << TiltZeroOffsetDeg << ",\n"
       << "  \"ffbStrength\": " << ForceFeedbackStrength << ",\n"
       << "  \"invertSteering\": " << (bInvertSteering ? 1 : 0) << ",\n"
       << "  \"touchWheelMode\": " << (bTouchSteeringWheelMode ? 1 : 0) << ",\n"
       << "  \"keyThrottle\": \"" << (KeyBindings.count(EVehicleAction::Throttle) ? KeyBindings.at(EVehicleAction::Throttle) : "W") << "\",\n"
       << "  \"keyNitro\": \"" << (KeyBindings.count(EVehicleAction::Nitro) ? KeyBindings.at(EVehicleAction::Nitro) : "LeftShift") << "\"\n"
       << "}";
    return Os.str();
}

bool FControlLayoutConfig::DeserializeFromJson(const std::string& Json)
{
    auto ExtractFloat = [&](const std::string& Key, float& OutVal) -> bool {
        const std::string Search = "\"" + Key + "\":";
        size_t Pos = Json.find(Search);
        if (Pos == std::string::npos) return false;
        Pos += Search.size();
        while (Pos < Json.size() && (Json[Pos] == ' ' || Json[Pos] == '\t')) ++Pos;
        try { OutVal = std::stof(Json.substr(Pos)); return true; }
        catch (...) { return false; }
    };
    auto ExtractInt = [&](const std::string& Key, int& OutVal) -> bool {
        float F = 0.0f;
        if (!ExtractFloat(Key, F)) return false;
        OutVal = static_cast<int>(std::round(F));
        return true;
    };
    auto ExtractStr = [&](const std::string& Key, std::string& OutStr) -> bool {
        const std::string Search = "\"" + Key + "\": \"";
        size_t Pos = Json.find(Search);
        if (Pos == std::string::npos) return false;
        Pos += Search.size();
        size_t End = Json.find('"', Pos);
        if (End == std::string::npos) return false;
        OutStr = Json.substr(Pos, End - Pos);
        return true;
    };

    int Tmp = 0;
    if (ExtractInt("activeSource", Tmp)) ActiveSource = static_cast<EControlSource>(Tmp);
    ExtractFloat("deadzone", SteeringDeadzone);
    ExtractFloat("sensitivity", SteeringSensitivity);
    ExtractFloat("linearity", SteeringLinearity);
    ExtractFloat("wheelLockDeg", SteeringWheelMaxLockDeg);
    ExtractFloat("tiltMaxDeg", TiltMaxAngleDeg);
    ExtractFloat("tiltZeroDeg", TiltZeroOffsetDeg);
    ExtractFloat("ffbStrength", ForceFeedbackStrength);
    if (ExtractInt("invertSteering", Tmp)) bInvertSteering = (Tmp != 0);
    if (ExtractInt("touchWheelMode", Tmp)) bTouchSteeringWheelMode = (Tmp != 0);

    std::string KeyVal;
    if (ExtractStr("keyThrottle", KeyVal)) KeyBindings[EVehicleAction::Throttle] = KeyVal;
    if (ExtractStr("keyNitro", KeyVal)) KeyBindings[EVehicleAction::Nitro] = KeyVal;
    return true;
}

FVehicleInputProcessor::FVehicleInputProcessor()
    : Layout(FControlLayoutConfig::CreateDefault())
{
}

void FVehicleInputProcessor::RebindKey(EVehicleAction Action, const std::string& KeyName)
{
    Layout.KeyBindings[Action] = KeyName;
}

void FVehicleInputProcessor::MoveTouchButton(EVehicleAction Action, float NormX, float NormY, float Scale, float Opacity)
{
    for (auto& Btn : Layout.TouchButtons)
    {
        if (Btn.Action == Action)
        {
            Btn.NormalizedX = Clamp(NormX, 0.03f, 0.97f);
            Btn.NormalizedY = Clamp(NormY, 0.05f, 0.95f);
            Btn.Scale = Clamp(Scale, 0.5f, 2.0f);
            Btn.Opacity = Clamp(Opacity, 0.1f, 1.0f);
            return;
        }
    }
    Layout.TouchButtons.push_back({Action, Clamp(NormX, 0.03f, 0.97f), Clamp(NormY, 0.05f, 0.95f), Clamp(Scale, 0.5f, 2.0f), Clamp(Opacity, 0.1f, 1.0f), true});
}

void FVehicleInputProcessor::CalibrateTiltZero(float CurrentTiltRollDeg)
{
    Layout.TiltZeroOffsetDeg = CurrentTiltRollDeg;
}

float FVehicleInputProcessor::ApplyAnalogCurve(float RawVal) const
{
    const float AbsV = std::abs(RawVal);
    if (AbsV <= Layout.SteeringDeadzone) return 0.0f;
    const float Norm = Clamp((AbsV - Layout.SteeringDeadzone) / std::max(0.05f, 1.0f - Layout.SteeringDeadzone), 0.0f, 1.0f);
    const float Curved = std::pow(Norm, Clamp(Layout.SteeringLinearity, 0.5f, 3.0f)) * Layout.SteeringSensitivity;
    return Clamp(Curved, 0.0f, 1.0f) * ((RawVal >= 0.0f) ? 1.0f : -1.0f);
}

FVehicleInputState FVehicleInputProcessor::ProcessInput(
    float DeltaTimeSec,
    const FRawDeviceInput& Raw,
    float CurrentSpeedMs)
{
    const float Dt = Clamp(DeltaTimeSec, 0.0001f, 0.1f);
    FVehicleInputState Out;

    float TargetThrottle = 0.0f;
    float TargetBrake = 0.0f;
    float TargetSteer = 0.0f;
    bool bDigitalSteer = false;

    switch (Layout.ActiveSource)
    {
    case EControlSource::Keyboard:
    {
        TargetThrottle = Raw.bKeyThrottle ? 1.0f : 0.0f;
        TargetBrake = Raw.bKeyBrake ? 1.0f : 0.0f;
        TargetSteer = (Raw.bKeySteerRight ? 1.0f : 0.0f) - (Raw.bKeySteerLeft ? 1.0f : 0.0f);
        bDigitalSteer = true;
        break;
    }
    case EControlSource::Gamepad:
    {
        TargetThrottle = Clamp(Raw.GamepadRightTrigger, 0.0f, 1.0f);
        TargetBrake = Clamp(Raw.GamepadLeftTrigger, 0.0f, 1.0f);
        TargetSteer = ApplyAnalogCurve(Raw.GamepadLeftStickX);
        break;
    }
    case EControlSource::SteeringWheel:
    {
        TargetThrottle = Clamp(Raw.WheelThrottlePedal, 0.0f, 1.0f);
        TargetBrake = Clamp(Raw.WheelBrakePedal, 0.0f, 1.0f);
        const float LockScale = 900.0f / Clamp(Layout.SteeringWheelMaxLockDeg, 180.0f, 1080.0f);
        TargetSteer = Clamp(Raw.WheelAxisNormalized * LockScale * Layout.SteeringSensitivity, -1.0f, 1.0f);
        break;
    }
    case EControlSource::TouchButtons:
    {
        TargetThrottle = Raw.bTouchThrottle ? 1.0f : 0.0f;
        TargetBrake = Raw.bTouchBrake ? 1.0f : 0.0f;
        if (Layout.bTouchSteeringWheelMode)
        {
            TargetSteer = Clamp(Raw.TouchWheelAngleNormalized * Layout.SteeringSensitivity, -1.0f, 1.0f);
        }
        else
        {
            TargetSteer = (Raw.bTouchRight ? 1.0f : 0.0f) - (Raw.bTouchLeft ? 1.0f : 0.0f);
            bDigitalSteer = true;
        }
        break;
    }
    case EControlSource::TiltSteering:
    {
        TargetThrottle = Raw.bTouchThrottle ? 1.0f : (Raw.bKeyThrottle ? 1.0f : 0.0f);
        TargetBrake = Raw.bTouchBrake ? 1.0f : (Raw.bKeyBrake ? 1.0f : 0.0f);
        const float RelAngle = Raw.TiltRollDeg - Layout.TiltZeroOffsetDeg;
        const float NormTilt = Clamp(RelAngle / std::max(10.0f, Layout.TiltMaxAngleDeg), -1.0f, 1.0f);
        TargetSteer = ApplyAnalogCurve(NormTilt);
        break;
    }
    }

    if (Layout.bInvertSteering)
    {
        TargetSteer = -TargetSteer;
    }

    if (bDigitalSteer)
    {
        const float SpeedDamp = Lerp(1.0f, 0.55f, Clamp(CurrentSpeedMs / KmhToMs(220.0f), 0.0f, 1.0f));
        const float Rate = (std::abs(TargetSteer) > 0.05f)
            ? (Layout.KeyboardSteerSpeed * Layout.SteeringSensitivity * SpeedDamp)
            : Layout.KeyboardReturnSpeed;
        CurrentSteer = MoveTowards(CurrentSteer, TargetSteer, Rate * Dt);
    }
    else
    {
        CurrentSteer = Lerp(CurrentSteer, TargetSteer, Clamp(Dt * 22.0f, 0.0f, 1.0f));
    }

    CurrentThrottle = MoveTowards(CurrentThrottle, TargetThrottle, Dt * 10.0f);
    CurrentBrake = MoveTowards(CurrentBrake, TargetBrake, Dt * 12.0f);

    Out.Throttle = CurrentThrottle;
    Out.Brake = CurrentBrake;
    Out.Steering = CurrentSteer;
    Out.bHandbrake = Raw.bKeyHandbrake || Raw.bGamepadHandbrake || Raw.bWheelHandbrake || Raw.bTouchHandbrake;
    Out.bNitro = Raw.bKeyNitro || Raw.bGamepadNitro || Raw.bWheelNitro || Raw.bTouchNitro;
    Out.bShiftUpRequested = Raw.bKeyShiftUp || Raw.bGamepadShiftUp || Raw.bWheelPaddleUp || Raw.bTouchShiftUp;
    Out.bShiftDownRequested = Raw.bKeyShiftDown || Raw.bGamepadShiftDown || Raw.bWheelPaddleDown || Raw.bTouchShiftDown;
    Out.bToggleTransmissionRequested = Raw.bKeyToggleTransmission;
    Out.bToggleHeadlightsRequested = Raw.bKeyHeadlights;
    Out.bToggleHighBeamRequested = Raw.bKeyHighBeam;
    Out.bLeftIndicatorRequested = Raw.bKeyLeftIndicator;
    Out.bRightIndicatorRequested = Raw.bKeyRightIndicator;
    Out.bHazardLightsRequested = Raw.bKeyHazards;
    Out.bCameraCycleRequested = Raw.bKeyCycleCamera;

    return Out;
}

FControllerHapticsOutput FVehicleInputProcessor::ComputeHaptics(const FVehiclePhysicsState& P) const
{
    FControllerHapticsOutput H;

    // Self-aligning torque from front tire lateral forces + drift counter-steer pull
    const float FrontLatForce = 0.5f * (P.Wheels[0].LateralForceN + P.Wheels[1].LateralForceN);
    const float AligningTorque = Clamp(-FrontLatForce / 9500.0f, -0.75f, 0.75f);
    const float OffroadJitter = (P.Wheels[0].Surface == ESurfaceType::Gravel || P.Wheels[0].Surface == ESurfaceType::Dirt || P.Wheels[0].Surface == ESurfaceType::Curb)
        ? std::sin(static_cast<float>(P.SimulationTimeSec) * 65.0f) * Clamp(P.SpeedMs / 25.0f, 0.0f, 0.25f)
        : 0.0f;

    H.SteeringWheelForceFeedback = Clamp((AligningTorque + OffroadJitter) * Layout.ForceFeedbackStrength, -1.0f, 1.0f);

    // Gamepad dual-motor rumble
    const float CollisionRumble = P.Events.bCollisionThisFrame ? P.Events.LastCollisionSeverity : 0.0f;
    const float RoughSurfaceRumble = (P.Wheels[2].Surface == ESurfaceType::Gravel || P.Wheels[2].Surface == ESurfaceType::Curb)
        ? Clamp(P.SpeedMs / 35.0f, 0.0f, 0.5f) : 0.0f;
    const float ABSRumble = (P.Wheels[0].bABSActive || P.Wheels[1].bABSActive) ? 0.35f : 0.0f;
    const float TireSlipRumble = P.bIsDrifting ? Clamp(std::abs(P.DriftAngleDeg) / 45.0f, 0.15f, 0.65f) : 0.0f;

    H.GamepadLowFreqRumble = Clamp(std::max(CollisionRumble, RoughSurfaceRumble + ABSRumble * 0.5f), 0.0f, 1.0f);
    H.GamepadHighFreqRumble = Clamp(std::max(TireSlipRumble, ABSRumble) + (P.bNitroActive ? 0.20f : 0.0f), 0.0f, 1.0f);
    return H;
}

} // namespace ApexVehicle
