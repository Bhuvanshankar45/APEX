#include "ApexVehicleTestTrackActor.h"

#ifdef WITH_UNREAL_ENGINE

AApexVehicleTestTrackActor::AApexVehicleTestTrackActor()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AApexVehicleTestTrackActor::BeginPlay()
{
    Super::BeginPlay();
    TestTrack.ResetRace(TotalLaps);
    if (TrackedVehicle)
    {
        BindVehicle(TrackedVehicle);
    }
}

void AApexVehicleTestTrackActor::BindVehicle(AApexVehiclePawn* VehiclePawn)
{
    TrackedVehicle = VehiclePawn;
    if (!TrackedVehicle) return;

    auto& Core = TrackedVehicle->GetCoreController();
    Core.GetPhysics().SetGroundQuery([this](const ApexVehicle::FVec3& WorldPosM) {
        return TestTrack.QueryGround(WorldPosM);
    });
    Core.GetPhysics().ResetAtTransform(TestTrack.GetStartGridPosition(), TestTrack.GetStartGridRotation());
}

void AApexVehicleTestTrackActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!TrackedVehicle) return;

    auto& Core = TrackedVehicle->GetCoreController();
    const ApexVehicle::FVec3 Pos = Core.GetVehiclePosition();

    // Barrier collision response
    const auto BarrierHit = TestTrack.CheckBarrierCollision(Pos);
    if (BarrierHit.bCollided)
    {
        Core.GetPhysics().ApplyCollisionImpact(
            BarrierHit.ContactPointMeters,
            BarrierHit.ContactNormal,
            BarrierHit.PenetrationMeters);
    }

    TestTrack.UpdateProgress(DeltaTime, Pos);
    Core.SetRaceTelemetry(TestTrack.BuildRaceTelemetry());
}

#endif // WITH_UNREAL_ENGINE
