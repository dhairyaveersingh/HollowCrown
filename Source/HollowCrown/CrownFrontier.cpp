#include "CrownGame.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"

namespace Crown {
UStaticMeshComponent* Shape(AActor*,const TCHAR*,FVector,FVector,uint32,bool=false,FRotator=FRotator::ZeroRotator);
AActor* Actor(UWorld*,FVector=FVector::ZeroVector);
void Torch(AActor*,FVector);
}
using namespace Crown;

int32 ACrownBuildSite::LivingCount() const
{
    int32 N=0; for(const ACrownDefender* D:Garrison) if(IsValid(D)&&!D->bDead) N++; return N;
}
FVector ACrownBuildSite::DeploymentOffset() const
{
    // Find a free slot rather than counting occupants: deaths must not cause overlapping placement.
    for(int32 I=0;I<Capacity();I++) {
        const FVector Slot((I-(Capacity()-1)*.5f)*100,0,SiteIndex==0?310:390);
        bool Taken=false; for(const ACrownDefender* D:Garrison) if(IsValid(D)&&!D->bDead&&FVector::Dist2D(D->Home,GetActorLocation()+Slot)<45) Taken=true;
        if(!Taken) return Slot;
    }
    return FVector::ZeroVector;
}
void ACrownGameMode::SetBattleCamera()
{
    UCameraComponent* View=Camera->GetCameraComponent();
    View->PostProcessSettings.bOverride_ColorGain=false;
    View->ProjectionMode=ECameraProjectionMode::Perspective;
    View->FieldOfView=54;
    const FVector Focus=FVector(6000,462,105)+CameraPan;
    const FVector Offset=FVector(0,-3440,3400)*BattleZoom;
    Camera->SetActorLocationAndRotation(Focus+Offset,(-Offset).Rotation());
}
void ACrownGameMode::ToggleOverworld()
{
    if(Phase!=ECrownPhase::Preparation||bPaused||bTavernOpen||bBeaconInspect) return;
    CancelPlacement();
    bOverworld=!bOverworld;
    if(bOverworld) {
        OverworldPreviousCamera=Camera->GetActorTransform();
        Camera->GetCameraComponent()->ProjectionMode=ECameraProjectionMode::Perspective;
        Camera->GetCameraComponent()->FieldOfView=58;
        const FVector Focus(6000,-1920,113);
        const FVector Offset(2720,-4650,5130);
        Camera->SetActorLocationAndRotation(Focus+Offset,(-Offset).Rotation());
        Notify(TEXT("SANCTUARY SURVEY / O returns to preparation."));
    } else SetBattleCamera();
}

