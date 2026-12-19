#include "CrownFabMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/ConfigCacheIni.h"
#include "ReferenceSkeleton.h"

void UCrownFabMesh::PlayClip(FName Clip)
{
    UAnimSequence* Animation = Clips.FindRef(Clip);
    if (!Animation && (Clip==TEXT("Finisher") || Clip==TEXT("Followup")))
        Animation=Clips.FindRef(TEXT("Attack"));
    const bool bLoop = !Animation || Clip == TEXT("Idle") || Clip == TEXT("Move") || Clip == TEXT("Portrait") || Clip == TEXT("Tavern");
    if (!Animation) Animation = Clips.FindRef(TEXT("Idle"));
    if (!Animation) return;
    auto* Playback = GetSingleNodeInstance();
    if (!Playback || Playback->GetCurrentAsset() != Animation)
        PlayAnimation(Animation, bLoop);
}

namespace Crown
{
namespace
{
FString AssetOverride(const FString& Role, const TCHAR* Field)
{
    FString Path;
    GConfig->GetString(TEXT("HollowCrown.FabCharacters"), *(Role + TEXT(".") + Field), Path, GGameIni);
    return Path;
}

int32 MeshScore(const FAssetData& Asset, const FString& Role)
{
    const FString Name = Asset.AssetName.ToString();
    const FString Package = Asset.PackageName.ToString();
    if (!Package.Contains(Role) || !Name.Contains(Role)) return -1;
    if (Name.Contains(TEXT("weapon")) || Name.Contains(TEXT("projectile")) ||
        Name.Contains(TEXT("head")) || Name.Contains(TEXT("low"))) return -1;
    if (Name.Equals(Role, ESearchCase::IgnoreCase) || Name.Equals(TEXT("SK_") + Role, ESearchCase::IgnoreCase))
        return 100;
    return Name.Contains(TEXT("default")) ? 80 : 50;
}

int32 ClipScore(const FString& Name, const TArray<FString>& Terms)
{
    if (Name.Contains(TEXT("aimoffset")) || Name.Contains(TEXT("additive")) ||
        Name.Contains(TEXT("turn")) || Name.Contains(TEXT("start")) || Name.Contains(TEXT("stop")) ||
        Name.Contains(TEXT("transition")) || Name.Contains(TEXT("preview"))) return -1;
    for (int32 Index = 0; Index < Terms.Num(); ++Index)
        if (Name.Contains(Terms[Index]))
            return 100 - Index * 7 - (Name.Contains(TEXT("rootmotion")) ? 25 : 0);
    return -1;
}

float BarghestFacingYaw(const USkeletalMesh& Mesh)
{
    const FReferenceSkeleton& Reference = Mesh.GetRefSkeleton();
    const int32 Head = Reference.FindBoneIndex(TEXT("BARGHEST_-Head"));
    const int32 Pelvis = Reference.FindBoneIndex(TEXT("BARGHEST_-Pelvis"));
    if (Head == INDEX_NONE || Pelvis == INDEX_NONE) return 90.f;

    const auto ComponentPosition = [&Reference](int32 Index)
    {
        FTransform Transform = Reference.GetRefBonePose()[Index];
        while ((Index = Reference.GetParentIndex(Index)) != INDEX_NONE)
            Transform *= Reference.GetRefBonePose()[Index];
        return Transform.GetLocation();
    };
    const FVector Forward = ComponentPosition(Head) - ComponentPosition(Pelvis);
    return FRotator::NormalizeAxis(90.f - Forward.Rotation().Yaw);
}

void AttachBarghestFur(UCrownFabMesh& Body)
{
    AActor* Owner = Body.GetOwner();
    const FString Folder = TEXT("/Game/QuadrapedCreatures/Barghest/Meshes/");
    for (const TCHAR* Name : {TEXT("SK_BARGHEST_MANE"), TEXT("SK_BARGHEST_TAIL")})
    {
        USkeletalMesh* Fur = LoadObject<USkeletalMesh>(nullptr, *(Folder + Name + TEXT(".") + Name));
        if (!Fur || Fur->GetSkeleton() != Body.GetSkeletalMeshAsset()->GetSkeleton()) continue;

        auto* Part = NewObject<USkeletalMeshComponent>(Owner);
        Owner->AddInstanceComponent(Part);
        Part->SetupAttachment(&Body);
        Part->SetSkeletalMesh(Fur);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->RegisterComponent();
        Part->SetLeaderPoseComponent(&Body);
    }
}
}

USkeletalMeshComponent* FabModel(AActor* Owner, const FString& Role, float Height, float Feet)
{
    auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
    const FString MeshPath = AssetOverride(Role, TEXT("Mesh"));
    USkeletalMesh* Mesh = MeshPath.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *MeshPath);
    if (!Mesh && MeshPath.IsEmpty())
    {
        TArray<FAssetData> Meshes;
        Registry.GetAssetsByClass(USkeletalMesh::StaticClass()->GetClassPathName(), Meshes);
        Meshes.RemoveAll([&](const FAssetData& Asset) {
            return !Asset.PackageName.ToString().StartsWith(TEXT("/Game/")) || MeshScore(Asset, Role) < 0;
        });
        Meshes.Sort([&](const FAssetData& A, const FAssetData& B) {
            const int32 ScoreA = MeshScore(A, Role);
            const int32 ScoreB = MeshScore(B, Role);
            return ScoreA == ScoreB ? A.PackageName.LexicalLess(B.PackageName) : ScoreA > ScoreB;
        });
        for (const FAssetData& Candidate : Meshes)
            if ((Mesh = Cast<USkeletalMesh>(Candidate.GetAsset())) != nullptr) break;
    }
    if (!Mesh || !Mesh->GetSkeleton()) return nullptr;

    auto* Component = NewObject<UCrownFabMesh>(Owner);
    Owner->AddInstanceComponent(Component);
    Component->SetupAttachment(Owner->GetRootComponent());
    if (Role == TEXT("Mage") || Role == TEXT("Fighter"))
    {
        // Keep these legacy skins bone-animated; their cloth buffers can crash Metal.
        Component->SetAllowClothActors(false);
        Component->bDisableClothSimulation = true;
        Component->ClothBlendWeight = 0.f;
    }
    Component->SetSkeletalMesh(Mesh);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const FBoxSphereBounds Bounds = Mesh->GetBounds();
    // Sparrow's reference bounds include bow clearance below her feet.
    // Account for the accessory when matching the hero's height and ground plane.
    if (Role==TEXT("Sparrow")) Height*=1.21f;
    const float Scale = Height / FMath::Max(1.f, Bounds.BoxExtent.Z * 2.f);
    Component->SetRelativeScale3D(FVector(Scale));
    Component->SetRelativeLocation(FVector(0.f, 0.f, Feet - (Bounds.Origin.Z - Bounds.BoxExtent.Z) * Scale - (Role==TEXT("Sparrow") ? Height*.254f : 0.f)));
    const bool bBarghest = Role == TEXT("Barghest");
    float Yaw = bBarghest ? BarghestFacingYaw(*Mesh) : 0.f;
    GConfig->GetFloat(TEXT("HollowCrown.FabCharacters"), *(Role + TEXT(".Yaw")), Yaw, GGameIni);
    Component->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
    Component->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    Component->RegisterComponent();
    if (bBarghest) AttachBarghestFur(*Component);

    TArray<FAssetData> Animations;
    // Configured roles have a complete cook list. Only scan the entire asset
    // registry if a fallback model was discovered without a configured path.
    if (MeshPath.IsEmpty())
    {
        Registry.GetAssetsByClass(UAnimSequence::StaticClass()->GetClassPathName(), Animations);
        const FString SkeletonPath = Mesh->GetSkeleton()->GetPathName();
        Animations.RemoveAll([&](const FAssetData& Asset) {
            FString Skeleton;
            if (Asset.GetTagValue(TEXT("Skeleton"), Skeleton)) return !Skeleton.Contains(SkeletonPath);
            return !Asset.PackageName.ToString().Contains(Role);
        });
    }
    const TMap<FName, TArray<FString>> Requests = {
        {TEXT("Idle"), {TEXT("idle_combat"), TEXT("idle")}},
        {TEXT("Move"), {TEXT("jog_fwd"), TEXT("run_fwd"), TEXT("jog_forward"), TEXT("run_forward"), TEXT("jog"), TEXT("run"), TEXT("walk")}},
        {TEXT("Attack"), {TEXT("primary_attack"), TEXT("primary_a"), TEXT("melee"), TEXT("attack"), TEXT("primary")}},
        {TEXT("Dodge"), {TEXT("dodge"), TEXT("roll"), TEXT("evade")}},
        {TEXT("Cast"), {TEXT("cast"), TEXT("ability_q"), TEXT("ability")}},
    };
    for (const auto& Request : Requests)
    {
        const FString Path = AssetOverride(Role, *Request.Key.ToString());
        UAnimSequence* Sequence = Path.IsEmpty() ? nullptr : LoadObject<UAnimSequence>(nullptr, *Path);
        if (Sequence && Sequence->GetSkeleton() != Mesh->GetSkeleton()) Sequence = nullptr;
        if (!Sequence && Path.IsEmpty())
        {
            TArray<const FAssetData*> Candidates;
            for (const FAssetData& Asset : Animations)
                if (ClipScore(Asset.AssetName.ToString(), Request.Value) >= 0) Candidates.Add(&Asset);
            Candidates.Sort([&](const FAssetData& A, const FAssetData& B) {
                const int32 ScoreA = ClipScore(A.AssetName.ToString(), Request.Value);
                const int32 ScoreB = ClipScore(B.AssetName.ToString(), Request.Value);
                return ScoreA == ScoreB ? A.PackageName.LexicalLess(B.PackageName) : ScoreA > ScoreB;
            });
            for (const FAssetData* Candidate : Candidates)
            {
                auto* Animation = Cast<UAnimSequence>(Candidate->GetAsset());
                if (Animation && Animation->GetSkeleton() == Mesh->GetSkeleton())
                {
                    Sequence = Animation;
                    break;
                }
            }
        }
        if (Sequence) Component->Clips.Add(Request.Key, Sequence);
    }
    for(const TCHAR* Key:{TEXT("Portrait"),TEXT("Tavern"),TEXT("Followup"),TEXT("Finisher")})
    {
        const FString Path=AssetOverride(Role,Key);
        if (Path.IsEmpty()) continue;
        if (auto* Clip=LoadObject<UAnimSequence>(nullptr,*Path); Clip && Clip->GetSkeleton()==Mesh->GetSkeleton())
            Component->Clips.Add(Key,Clip);
    }
    UE_LOG(LogTemp, Display, TEXT("CROWN_FAB_MODEL %s %s clips=%d"),
        *Role, *Mesh->GetPathName(), Component->Clips.Num());
    return Component;
}
}
