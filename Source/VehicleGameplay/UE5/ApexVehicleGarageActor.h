#pragma once

/**
 * ApexVehicleGarageActor.h
 * UE5 3D Showroom & Garage Actor with turntable stage, studio lighting,
 * 360-degree camera orbit, interior inspection, purchase/upgrade/customization/compare APIs.
 */

#ifdef WITH_UNREAL_ENGINE

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "../VehicleGarage/VehicleGarageSystem.h"
#include "../Vehicles/VehicleProceduralMesh.h"
#include "ApexVehicleGarageActor.generated.h"

UCLASS(Blueprintable)
class VEHICLEGAMEPLAY_API AApexVehicleGarageActor : public AActor
{
    GENERATED_BODY()

public:
    AApexVehicleGarageActor();

    UFUNCTION(BlueprintCallable, Category = "Garage|Camera")
    void OrbitShowroom(float DeltaYawDeg, float DeltaPitchDeg);

    UFUNCTION(BlueprintCallable, Category = "Garage|Camera")
    void ZoomShowroom(float DeltaMeters);

    UFUNCTION(BlueprintCallable, Category = "Garage|Camera")
    void ToggleInteriorInspection(bool bEnterInterior);

    UFUNCTION(BlueprintCallable, Category = "Garage|Camera")
    void SetAutoRotateTurntable(bool bAutoRotate);

    UFUNCTION(BlueprintCallable, Category = "Garage|Shop")
    bool SelectVehicle(const FString& VehicleId);

    UFUNCTION(BlueprintCallable, Category = "Garage|Shop")
    bool PurchaseSelectedVehicle();

    UFUNCTION(BlueprintCallable, Category = "Garage|Shop")
    bool UpgradeEngineStage(int32 StageIndex);

    UFUNCTION(BlueprintCallable, Category = "Garage|Customization")
    void SetPaintColor(FLinearColor PrimaryColor, int32 FinishIndex);

    ApexVehicle::FVehicleGarageSystem& GetGarageSystem() { return Garage; }

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

private:
    void RebuildShowcaseVehicle();

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> ShowroomRoot;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> TurntablePivot;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProceduralMeshComponent> ShowcaseChassisMesh;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> ShowroomCamera;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPointLightComponent> KeyLight;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPointLightComponent> RimLight;

    ApexVehicle::FVehicleGarageSystem Garage;
};

#endif // WITH_UNREAL_ENGINE
