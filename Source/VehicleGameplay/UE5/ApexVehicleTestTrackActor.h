#pragma once

/**
 * ApexVehicleTestTrackActor.h
 * UE5 Actor hosting the built-in FVehicleTestTrack for standalone vehicle testing
 * (ground queries, barrier collisions, checkpoint progression, lap timing, and HUD feed).
 */

#ifdef WITH_UNREAL_ENGINE

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ApexVehiclePawn.h"
#include "../TestTrack/VehicleTestTrack.h"
#include "ApexVehicleTestTrackActor.generated.h"

UCLASS(Blueprintable)
class VEHICLEGAMEPLAY_API AApexVehicleTestTrackActor : public AActor
{
    GENERATED_BODY()

public:
    AApexVehicleTestTrackActor();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TestTrack")
    TObjectPtr<AApexVehiclePawn> TrackedVehicle;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TestTrack")
    int32 TotalLaps = 3;

    UFUNCTION(BlueprintCallable, Category = "TestTrack")
    void BindVehicle(AApexVehiclePawn* VehiclePawn);

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

private:
    ApexVehicle::FVehicleTestTrack TestTrack;
};

#endif // WITH_UNREAL_ENGINE
