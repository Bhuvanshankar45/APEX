#pragma once

/**
 * ApexVehiclePawn.h
 * Unreal Engine 5 APawn adapter wrapping FVehicleControllerInstance.
 * - Procedural 3D interior & exterior meshes via UProceduralMeshComponent
 * - Dynamic PBR paint, glass tint, neon, headlight/brake/indicator emissive materials
 * - Articulated 4 wheels (steering, spin, camber, suspension heave) & rotating steering wheel
 * - Multi-mode UCameraComponent driven by FVehicleCameraSystem
 * - Real-time PCM USoundWaveProcedural audio driven by FVehicleAudioEngine
 * - Full Keyboard, Gamepad, Touch, Tilt, and Steering Wheel bindings
 * - Clean LocalSimulated vs RemoteInterpolated authority separation for multiplayer
 */

#ifdef WITH_UNREAL_ENGINE

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "../VehicleIntegration/VehicleControllerInstance.h"
#include "ApexVehiclePawn.generated.h"

UCLASS(Blueprintable)
class VEHICLEGAMEPLAY_API AApexVehiclePawn : public APawn
{
    GENERATED_BODY()

public:
    AApexVehiclePawn();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
    FString InitialVehicleId = TEXT("supercar_apex_v10");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Multiplayer")
    bool bIsRemoteReplicatedPawn = false;

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Contract")
    bool InitializeVehicleById(const FString& VehicleId, bool bRemoteAuthority);

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Contract")
    void SetThrottle(float ThrottleAmount);

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Contract")
    void SetBrake(float BrakeAmount);

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Contract")
    void SetSteering(float SteeringAmount);

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Contract")
    void SetHandbrake(bool bEngaged);

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Contract")
    void ActivateNitro(bool bActive);

    UFUNCTION(BlueprintPure, Category = "Vehicle|Contract")
    float GetVehicleSpeed() const;

    UFUNCTION(BlueprintPure, Category = "Vehicle|Contract")
    float GetVehicleRPM() const;

    UFUNCTION(BlueprintPure, Category = "Vehicle|Contract")
    int32 GetVehicleGear() const;

    UFUNCTION(BlueprintPure, Category = "Vehicle|Contract")
    FVector GetVehiclePosition() const;

    UFUNCTION(BlueprintPure, Category = "Vehicle|Contract")
    FRotator GetVehicleRotation() const;

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Camera")
    void CycleCamera();

    void OnHandbrakePressed();
    void OnHandbrakeReleased();
    void OnNitroPressed();
    void OnNitroReleased();
    void OnShiftUpPressed();
    void OnShiftDownPressed();

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Controls")
    void FeedTouchInput(bool bLeft, bool bRight, bool bThrottle, bool bBrake, bool bHandbrake, bool bNitro);

    UFUNCTION(BlueprintCallable, Category = "Vehicle|Controls")
    void FeedTiltRollDegrees(float RollDegrees);

    ApexVehicle::FVehicleControllerInstance& GetCoreController() { return CoreController; }
    const ApexVehicle::FVehicleControllerInstance& GetCoreController() const { return CoreController; }

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

private:
    void RebuildVisualMeshes();
    void UpdateVisualTransformsAndLights();
    void PumpProceduralAudio(float DeltaTime);

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> VehicleRoot;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProceduralMeshComponent> ChassisMesh;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProceduralMeshComponent> SteeringWheelMesh;

    UPROPERTY(VisibleAnywhere)
    TArray<TObjectPtr<UProceduralMeshComponent>> WheelMeshes;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> VehicleCamera;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpotLightComponent> HeadlightLeft;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpotLightComponent> HeadlightRight;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPointLightComponent> UnderbodyNeonLight;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UAudioComponent> EngineAudioComp;

    UPROPERTY()
    TObjectPtr<USoundWaveProcedural> ProceduralSoundWave;

    UPROPERTY()
    TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;

    ApexVehicle::FVehicleControllerInstance CoreController;
    ApexVehicle::FRawDeviceInput RawInput;
};

#endif // WITH_UNREAL_ENGINE
