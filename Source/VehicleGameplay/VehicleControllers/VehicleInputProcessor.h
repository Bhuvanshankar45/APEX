#pragma once

/**
 * VehicleInputProcessor.h
 * Unified multi-device driving controller supporting Steering Wheel (with FFB),
 * Touch Steering Buttons, Tilt Steering (accelerometer/gyro), Gamepad, Keyboard,
 * and fully customizable control layouts + button positioning.
 */

#include "../VehiclePhysics/VehiclePhysicsSolver.h"

namespace ApexVehicle
{

enum class EVehicleAction : uint8_t
{
    Throttle = 0,
    BrakeReverse,
    SteerLeft,
    SteerRight,
    Handbrake,
    Nitro,
    ShiftUp,
    ShiftDown,
    ToggleTransmission,
    ToggleHeadlights,
    ToggleHighBeam,
    LeftIndicator,
    RightIndicator,
    HazardLights,
    CycleCamera
};

struct FTouchButtonLayout
{
    EVehicleAction Action = EVehicleAction::Throttle;
    float NormalizedX = 0.85f; // [0..1] screen X
    float NormalizedY = 0.80f; // [0..1] screen Y
    float Scale = 1.0f;        // [0.5..2.0]
    float Opacity = 0.78f;     // [0.1..1.0]
    bool bVisible = true;
};

struct FControlLayoutConfig
{
    EControlSource ActiveSource = EControlSource::Keyboard;

    // Keyboard bindings (human-readable key names compatible with UE FKey)
    std::map<EVehicleAction, std::string> KeyBindings;
    // Gamepad bindings
    std::map<EVehicleAction, std::string> GamepadBindings;
    // Customizable touch HUD layout
    std::vector<FTouchButtonLayout> TouchButtons;

    // Sensitivity & deadzone curves
    float SteeringDeadzone = 0.08f;
    float SteeringSensitivity = 0.88f;
    float SteeringLinearity = 1.65f;      // Gamma exponent (>1 gives finer center precision)
    float KeyboardSteerSpeed = 2.8f;      // Smooth progressive ramp for realistic street grip
    float KeyboardReturnSpeed = 5.8f;     // Crisp auto-center speed
    float SteeringWheelMaxLockDeg = 900.0f;
    float TiltMaxAngleDeg = 35.0f;        // Phone roll angle for full lock
    float TiltZeroOffsetDeg = 0.0f;       // Calibration offset
    float ForceFeedbackStrength = 0.85f;
    bool bInvertSteering = false;
    bool bTouchSteeringWheelMode = false; // false = left/right buttons, true = virtual wheel drag

    static FControlLayoutConfig CreateDefault();
    std::string SerializeToJson() const;
    bool DeserializeFromJson(const std::string& Json);
};

struct FRawDeviceInput
{
    // Keyboard digital flags
    bool bKeyThrottle = false;
    bool bKeyBrake = false;
    bool bKeySteerLeft = false;
    bool bKeySteerRight = false;
    bool bKeyHandbrake = false;
    bool bKeyNitro = false;
    bool bKeyShiftUp = false;
    bool bKeyShiftDown = false;
    bool bKeyToggleTransmission = false;
    bool bKeyHeadlights = false;
    bool bKeyHighBeam = false;
    bool bKeyLeftIndicator = false;
    bool bKeyRightIndicator = false;
    bool bKeyHazards = false;
    bool bKeyCycleCamera = false;

    // Gamepad analog values
    float GamepadLeftStickX = 0.0f;     // [-1..1]
    float GamepadRightTrigger = 0.0f;   // [0..1]
    float GamepadLeftTrigger = 0.0f;    // [0..1]
    bool bGamepadHandbrake = false;
    bool bGamepadNitro = false;
    bool bGamepadShiftUp = false;
    bool bGamepadShiftDown = false;

    // Steering wheel hardware values
    float WheelAxisNormalized = 0.0f;   // [-1..1] over configured lock range
    float WheelThrottlePedal = 0.0f;    // [0..1]
    float WheelBrakePedal = 0.0f;       // [0..1]
    bool bWheelPaddleUp = false;
    bool bWheelPaddleDown = false;
    bool bWheelHandbrake = false;
    bool bWheelNitro = false;

    // Touch HUD & Tilt sensor values
    bool bTouchLeft = false;
    bool bTouchRight = false;
    float TouchWheelAngleNormalized = 0.0f; // [-1..1] if virtual steering wheel dragged
    bool bTouchThrottle = false;
    bool bTouchBrake = false;
    bool bTouchHandbrake = false;
    bool bTouchNitro = false;
    bool bTouchShiftUp = false;
    bool bTouchShiftDown = false;
    float TiltRollDeg = 0.0f;           // Device tilt angle in degrees
};

struct FControllerHapticsOutput
{
    float SteeringWheelForceFeedback = 0.0f; // [-1..1] torque for FFB wheels
    float GamepadLowFreqRumble = 0.0f;       // [0..1] engine/collision/curb rumble
    float GamepadHighFreqRumble = 0.0f;      // [0..1] tire slip/ABS rumble
};

class VEH_API FVehicleInputProcessor
{
public:
    FVehicleInputProcessor();

    void SetLayoutConfig(const FControlLayoutConfig& Config) { Layout = Config; }
    const FControlLayoutConfig& GetLayoutConfig() const { return Layout; }
    FControlLayoutConfig& GetMutableLayoutConfig() { return Layout; }

    void RebindKey(EVehicleAction Action, const std::string& KeyName);
    void MoveTouchButton(EVehicleAction Action, float NormX, float NormY, float Scale, float Opacity);
    void CalibrateTiltZero(float CurrentTiltRollDeg);

    /** Process raw hardware inputs into smooth, speed-adapted FVehicleInputState */
    FVehicleInputState ProcessInput(
        float DeltaTimeSec,
        const FRawDeviceInput& Raw,
        float CurrentSpeedMs);

    /** Compute steering wheel FFB torque & gamepad rumble from live physics state */
    FControllerHapticsOutput ComputeHaptics(const FVehiclePhysicsState& PhysicsState) const;

private:
    float ApplyAnalogCurve(float RawVal) const;

    FControlLayoutConfig Layout;
    float CurrentSteer = 0.0f;
    float CurrentThrottle = 0.0f;
    float CurrentBrake = 0.0f;
};

} // namespace ApexVehicle
