#include "CrownGame.h"
#include "CrownArt.h"
#include "CrownFabMesh.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace Crown
{
    AActor* Actor(UWorld*, FVector);
    USkeletalMeshComponent* FabModel(AActor*,const FString&,float,float);
    USkeletalMeshComponent* RecruitModel(AActor*,ERecruitClass,float,float);
    void Animate(USkeletalMeshComponent*,const FString&);
}

void ACrownGameMode::BuildPortraitStage()
{
    // A live bust shot in a side chapel. The entire set uses the same materials
    // as the playable crypt, including the fires reflected in the armour.
    PortraitStage=Crown::Actor(GetWorld(),FVector(-5700,0,0));
    PortraitStage->Tags.Add(TEXT("CrownBatch"));
    for (int32 Bay=-2; Bay<=2; ++Bay)
    {
        const float X=Bay*340.f;
        Crown::MedievalMesh(PortraitStage,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Wall_Decorative_A"),
            FVector(X,650,-70),FVector(342,90,540));
        Crown::MedievalMesh(PortraitStage,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Pillar"),
            FVector(X-170,480,-55),FVector(105,106,530));
    }
    Crown::MedievalMesh(PortraitStage,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Wall"),
        FVector(0,728,-75),FVector(1500,75,775));
    for (float X:{-220.f,150.f,365.f})
    {
        Crown::MedievalMesh(PortraitStage,TEXT("Props"),TEXT("SM_Statue_Hooded"),
            FVector(X,435,0),FVector(0,0,340));
        Crown::WorldLight(PortraitStage,FVector(X,316,150),FLinearColor(.09,.50,.72),15000,330);
        Crown::WorldEmitter(PortraitStage,TEXT("/Game/MedievalDungeon/Particles/P_Pit_Fire.P_Pit_Fire"),
            FVector(X*.64f,230,49),.82f);
        Crown::WorldLight(PortraitStage,FVector(X*.64f,202,100),FLinearColor(1,.27,.056),6100,230);
    }
    Crown::WorldLight(PortraitStage,FVector(104,-111,229),FLinearColor(1,.63,.36),6100,315,true);
    Crown::WorldLight(PortraitStage,FVector(-86,59,179),FLinearColor(.11,.68,1),11000,213);
    Crown::WorldLight(PortraitStage,FVector(76,46,114),FLinearColor(1,.25,.045),5600,176);
    Crown::WorldEmitter(PortraitStage,TEXT("/Game/SoulCave/Effects/Particles/Dust/P_DustFlow_Mobile.P_DustFlow_Mobile"),
        FVector(0,-55,135),.38f);
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        TInlineComponentArray<UPointLightComponent*> Lights(*It);
        for (auto* Light:Lights)
            if (Light->GetLightColor().R > Light->GetLightColor().B*2.f)
                FireLights.Add(Light);
    }
}

void ACrownGameMode::ShowPortrait(int32 Role)
{
    if (PortraitRole==Role && Portrait) return;
    if (Portrait) Portrait->DestroyComponent();
    PortraitRole=Role;
    PortraitAge=0.f;
    Portrait=Role==4 ? Crown::FabModel(PortraitStage,TEXT("Greystone"),185,0)
                     : Crown::RecruitModel(PortraitStage,ERecruitClass(Role),190,0);
    if (!Portrait) return;
    Portrait->AddRelativeRotation(FRotator(0,Role==4?205:(Role==0?226:198),0));
    Portrait->SetForcedLOD(1);
    if(auto* Fab=Cast<UCrownFabMesh>(Portrait)) Fab->PlayClip(TEXT("Portrait"));
    else Crown::Animate(Portrait,TEXT("Idle_Weapon"));
}

void ACrownGameMode::UpdateArtDirection()
{
    if (!Camera) return;
    const bool bPortrait=(Phase==ECrownPhase::Menu || Phase==ECrownPhase::PartySelection) && !bBeaconInspect;
    // A defeated Warden may have killed the Regent without reaching the exit.
    const bool bDungeon=Phase==ECrownPhase::Dungeon || (Phase==ECrownPhase::Defeat && Wave==0);
    const bool bExterior=!bPortrait && !bDungeon && !bTavernOpen;
    const float T=GetWorld()->GetTimeSeconds();
    // Only render the current stage. Each set keeps its own collision active.
    const auto Show=[](AActor* Set,bool bVisible)
    {
        if (Set && Set->IsHidden()==bVisible) Set->SetActorHiddenInGame(!bVisible);
    };
    Show(PortraitStage,bPortrait);
    Show(DungeonSet,bDungeon);
    Show(FortressSet,bExterior);
    for (AActor* Part:TavernSet) Show(Part,bTavernOpen);
    if (!bDungeon) for (AActor* Arch:Archways) Show(Arch,false);
    for (ACrownBuildSite* Site:Sites) Show(Site,bExterior);
    Show(ReturnSeal,bDungeon && bWerewolfCleared);
    for (int32 I=0; I<FireLights.Num(); ++I)
    {
        if (!IsValid(FireLights[I]) || FireLights[I]->GetOwner()->IsHidden()) continue;
        const float Flicker=FMath::PerlinNoise1D(T*6.2f+I*29.7f)+.5f*FMath::PerlinNoise1D(T*13.5f-I*7.6f);
        FireLights[I]->SetLightColor(FLinearColor(1,.415f+Flicker*.067f,.128f+Flicker*.033f));
    }

    UCameraComponent* Lens=Camera->GetCameraComponent();
    auto& P=Lens->PostProcessSettings;
    P.bOverride_VignetteIntensity=true;
    P.VignetteIntensity=bPortrait?.47f:(bExterior?.24f:.36f);
    P.bOverride_BloomIntensity=true;
    P.BloomIntensity=bPortrait?.42f:.34f;
    P.bOverride_LensFlareIntensity=true;
    P.LensFlareIntensity=0.f;
    P.bOverride_ColorContrast=true;
    P.ColorContrast=FVector4(1.f,1.f,1.f,bPortrait?1.09f:1.055f);
    P.bOverride_ColorSaturation=true;
    P.ColorSaturation=FVector4(1.f,1.f,1.f,bTavernOpen?.82f:.93f);
    P.bOverride_ColorGainShadows=true;
    P.ColorGainShadows=FVector4(.89f,.98f,1.06f,1.f);
    P.bOverride_ColorGainHighlights=true;
    P.ColorGainHighlights=FVector4(1.045f,1.f,.93f,1.f);
    P.bOverride_AutoExposureBias=true;
    P.AutoExposureBias=bPortrait?.20f:(bExterior?.95f:.65f);
    P.bOverride_DepthOfFieldEnabled=true;
    P.DepthOfFieldEnabled=bPortrait;
    P.bOverride_DepthOfFieldFocalDistance=bPortrait;
    P.bOverride_DepthOfFieldFstop=bPortrait;
    if (bPortrait)
    {
        PortraitAge+=GetWorld()->GetDeltaSeconds();
        const bool bTitle=Phase==ECrownPhase::Menu;
        const float Distance=(bTitle?203.f:309.f)+12.f*FMath::Exp(-PortraitAge*1.2f)+2.5f*FMath::Sin(T*.33f);
        const float FOV=44.f;
        const float Lift=bTitle?145.f:(PortraitRole==1?113.f:PortraitRole==0?139.f:117.f);
        const FVector Aim=PortraitStage->GetActorLocation()+FVector(Distance*.17f,0,Lift);
        const FVector Arm(6.f*FMath::Sin(T*.29f),-Distance,-12.f);
        Lens->SetFieldOfView(FOV);
        Camera->SetActorLocationAndRotation(Aim+Arm,(-Arm).Rotation());
        P.DepthOfFieldFocalDistance=Distance-5.f;
        P.DepthOfFieldFstop=2.8f;
    }
}
