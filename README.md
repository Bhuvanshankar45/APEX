# Apex AAA Vehicle & Driving Gameplay System (UE5 C++)

Modular, independently testable vehicle and driving gameplay module built for **Unreal Engine 5.4+ (C++20)** with a zero-dependency standalone C++20 verification harness and built-in test track.

## Folder Structure

All 10 integration modules live under `Source/VehicleGameplay/`:

- `Vehicles/` — 6 vehicle archetypes (`Supercar`, `Hypercar`, `SportsCar`, `MuscleCar`, `DriftCar`, `RacingCar`) + detailed 3D interior & exterior procedural mesh generator (`FVehicleProceduralMeshGenerator`)
- `VehiclePhysics/` — Sub-stepped (120 Hz) Pacejka tire/slip solver, engine torque curves, auto/manual transmission, turbocharger + BOV, nitro boost, suspension, longitudinal/lateral weight transfer, ABS, TCS, drifting, Ackermann steering, collisions & localized damage (`FVehiclePhysicsSolver`)
- `VehicleControllers/` — Multi-device input processor (`Keyboard`, `Gamepad`, `SteeringWheel` with FFB, `TouchButtons`, `TiltSteering`) + JSON-serializable customizable control layout (`FVehicleInputProcessor`)
- `VehicleCameras/` — 5 camera modes (`ThirdPersonChase`, `FirstPersonCockpit`, `Hood`, `Bumper`, `Cinematic`) with quintic smooth transitions, speed/nitro FOV & shake (`FVehicleCameraSystem`)
- `VehicleCustomization/` — Paint, metallic/matte/pearlescent/satin/chrome finishes, body kits, spoilers, rims, tire compounds, exhausts, decals, neon, window tint, suspension geometry, engine/turbo/brake/transmission upgrades & tuning (`FVehicleCustomizationSystem`)
- `VehicleGarage/` — 3D showroom camera & turntable, 360° orbit, interior inspection, car selection, purchase economy, upgrades, customization & side-by-side vehicle comparison (`FVehicleGarageSystem`)
- `VehicleUI/` — Racing HUD data model (`Speedometer`, `RPM`, `Gear`, `Nitro`, `Position`, `Lap`, `Timers`, `Checkpoints`, `RaceProgress`, `MiniMap` integration interface)
- `VehicleAudio/` — Engine multi-harmonic synthesis, turbo whine & BOV, gear shift clunk, exhaust crackle, tire screech, gravel, wind, collision audio + real-time PCM synthesis (`FVehicleAudioEngine`)
- `VehicleEffects/` — Drift smoke, nitro flames, skidmark segments, glowing brake rotors, dust plumes, collision sparks & speed lines (`FVehicleEffectsSystem`)
- `VehicleIntegration/` — Official integration contract (`IVehicleController`), engine-agnostic `FVehicleNetworkSnapshot`, Cubic Hermite + SLERP network interpolator (`FVehicleNetworkInterpolator`), and `FVehicleControllerInstance`
- `TestTrack/` — Built-in 1.65 km closed-loop test circuit (`FVehicleTestTrack`)
- `UE5/` — Unreal Engine 5 Actors, Pawn (`AApexVehiclePawn`), Garage (`AApexVehicleGarageActor`), Test Track (`AApexVehicleTestTrackActor`), and UMG HUD (`UApexVehicleHUDWidget`)

## Integration Contract (`IVehicleController`)

Located in `Source/VehicleGameplay/VehicleIntegration/IVehicleController.h`:

- `InitializeVehicle(const FVehicleInitParams&)`
- `SetThrottle(float)`
- `SetBrake(float)`
- `SetSteering(float)`
- `SetHandbrake(bool)`
- `ActivateNitro(bool)`
- `GetVehicleSpeed()` (m/s)
- `GetVehicleRPM()`
- `GetVehicleGear()` (`-1=R`, `0=N`, `1..N`)
- `GetVehiclePosition()` (meters; `AApexVehiclePawn::GetVehiclePosition()` returns UE cm)
- `GetVehicleRotation()`

### Multiplayer Authority Separation

- Set `Authority = EVehicleControlAuthority::LocalSimulated` for the locally driven car; export `FVehicleNetworkSnapshot` at your replication tick rate.
- Set `Authority = EVehicleControlAuthority::RemoteInterpolated` for remote cars and feed `PushRemoteNetworkSnapshot(Snapshot)`. Local physics and local inputs are completely disabled on remote instances so controllers never conflict.

## Running Standalone Verification Tests

```bash
make test
```

## Opening in Unreal Engine 5

1. Open `ApexVehicleSystem.uproject` with Unreal Engine 5.4+.
2. Build the `VehicleGameplay` C++ module via Xcode / Visual Studio / UnrealBuildTool.
3. Place `AApexVehicleTestTrackActor` and `AApexVehiclePawn` in a level (or `AApexVehicleGarageActor` for the showroom).
