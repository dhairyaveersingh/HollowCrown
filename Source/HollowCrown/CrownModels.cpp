#include "CrownGame.h"
#include "CrownFabMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
namespace Crown {
UStaticMeshComponent* Shape(AActor*,const TCHAR*,FVector,FVector,uint32,bool=false,FRotator=FRotator::ZeroRotator);
USkeletalMeshComponent* FabModel(AActor*,const FString&,float,float);
USkeletalMeshComponent* Model(AActor* Owner,const FString& Name,float Height,float Feet)
{
    USkeletalMesh* Asset=LoadObject<USkeletalMesh>(nullptr,*(TEXT("/Game/Art/")+Name+TEXT("/")+Name+TEXT(".")+Name));
    if(!Asset) return nullptr;
    auto* Mesh=NewObject<USkeletalMeshComponent>(Owner); Owner->AddInstanceComponent(Mesh); Mesh->SetupAttachment(Owner->GetRootComponent());
    Mesh->SetSkeletalMesh(Asset); Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const auto Bounds=Asset->GetBounds(); float S=Height/FMath::Max(1.f,Bounds.BoxExtent.Z*2);
    Mesh->SetRelativeScale3D(FVector(S)); Mesh->SetRelativeLocation(FVector(0,0,Feet-(Bounds.Origin.Z-Bounds.BoxExtent.Z)*S));
    Mesh->SetRelativeRotation(FRotator(0,90,0)); Mesh->ComponentTags.Add(FName(*Name));
    Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode); Mesh->RegisterComponent();
    Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    return Mesh;
}
USkeletalMeshComponent* RecruitModel(AActor* Owner,ERecruitClass Class,float Height,float Feet)
{
    const int32 Index=static_cast<int32>(Class);
    if(Index<0||Index>=4) return nullptr;
    static const TCHAR* FabRoles[]={TEXT("Sparrow"),TEXT("Mage"),TEXT("Fighter"),TEXT("Terra")};
    static const TCHAR* Fallbacks[]={TEXT("Ranger"),TEXT("Wizard"),TEXT("Warrior"),TEXT("Cleric")};
    if(auto* Mesh=FabModel(Owner,FabRoles[Index],Height,Feet)) return Mesh;
    return Model(Owner,Fallbacks[Index],Height,Feet);
}
void Animate(USkeletalMeshComponent* Mesh,const FString& Clip)
{
    if (auto* Fab = Cast<UCrownFabMesh>(Mesh))
    {
        FName State = TEXT("Idle");
        if (Clip.Contains(TEXT("Run")) || Clip.Contains(TEXT("Walk"))) State = TEXT("Move");
        else if (Clip.Contains(TEXT("Roll"))) State = TEXT("Dodge");
        else if (Clip.Contains(TEXT("Cast")) || Clip.Contains(TEXT("Spell"))) State = TEXT("Cast");
        else if (Clip.Contains(TEXT("Attack")) || Clip.Contains(TEXT("Punch")) ||
            Clip.Contains(TEXT("Shoot")) || Clip.Contains(TEXT("Slash"))) State = TEXT("Attack");
        Fab->PlayClip(State);
        return;
    }
    if(!Mesh||Mesh->ComponentTags.IsEmpty()) return;
    FString Name=Mesh->ComponentTags[0].ToString();
    const FString AssetName=Name+TEXT("_Anim_CharacterArmature_")+Clip;
    UAnimSequence* Anim=LoadObject<UAnimSequence>(nullptr,*(TEXT("/Game/Art/")+Name+TEXT("/")+AssetName+TEXT(".")+AssetName));
    if(!Anim) return;
    auto* Instance=Mesh->GetSingleNodeInstance(); if(Instance&&Instance->GetCurrentAsset()==Anim) return;
    Mesh->PlayAnimation(Anim,true);
}
void ReplaceGeometry(AActor* A,UStaticMeshComponent* Keep=nullptr)
{
    TArray<UStaticMeshComponent*> Shapes; A->GetComponents(Shapes);
    for(auto* Part:Shapes) if(Part!=Keep) Part->SetVisibility(false);
}
void WolfDetails(AActor* A,USkeletalMeshComponent* Model,bool King)
{
    // Adapt the licensed animated beast into the half-wolf enemy faction.
    const uint32 Fur=King?0x74839B:0x65504A;
    FName Head=NAME_None;
    for(int32 I=0;I<Model->GetNumBones();I++) if(Model->GetBoneName(I).ToString().Equals(TEXT("Head"),ESearchCase::IgnoreCase)) { Head=Model->GetBoneName(I); break; }
    if(!Head.IsNone()) Model->HideBoneByName(Head,EPhysBodyOp::PBO_None);
    for(int32 I=0;I<Model->GetNumBones();I++) if(Model->GetBoneName(I).ToString().Contains(TEXT("Weapon"))) Model->HideBoneByName(Model->GetBoneName(I),EPhysBodyOp::PBO_None);
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Kit/M_Fur.M_Fur"))) {
        auto* FurMat=UMaterialInstanceDynamic::Create(Base,A); FurMat->SetVectorParameterValue(TEXT("Color"),King?FLinearColor(.22f,.27f,.36f):FLinearColor(.23f,.16f,.12f));
        for(int32 I=0;I<Model->GetNumMaterials();I++) Model->SetMaterial(I,FurMat);
    }
    auto Part=[&](const TCHAR* Kind,FVector P,FVector Size,uint32 C,FRotator Rot=FRotator::ZeroRotator) {
        return Shape(A,Kind,P,Size,C,false,Rot);
    };
    float H=King?87:49;
    Part(TEXT("Sphere"),FVector(0,19,H),FVector(49,40,38),Fur);
    Part(TEXT("Sphere"),FVector(0,39,H-5),FVector(32,38,23),0xA0A5A3);
    Part(TEXT("Sphere"),FVector(0,56,H-3),FVector(19,9,13),0x1D2938);
    for(float X:{-18.f,18.f}) {
        Part(TEXT("Cone"),FVector(X,10,H+28),FVector(21,22,43),Fur,FRotator(0,0,X>0?-15:15));
        Part(TEXT("Sphere"),FVector(X*.6f,35,H+9),FVector(8,5,8),King?0xF38F8F:0xFFD38B);
        Part(TEXT("Cone"),FVector(X*.55f,47,H-17),FVector(5,6,15),0xEFDBC0,FRotator(180,0,0));
    }
    Shape(A,TEXT("Cone"),FVector(0,-35,-15),FVector(26,26,95),Fur,false,FRotator(-55,0,0));
    if(King) {
        Part(TEXT("Cylinder"),FVector(0,13,H+27),FVector(55,42,12),0xC6A663);
        for(int32 I=0;I<5;I++) { float Angle=I*2*PI/5; Part(TEXT("Cone"),FVector(FMath::Cos(Angle)*22,13+FMath::Sin(Angle)*17,H+42),FVector(9,9,27),0xEFCC7A); }
        Part(TEXT("Sphere"),FVector(0,37,H+33),FVector(12,8,14),0xDE3D61);
    }
}
}
