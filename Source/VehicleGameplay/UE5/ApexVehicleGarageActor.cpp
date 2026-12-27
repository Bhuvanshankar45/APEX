#include "ApexVehicleGarageActor.h"

#ifdef WITH_UNREAL_ENGINE

AApexVehicleGarageActor::AApexVehicleGarageActor()
{
    PrimaryActorTick.bCanEverTick = true;

    ShowroomRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ShowroomRoot"));
    SetRootComponent(ShowroomRoot);

    TurntablePivot = CreateDefaultSubobject<USceneComponent>(TEXT("TurntablePivot"));
    TurntablePivot->SetupAttachment(ShowroomRoot);

    ShowcaseChassisMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ShowcaseChassisMesh"));
    ShowcaseChassisMesh->SetupAttachment(TurntablePivot);

    ShowroomCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ShowroomCamera"));
    ShowroomCamera->SetupAttachment(ShowroomRoot);

    KeyLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("KeyLight"));
    KeyLight->SetupAttachment(ShowroomRoot);
    KeyLight->SetRelativeLocation(FVector(350.0f, -250.0f, 320.0f));
    KeyLight->SetIntensity(18000.0f);

    RimLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RimLight"));
    RimLight->SetupAttachment(ShowroomRoot);
    RimLight->SetRelativeLocation(FVector(-380.0f, 280.0f, 260.0f));
    RimLight->SetIntensity(14000.0f);
}

void AApexVehicleGarageActor::BeginPlay()
{
    Super::BeginPlay();
    RebuildShowcaseVehicle();
}

void AApexVehicleGarageActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    Garage.UpdateShowroom(DeltaTime);

    const auto& S = Garage.GetShowroomState();
    TurntablePivot->SetRelativeRotation(FRotator(0.0f, S.TurntableYawDeg, 0.0f));
    ShowroomCamera->SetRelativeLocation(S.CameraPositionMeters.ToUECentimeters());
    ShowroomCamera->SetRelativeRotation(S.CameraRotation.ToUE());
    ShowroomCamera->SetFieldOfView(S.FieldOfViewDeg);
}

void AApexVehicleGarageActor::RebuildShowcaseVehicle()
{
    const auto Def = Garage.GetSelectedCustomizedDefinition();
    const auto App = ApexVehicle::FVehicleCustomizationSystem::BuildVisualAppearance(Garage.GetSelectedProfile());
    const auto MeshSet = ApexVehicle::FVehicleProceduralMeshGenerator::GenerateVehicleMeshes(Def, App);

    ShowcaseChassisMesh->ClearAllMeshSections();
    for (int32 i = 0; i < static_cast<int32>(MeshSet.ChassisSections.size()); ++i)
    {
        const auto& Sec = MeshSet.ChassisSections[i];
        TArray<FVector> Verts, Normals;
        TArray<FVector2D> UVs;
        TArray<int32> Tris;
        for (size_t k = 0; k < Sec.Vertices.size(); ++k)
        {
            Verts.Add(Sec.Vertices[k].ToUECentimeters());
            Normals.Add(k < Sec.Normals.size() ? Sec.Normals[k].ToUE() : FVector::UpVector);
            UVs.Add(FVector2D(0.0f, 0.0f));
        }
        for (int32 T : Sec.Triangles) Tris.Add(T);
        ShowcaseChassisMesh->CreateMeshSection(i, Verts, Tris, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
    }
}

void AApexVehicleGarageActor::OrbitShowroom(float DeltaYawDeg, float DeltaPitchDeg)
{
    Garage.OrbitCamera(DeltaYawDeg, DeltaPitchDeg);
}

void AApexVehicleGarageActor::ZoomShowroom(float DeltaMeters)
{
    Garage.ZoomCamera(DeltaMeters);
}

void AApexVehicleGarageActor::ToggleInteriorInspection(bool bEnterInterior)
{
    Garage.SetInteriorInspection(bEnterInterior);
}

void AApexVehicleGarageActor::SetAutoRotateTurntable(bool bAutoRotate)
{
    Garage.SetAutoRotateTurntable(bAutoRotate);
}

bool AApexVehicleGarageActor::SelectVehicle(const FString& VehicleId)
{
    const bool bOk = (Garage.SelectVehicle(TCHAR_TO_UTF8(*VehicleId)) == ApexVehicle::EGarageOperationResult::Success);
    if (bOk) RebuildShowcaseVehicle();
    return bOk;
}

bool AApexVehicleGarageActor::PurchaseSelectedVehicle()
{
    return Garage.PurchaseVehicle(Garage.GetSelectedVehicleId()) == ApexVehicle::EGarageOperationResult::Success;
}

bool AApexVehicleGarageActor::UpgradeEngineStage(int32 StageIndex)
{
    const auto Stage = static_cast<ApexVehicle::EUpgradeStage>(FMath::Clamp(StageIndex, 0, 3));
    const bool bOk = (Garage.PurchaseEngineUpgrade(Stage) == ApexVehicle::EGarageOperationResult::Success);
    if (bOk) RebuildShowcaseVehicle();
    return bOk;
}

void AApexVehicleGarageActor::SetPaintColor(FLinearColor PrimaryColor, int32 FinishIndex)
{
    const auto Finish = static_cast<ApexVehicle::EPaintFinish>(FMath::Clamp(FinishIndex, 0, 4));
    Garage.SetPaint(ApexVehicle::FColor4::FromUE(PrimaryColor), ApexVehicle::FColor4(0.1f, 0.1f, 0.12f, 1.0f), Finish);
    RebuildShowcaseVehicle();
}

#endif // WITH_UNREAL_ENGINE
