#include "CrownDynamicBeacon.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ACrownDynamicBeacon::ACrownDynamicBeacon()
{
    PrimaryActorTick.bCanEverTick = true;
    // The crystal is the root, so its children move with it.
    CrystalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrystalMesh"));
    SetRootComponent(CrystalMesh);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    CrystalMesh->SetStaticMesh(Mesh.Object);
    CrystalMesh->SetMobility(EComponentMobility::Movable);
    CrystalMesh->SetRelativeScale3D(FVector(.75f,.75f,1.8f));
    CrystalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // Attach the light to the crystal in C++.
    BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
    BeaconLight->SetupAttachment(CrystalMesh);
    BeaconLight->SetMobility(EComponentMobility::Movable);
    BeaconLight->SetRelativeLocation(FVector(0,0,50));
    BeaconLight->SetLightColor(FLinearColor(.18f,.85f,1.f));
    BeaconLight->SetIntensity(18000.f);
    BeaconLight->SetAttenuationRadius(550.f);
    BeaconLight->SetCastShadows(false);
}
void ACrownDynamicBeacon::BeginPlay()
{
    Super::BeginPlay();
    // Start at the editable position and rotation.
    SetActorLocation(InitialLocation);
    SetActorRotation(InitialRotation);
    auto* Base = LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if(auto* Material = UMaterialInstanceDynamic::Create(Base,this))
    {
        Material->SetVectorParameterValue(TEXT("Color"),FLinearColor(.09f,.55f,.72f));
        CrystalMesh->SetMaterial(0,Material);
    }
}
void ACrownDynamicBeacon::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // DeltaSeconds keeps the rotation speed consistent across frame rates.
    AddActorLocalRotation(FRotator(0,RotationInput * RotationSpeed * DeltaSeconds,0));
}
void ACrownDynamicBeacon::SetRotationInput(float Axis)
{
    RotationInput = FMath::Clamp(Axis,-1.f,1.f);
}
void ACrownDynamicBeacon::ToggleLight()
{
    // K switches the point light on or off.
    BeaconLight->ToggleVisibility();
}
void ACrownDynamicBeacon::ToggleSatellite()
{
    if(IsValid(SatelliteMesh))
    {
        // Remove the component and release our reference.
        SatelliteMesh->DestroyComponent();
        SatelliteMesh = nullptr;
        return;
    }
    // Create an owned component and attach it before registering it.
    SatelliteMesh = NewObject<UStaticMeshComponent>(this);
    AddInstanceComponent(SatelliteMesh);
    SatelliteMesh->SetupAttachment(CrystalMesh);
    SatelliteMesh->SetStaticMesh(CrystalMesh->GetStaticMesh());
    SatelliteMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SatelliteMesh->SetRelativeLocation(FVector(155,0,0));
    SatelliteMesh->SetRelativeScale3D(FVector(.45f,.45f,.45f));
    SatelliteMesh->SetMaterial(0,CrystalMesh->GetMaterial(0));
    // Register it with the world so it appears during play.
    SatelliteMesh->RegisterComponent();
}
