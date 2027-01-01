# Apex Horizon — World & Multiplayer Module (UE5 C++)

Modular Unreal Engine 5 C++ plugin (`WorldAndMultiplayer`) providing the open-world racing environment, dynamic weather/time-of-day, GPS/mini-map, traffic, 16-player authoritative dedicated server multiplayer, matchmaking, lobby, race management, AI opponents, social/leaderboards, progression, UI navigation, and anti-cheat security.

## Integration Contract for the Vehicle Developer

1. Implement `IVehicleIntegrationContract` (`Public/ServerIntegration/IVehicleIntegrationContract.h`) on your Vehicle Pawn:
   - `CaptureVehicleNetworkState()` -> returns `FVehicleNetworkState` (`PlayerId`, `VehicleId`, `Position`, `Rotation`, `Speed`, `Steering`, `Throttle`, `Brake`, `Gear`, `bNitroActive`, `NitroAmount`).
   - `ApplyNetworkVehicleState(State, bIsServerCorrection)` -> applies interpolated remote state or server correction.
   - `OnAssignedStartingGrid(GridTransform, bControlsLocked)` / `OnRaceControlsUnlocked()`.
   - `SetSurfaceGripMultiplier(GripMultiplier)` -> receives dynamic weather grip (`1.0` dry, `0.68` thunderstorm, `0.55` snow).
2. Bind to `UServerIntegrationSubsystem` (`Public/ServerIntegration/ServerIntegrationSubsystem.h`) events:
   - `OnPlayerJoinedRace`
   - `OnPlayerLeftRace`
   - `OnRaceStarted`
   - `OnCheckpointReached`
   - `OnRaceFinished`
   - `OnPlayerPositionUpdated`
