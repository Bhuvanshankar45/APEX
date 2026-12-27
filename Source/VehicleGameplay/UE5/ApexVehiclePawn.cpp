#include "ApexVehiclePawn.h"

#ifdef WITH_UNREAL_ENGINE

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{

void UploadMeshSection(
    UProceduralMeshComponent* Comp,
    int32 SectionIdx,
    const ApexVehicle::FProceduralMeshData& Data,
    UMaterialInterface* Mat)
{
    TArray<FVector> Verts;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<int32> Tris;
    Verts.Reserve(Data.Vertices.size());
    Normals.Reserve(Data.Normals.size());
    UVs.Reserve(Data.Vertices.size());
    Tris.Reserve(Data.Triangles.size());

    for (size_t i = 0; i < Data.Vertices.size(); ++i)
    {
        Verts.Add(Data.Vertices[i].ToUECentimeters());
        Normals.Add(i < Data.Normals.size() ? Data.Normals[i].ToUE() : FVector::UpVector);
        const float U = (i * 2 + 1 < Data.UVs.size()) ? Data.UVs[i * 2] : 0.0f;
        const float V = (i * 2 + 1 < Data.UVs.size()) ? Data.UVs[i * 2 + 1] : 0.0f;
        UVs.Add(FVector2D(U, V));
    }
    for (int32 T : Data.Triangles)
    {
        Tris.Add(T);
    }

    Comp->CreateMeshSection(SectionIdx, Verts, Tris, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
    if (Mat)
    {
        Comp->SetMaterial(SectionIdx, Mat);
    }
}

} // namespace

AApexVehiclePawn::AApexVehiclePawn()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessPlayer = EAutoReceiveInput::Disabled;

    VehicleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VehicleRoot"));
    SetRootComponent(VehicleRoot);

    ChassisMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ChassisMesh"));
    ChassisMesh->SetupAttachment(VehicleRoot);

    SteeringWheelMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SteeringWheelMesh"));
    SteeringWheelMesh->SetupAttachment(ChassisMesh);

    for (int32 i = 0; i < 4; ++i)
    {
        const FName WName(*FString::Printf(TEXT("WheelMesh_%d"), i));
        UProceduralMeshComponent* W = CreateDefaultSubobject<UProceduralMeshComponent>(WName);
        W->SetupAttachment(VehicleRoot);
        WheelMeshes.Add(W);
    }

    VehicleCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("VehicleCamera"));
    VehicleCamera->SetupAttachment(VehicleRoot);
    VehicleCamera->bUsePawnControlRotation = false;

    HeadlightLeft = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadlightLeft"));
    HeadlightLeft->SetupAttachment(ChassisMesh);
    HeadlightLeft->SetIntensity(0.0f);

    HeadlightRight = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadlightRight"));
    HeadlightRight->SetupAttachment(ChassisMesh);
    HeadlightRight->SetIntensity(0.0f);

    UnderbodyNeonLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("UnderbodyNeonLight"));
    UnderbodyNeonLight->SetupAttachment(ChassisMesh);
    UnderbodyNeonLight->SetIntensity(0.0f);

    EngineAudioComp = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudioComp"));
    EngineAudioComp->SetupAttachment(VehicleRoot);
    EngineAudioComp->bAutoActivate = true;
}

void AApexVehiclePawn::BeginPlay()
{
    Super::BeginPlay();
    InitializeVehicleById(InitialVehicleId, bIsRemoteReplicatedPawn);

    ProceduralSoundWave = NewObject<USoundWaveProcedural>(this);
    ProceduralSoundWave->SetSampleRate(44100);
    ProceduralSoundWave->NumChannels = 1;
    ProceduralSoundWave->Duration = INDEFINITELY_LOOPING_DURATION;
    ProceduralSoundWave->SoundGroup = SOUNDGROUP_Effects;
    ProceduralSoundWave->bLooping = false;
    EngineAudioComp->SetSound(ProceduralSoundWave);
    EngineAudioComp->Play();
}

bool AApexVehiclePawn::InitializeVehicleById(const FString& VehicleId, bool bRemoteAuthority)
{
    ApexVehicle::FVehicleInitParams Params;
    Params.VehicleId = TCHAR_TO_UTF8(*VehicleId);
    Params.Authority = bRemoteAuthority
        ? ApexVehicle::EVehicleControlAuthority::RemoteInterpolated
        : ApexVehicle::EVehicleControlAuthority::LocalSimulated;
    Params.StartPositionMeters = ApexVehicle::FVec3::FromUECentimeters(GetActorLocation());
    Params.StartRotation = ApexVehicle::FQuat4::FromUE(GetActorQuat());

    if (!CoreController.InitializeVehicle(Params))
    {
        return false;
    }

    // Bind UE5 world line-trace ground surface query when local
    if (!bRemoteAuthority)
    {
        CoreController.GetPhysics().SetGroundQuery([this](const ApexVehicle::FVec3& WorldPosM) -> ApexVehicle::FGroundContactSample {
            ApexVehicle::FGroundContactSample Sample;
            UWorld* World = GetWorld();
            if (!World) return Sample;

            const FVector Start = (WorldPosM + ApexVehicle::FVec3(0.0f, 0.0f, 1.5f)).ToUECentimeters();
            const FVector End = (WorldPosM - ApexVehicle::FVec3(0.0f, 0.0f, 3.0f)).ToUECentimeters();
            FHitResult Hit;
            FCollisionQueryParams QParams;
            QParams.AddIgnoredActor(this);
            if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QParams))
            {
                Sample.bHit = true;
                Sample.GroundHeightMeters = static_cast<float>(Hit.ImpactPoint.Z) * ApexVehicle::kUEToMeters;
                Sample.GroundNormal = ApexVehicle::FVec3::FromUE(Hit.ImpactNormal);
            }
            return Sample;
        });

        CoreController.GetCameraSystem().SetCollisionProbe([this](const ApexVehicle::FVec3& StartM, const ApexVehicle::FVec3& EndM, ApexVehicle::FVec3& OutHitM) -> bool {
            UWorld* World = GetWorld();
            if (!World) return false;
            FHitResult Hit;
            FCollisionQueryParams QParams;
            QParams.AddIgnoredActor(this);
            if (World->LineTraceSingleByChannel(Hit, StartM.ToUECentimeters(), EndM.ToUECentimeters(), ECC_Camera, QParams))
            {
                OutHitM = ApexVehicle::FVec3::FromUECentimeters(Hit.ImpactPoint);
                return true;
            }
            return false;
        });
    }

    RebuildVisualMeshes();
    return true;
}

void AApexVehiclePawn::RebuildVisualMeshes()
{
    const auto& MeshSet = CoreController.GetMeshSet();
    const auto& Spec = CoreController.GetResolvedSpec();
    ChassisMesh->ClearAllMeshSections();

    for (int32 i = 0; i < static_cast<int32>(MeshSet.ChassisSections.size()); ++i)
    {
        UploadMeshSection(ChassisMesh, i, MeshSet.ChassisSections[i], nullptr);
    }

    SteeringWheelMesh->ClearAllMeshSections();
    UploadMeshSection(SteeringWheelMesh, 0, MeshSet.SteeringWheelMesh, nullptr);
    SteeringWheelMesh->SetRelativeLocation(MeshSet.SteeringWheelPivot.ToUECentimeters());

    for (int32 w = 0; w < 4; ++w)
    {
        WheelMeshes[w]->ClearAllMeshSections();
        for (int32 p = 0; p < static_cast<int32>(MeshSet.WheelAssemblies[w].size()); ++p)
        {
            UploadMeshSection(WheelMeshes[w], p, MeshSet.WheelAssemblies[w][p], nullptr);
        }
    }

    const float HalfL = Spec.Chassis.LengthMeters * 0.5f * ApexVehicle::kMetersToUE;
    const float HalfW = Spec.Chassis.WidthMeters * 0.35f * ApexVehicle::kMetersToUE;
    HeadlightLeft->SetRelativeLocation(FVector(HalfL, -HalfW, 55.0f));
    HeadlightRight->SetRelativeLocation(FVector(HalfL, HalfW, 55.0f));
    UnderbodyNeonLight->SetRelativeLocation(FVector(0.0f, 0.0f, 15.0f));
}

void AApexVehiclePawn::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!bIsRemoteReplicatedPawn && IsPlayerControlled())
    {
        CoreController.ProcessRawDeviceInput(DeltaTime, RawInput);
    }

    CoreController.TickVehicle(DeltaTime);
    UpdateVisualTransformsAndLights();
    PumpProceduralAudio(DeltaTime);
}

void AApexVehiclePawn::UpdateVisualTransformsAndLights()
{
    const auto& P = CoreController.GetActivePresentationState();
    const auto& Spec = CoreController.GetResolvedSpec();
    const auto& App = CoreController.GetVisualAppearance();

    SetActorLocationAndRotation(P.PositionMeters.ToUECentimeters(), P.Rotation.ToUE());

    // Animate rotating cockpit steering wheel
    SteeringWheelMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, P.VisualSteerWheelAngleDeg));

    // Animate all 4 wheels (position, suspension offset, camber, steer, spin)
    const float FrontX = Spec.Chassis.WheelbaseMeters * (1.0f - Spec.Chassis.FrontWeightBias);
    const float RearX = -Spec.Chassis.WheelbaseMeters * Spec.Chassis.FrontWeightBias;
    const float HalfTrack = Spec.Chassis.TrackWidthMeters * 0.5f;
    const FVector WheelBasePos[4] = {
        FVector(FrontX, -HalfTrack, Spec.Tires.RadiusMeters) * ApexVehicle::kMetersToUE,
        FVector(FrontX,  HalfTrack, Spec.Tires.RadiusMeters) * ApexVehicle::kMetersToUE,
        FVector(RearX,  -HalfTrack, Spec.Tires.RadiusMeters) * ApexVehicle::kMetersToUE,
        FVector(RearX,   HalfTrack, Spec.Tires.RadiusMeters) * ApexVehicle::kMetersToUE
    };

    for (int32 w = 0; w < 4; ++w)
    {
        const auto& WT = P.Wheels[w];
        FVector Pos = WheelBasePos[w];
        Pos.Z += WT.SuspensionOffsetMeters * ApexVehicle::kMetersToUE;
        WheelMeshes[w]->SetRelativeLocation(Pos);

        const float Camber = (w < 2 ? App.FrontCamberDeg : App.RearCamberDeg) * ((w == 0 || w == 2) ? 1.0f : -1.0f);
        const float SpinDeg = WT.SpinAngleRad * ApexVehicle::kRadToDeg;
        WheelMeshes[w]->SetRelativeRotation(FRotator(-SpinDeg, WT.SteerAngleDeg, Camber));
    }

    // Update camera
    if (IsPlayerControlled())
    {
        const auto& CamOut = CoreController.GetLastCameraOutput();
        VehicleCamera->SetWorldLocationAndRotation(CamOut.WorldPositionMeters.ToUECentimeters(), CamOut.WorldRotation.ToUE());
        VehicleCamera->SetFieldOfView(CamOut.FieldOfViewDeg);
    }

    // Update headlights & neon
    const float HeadIntensity = P.Lighting.bHeadlightsHigh ? 24000.0f : (P.Lighting.bHeadlightsLow ? 11000.0f : 0.0f);
    HeadlightLeft->SetIntensity(HeadIntensity);
    HeadlightRight->SetIntensity(HeadIntensity);
    UnderbodyNeonLight->SetLightColor(App.NeonColor.ToUE());
    UnderbodyNeonLight->SetIntensity(App.bNeonEnabled ? 4500.0f : 0.0f);
}

void AApexVehiclePawn::PumpProceduralAudio(float DeltaTime)
{
    if (!ProceduralSoundWave) return;
    constexpr int32 SampleRate = 44100;
    const int32 SamplesNeeded = FMath::Clamp(static_cast<int32>(DeltaTime * SampleRate), 128, 4096);
    if (ProceduralSoundWave->GetAvailableAudioByteCount() > SampleRate * 2 * 0.12f) return;

    TArray<float> FloatBuf;
    FloatBuf.SetNumUninitialized(SamplesNeeded);
    CoreController.GetAudioEngine().SynthesizeAudioBlock(FloatBuf.GetData(), SamplesNeeded, SampleRate);

    TArray<int16> Pcm16;
    Pcm16.SetNumUninitialized(SamplesNeeded);
    for (int32 i = 0; i < SamplesNeeded; ++i)
    {
        Pcm16[i] = static_cast<int16>(FMath::Clamp(FloatBuf[i], -1.0f, 1.0f) * 32767.0f);
    }
    ProceduralSoundWave->QueueAudio(reinterpret_cast<const uint8*>(Pcm16.GetData()), Pcm16.Num() * sizeof(int16));
}

void AApexVehiclePawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AApexVehiclePawn::SetThrottle);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AApexVehiclePawn::SetSteering);
    PlayerInputComponent->BindAction(TEXT("Handbrake"), IE_Pressed, this, &AApexVehiclePawn::OnHandbrakePressed);
    PlayerInputComponent->BindAction(TEXT("Handbrake"), IE_Released, this, &AApexVehiclePawn::OnHandbrakeReleased);
    PlayerInputComponent->BindAction(TEXT("Nitro"), IE_Pressed, this, &AApexVehiclePawn::OnNitroPressed);
    PlayerInputComponent->BindAction(TEXT("Nitro"), IE_Released, this, &AApexVehiclePawn::OnNitroReleased);
    PlayerInputComponent->BindAction(TEXT("ShiftUp"), IE_Pressed, this, &AApexVehiclePawn::OnShiftUpPressed);
    PlayerInputComponent->BindAction(TEXT("ShiftDown"), IE_Pressed, this, &AApexVehiclePawn::OnShiftDownPressed);
    PlayerInputComponent->BindAction(TEXT("CycleCamera"), IE_Pressed, this, &AApexVehiclePawn::CycleCamera);
}

void AApexVehiclePawn::OnHandbrakePressed() { SetHandbrake(true); }
void AApexVehiclePawn::OnHandbrakeReleased() { SetHandbrake(false); }
void AApexVehiclePawn::OnNitroPressed() { ActivateNitro(true); }
void AApexVehiclePawn::OnNitroReleased() { ActivateNitro(false); }
void AApexVehiclePawn::OnShiftUpPressed() { CoreController.ShiftUp(); }
void AApexVehiclePawn::OnShiftDownPressed() { CoreController.ShiftDown(); }

void AApexVehiclePawn::SetThrottle(float ThrottleAmount)
{
    RawInput.bKeyThrottle = (ThrottleAmount > 0.1f);
    RawInput.GamepadRightTrigger = FMath::Clamp(ThrottleAmount, 0.0f, 1.0f);
    CoreController.SetThrottle(ThrottleAmount);
}

void AApexVehiclePawn::SetBrake(float BrakeAmount)
{
    RawInput.bKeyBrake = (BrakeAmount > 0.1f);
    RawInput.GamepadLeftTrigger = FMath::Clamp(BrakeAmount, 0.0f, 1.0f);
    CoreController.SetBrake(BrakeAmount);
}

void AApexVehiclePawn::SetSteering(float SteeringAmount)
{
    RawInput.GamepadLeftStickX = FMath::Clamp(SteeringAmount, -1.0f, 1.0f);
    CoreController.SetSteering(SteeringAmount);
}

void AApexVehiclePawn::SetHandbrake(bool bEngaged)
{
    RawInput.bKeyHandbrake = bEngaged;
    CoreController.SetHandbrake(bEngaged);
}

void AApexVehiclePawn::ActivateNitro(bool bActive)
{
    RawInput.bKeyNitro = bActive;
    CoreController.ActivateNitro(bActive);
}

void AApexVehiclePawn::CycleCamera() { CoreController.GetCameraSystem().CycleCameraMode(); }

void AApexVehiclePawn::FeedTouchInput(bool bLeft, bool bRight, bool bThrottle, bool bBrake, bool bHandbrake, bool bNitro)
{
    CoreController.GetInputProcessor().GetMutableLayoutConfig().ActiveSource = ApexVehicle::EControlSource::TouchButtons;
    RawInput.bTouchLeft = bLeft;
    RawInput.bTouchRight = bRight;
    RawInput.bTouchThrottle = bThrottle;
    RawInput.bTouchBrake = bBrake;
    RawInput.bTouchHandbrake = bHandbrake;
    RawInput.bTouchNitro = bNitro;
}

void AApexVehiclePawn::FeedTiltRollDegrees(float RollDegrees)
{
    CoreController.GetInputProcessor().GetMutableLayoutConfig().ActiveSource = ApexVehicle::EControlSource::TiltSteering;
    RawInput.TiltRollDeg = RollDegrees;
}

float AApexVehiclePawn::GetVehicleSpeed() const { return CoreController.GetVehicleSpeed(); }
float AApexVehiclePawn::GetVehicleRPM() const { return CoreController.GetVehicleRPM(); }
int32 AApexVehiclePawn::GetVehicleGear() const { return CoreController.GetVehicleGear(); }
FVector AApexVehiclePawn::GetVehiclePosition() const { return CoreController.GetVehiclePosition().ToUECentimeters(); }
FRotator AApexVehiclePawn::GetVehicleRotation() const { return CoreController.GetVehicleRotation().ToRotator().ToUE(); }

#endif // WITH_UNREAL_ENGINE
