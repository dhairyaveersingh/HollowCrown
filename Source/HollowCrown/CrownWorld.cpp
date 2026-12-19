#include "CrownGame.h"
#include "CrownArt.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/TextureCube.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
namespace Crown {
UStaticMeshComponent* Shape(AActor*,const TCHAR*,FVector,FVector,uint32,bool=false,FRotator=FRotator::ZeroRotator);
AActor* Actor(UWorld*,FVector=FVector::ZeroVector);
UStaticMeshComponent* Kit(AActor* Owner,const FString& Name,FVector P,FVector Size,FRotator Rot,bool Instanced)
{
    const FString Folder = Name == TEXT("CavernBoulder") ? TEXT("/Game/Choir/") : TEXT("/Game/Kit/");
    UStaticMesh* Asset=LoadObject<UStaticMesh>(nullptr,*(Folder+Name+TEXT(".")+Name));if(!Asset)return nullptr;
    auto B=Asset->GetBounds();FVector Native=B.BoxExtent*2;float Uniform=Size.Z>0?Size.Z/FMath::Max(.001f,Native.Z):Size.X>0?Size.X/FMath::Max(.001f,Native.X):1;
    FVector Scale(Size.X>0?Size.X/FMath::Max(.001f,Native.X):Uniform,Size.Y>0?Size.Y/FMath::Max(.001f,Native.Y):Uniform,Size.Z>0?Size.Z/FMath::Max(.001f,Native.Z):Uniform);
    FVector Offset(B.Origin.X*Scale.X,B.Origin.Y*Scale.Y,(B.Origin.Z-B.BoxExtent.Z)*Scale.Z);
    FTransform T(Rot,P-Rot.RotateVector(Offset),Scale);
    const auto ApplySurface = [&](UStaticMeshComponent* Component)
    {
        UMaterialInterface* Material = nullptr;
        if (Name.StartsWith(TEXT("floor")))
        {
            Component->SetCastShadow(false);
            Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kit/M_Slate.M_Slate"));
        }
        else if (Owner->ActorHasTag(TEXT("ChoirStone")) &&
            (Name.StartsWith(TEXT("wall")) || Name.StartsWith(TEXT("pillar")) ||
                Name.StartsWith(TEXT("column")) || Name.StartsWith(TEXT("stairs"))))
        {
            Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Choir/M_ChoirStone.M_ChoirStone"));
        }
        if (Material)
            for (int32 Index=0; Index<Component->GetNumMaterials(); ++Index)
                Component->SetMaterial(Index, Material);
    };
    if(Instanced) {
        FName Tag(*Name);auto* C=Owner->FindComponentByTag<UInstancedStaticMeshComponent>(Tag);
        if(!C) { C=NewObject<UInstancedStaticMeshComponent>(Owner);Owner->AddInstanceComponent(C);C->SetupAttachment(Owner->GetRootComponent());C->ComponentTags.Add(Tag);C->SetStaticMesh(Asset);ApplySurface(C);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetMobility(EComponentMobility::Movable);C->RegisterComponent(); }
        C->AddInstance(T);return C;
    }
    auto* C=NewObject<UStaticMeshComponent>(Owner);Owner->AddInstanceComponent(C);C->SetupAttachment(Owner->GetRootComponent());C->SetStaticMesh(Asset);ApplySurface(C);
    C->SetRelativeTransform(T);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->RegisterComponent();return C;
}
static UStaticMeshComponent* PlaceScenery(AActor* Owner, const FString& Path,
    FVector Position, FVector Size, FRotator Rotation)
{
    UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
    if (!Mesh) return nullptr;

    const FBoxSphereBounds Bounds=Mesh->GetBounds();
    const FVector Extent=Bounds.BoxExtent*2.f;
    const double Uniform = Size.Z>0.f ? Size.Z/FMath::Max(1.0,Extent.Z) : 1.f;
    const FVector Scale(Size.X>0.f ? Size.X/FMath::Max(1.0,Extent.X) : Uniform,
        Size.Y>0.f ? Size.Y/FMath::Max(1.0,Extent.Y) : Uniform, Uniform);
    const FVector Anchor(Bounds.Origin.X,Bounds.Origin.Y,Bounds.Origin.Z-Bounds.BoxExtent.Z);
    const FTransform Local(Rotation,Position-Rotation.RotateVector(Anchor*Scale),Scale);
    // A batch belongs to one room. Destructible structures, cutaways and effects
    // keep independent components so hiding them never hides an unrelated prop.
    // Legacy materials such as Soul: Cave water do not ship with instancing
    // permutations. UE silently substitutes a grey checker in cooked games.
    bool bCompatible=Owner->ActorHasTag(TEXT("CrownBatch"));
    if (bCompatible)
    {
        for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
        {
            if (Slot.MaterialInterface && !Slot.MaterialInterface->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes))
            {
                bCompatible=false;
                break;
            }
        }
    }
    if (bCompatible)
    {
        const FName Key(*Path);
        auto* Batch = Owner->FindComponentByTag<UInstancedStaticMeshComponent>(Key);
        if (!Batch)
        {
            Batch = NewObject<UInstancedStaticMeshComponent>(Owner);
            Owner->AddInstanceComponent(Batch);
            Batch->SetupAttachment(Owner->GetRootComponent());
            Batch->ComponentTags.Add(Key);
            Batch->SetMobility(EComponentMobility::Movable);
            Batch->SetStaticMesh(Mesh);
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetGenerateOverlapEvents(false);
            Batch->RegisterComponent();
        }
        Batch->AddInstance(Local);
        return Batch;
    }
    auto* Component=NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Component);
    Component->SetupAttachment(Owner->GetRootComponent());
    Component->SetStaticMesh(Mesh);
    Component->SetRelativeTransform(Local);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->RegisterComponent();
    return Component;
}
UStaticMeshComponent* SoulMesh(AActor* Owner, const TCHAR* Section, const TCHAR* Name,
    FVector Position, FVector Size, FRotator Rotation)
{
    return PlaceScenery(Owner, FString::Printf(TEXT("/Game/SoulCave/Environment/Meshes/%s/%s.%s"),
        Section,Name,Name),Position,Size,Rotation);
}
UStaticMeshComponent* MedievalMesh(AActor* Owner, const TCHAR* Section, const TCHAR* Name,
    FVector Position, FVector Size, FRotator Rotation)
{
    return PlaceScenery(Owner, FString::Printf(TEXT("/Game/MedievalDungeon/Meshes/%s/%s.%s"),
        Section,Name,Name),Position,Size,Rotation);
}
void WorldLight(AActor* A,FVector P,FLinearColor Color,float Intensity,float Radius,bool Shadows)
{
    auto* L=NewObject<UPointLightComponent>(A);
    A->AddInstanceComponent(L);
    L->SetupAttachment(A->GetRootComponent());
    L->SetRelativeLocation(P);
    L->SetLightColor(Color);
    L->SetIntensity(Intensity);
    L->SetAttenuationRadius(Radius);
    L->SetSourceRadius(FMath::Min(24.f,Radius*.04f));
    L->SetCastShadows(Shadows);
    L->SetVolumetricScatteringIntensity(.32f);
    L->MaxDrawDistance=10500;
    L->RegisterComponent();
}
void WorldEmitter(AActor* Owner, const TCHAR* Path, FVector Position, float Scale)
{
    auto* Effect = LoadObject<UParticleSystem>(nullptr,Path);
    if (!Effect) return;
    auto* Component = NewObject<UParticleSystemComponent>(Owner);
    Owner->AddInstanceComponent(Component);
    Component->SetupAttachment(Owner->GetRootComponent());
    Component->SetRelativeLocation(Position);
    Component->SetRelativeScale3D(FVector(Scale));
    Component->SetTemplate(Effect);
    Component->RegisterComponent();
}
}
using namespace Crown;
void ACrownGameMode::BuildWorld()
{
    // Entry maps can carry a template ground plane and daylight. Remove them before building the authored scene.
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)It->Destroy();
    for(TActorIterator<ADirectionalLight> It(GetWorld());It;++It)It->Destroy();
    for(TActorIterator<ASkyLight> It(GetWorld());It;++It)It->Destroy();
    AActor* A = Actor(GetWorld());
    DungeonSet=A;
    A->Tags.Add(TEXT("CrownBatch"));
    FRandomStream Random(19392);

    const auto Solid = [&](FVector Position, FVector Size)
    {
        auto* Component = Shape(A, TEXT("Cube"), Position, Size, 0x161D29, true);
        Component->SetVisibility(false);
        Component->SetCastShadow(false);
    };

    // Low walls preserve the existing navigation lanes and leave the higher camera clear.
    Solid(FVector(0,990,-65), FVector(1480,3550,110));
    for (const float Side : {-1.f,1.f})
        Solid(FVector(Side*720,990,105), FVector(65,3520,250));
    for (const float Y : {-770.f,2750.f})
        Solid(FVector(0,Y,110), FVector(1450,135,260));
    for (const float Y : {550.f,1650.f})
        for (const float Side : {-1.f,1.f})
            Solid(FVector(Side*460,Y,85), FVector(500,85,210));

    const auto Cave = [&](const TCHAR* Section, const TCHAR* Name, FVector Position,
        FVector Size, float Yaw = 0.f)
    {
        return SoulMesh(A, Section, Name, Position, Size, FRotator(0.f,Yaw,0.f));
    };
    const auto Masonry = [&](const TCHAR* Section, const TCHAR* Name, FVector Position,
        FVector Size, float Yaw = 0.f)
    {
        return MedievalMesh(A,Section,Name,Position,Size,FRotator(0.f,Yaw,0.f));
    };
    const auto Shaft = [&](FVector Position, FVector Target, FLinearColor Color, float Intensity)
    {
        auto* Light = NewObject<USpotLightComponent>(A);
        A->AddInstanceComponent(Light);
        Light->SetupAttachment(A->GetRootComponent());
        Light->SetRelativeLocation(Position);
        Light->SetRelativeRotation((Target-Position).Rotation());
        Light->SetLightColor(Color);
        Light->SetIntensity(Intensity);
        Light->SetAttenuationRadius(1500.f);
        Light->SetInnerConeAngle(19.f);
        Light->SetOuterConeAngle(36.f);
        Light->SetVolumetricScatteringIntensity(1.35f);
        Light->SetCastShadows(true);
        Light->ContactShadowLength=.035f;
        Light->SetSourceRadius(19.f);
        Light->RegisterComponent();
    };

    // The crypt mesh is a plane. Lay it directly under the boots. An eroded
    // band of bricks separates the paved nave from the outer drainage courses.
    Cave(TEXT("Nature"),TEXT("SM_Cave_Floor_Plane_100_10"),FVector(0,1030,-165),FVector(4290,5180,1));
    auto Brick=[&](FVector P, FVector Size, float Yaw)
    {
        Cave(TEXT("Bricks"),TEXT("SM_Cave_Brick_01a2"),P,Size,Yaw);
    };
    auto Torchlight=[&](FVector P,float Scale)
    {
        Masonry(TEXT("Props"),TEXT("SM_CandleHolder_Bronze"),P,FVector(0,0,18*Scale));
        WorldEmitter(A,TEXT("/Game/MedievalDungeon/Particles/P_Torch_Fire.P_Torch_Fire"),
            P+FVector(0,0,11*Scale),Scale);
        WorldLight(A,P+FVector(0,0,42*Scale),FLinearColor(1,.38,.11),6200*Scale,375*Scale);
    };
    for (int32 Row=0; Row<10; ++Row)
    {
        const float Y=-560.f+Row*350.f;
        const bool bWater=Row>=4 && Row<=6;
        for (int32 X=-2; X<=2; ++X)
        {
            const FVector P(X*316,Y,-1.0);
            if (bWater)
            {
                Cave(TEXT("Nature"),TEXT("SM_Cave_Floor_Plane_100_10"),P-FVector(0,0,8),FVector(317,351,1));
                if (FMath::Abs(X)<=1)
                    Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_Path_Single"),P-FVector(0,0,24),
                        FVector(333,351,26),Random.FRandRange(0,360));
            }
            else
            {
                Masonry(TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Floor"),P,FVector(316,350,1),
                    (X+Row)%2==0?0.f:180.f);
            }
        }
    }
    // Two thresholds separate the rooms. Their upper vaults cut away whenever
    // the camera crosses the lintel. The lower courses still match collision.
    for (float Y : {550.f,1650.f})
    {
        AActor* Arch=Actor(GetWorld(),FVector(0,Y,0));
        Arch->Tags.Add(TEXT("CrownBatch"));
        Archways.Add(Arch);
        MedievalMesh(Arch,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Ceiling_Arch_A"),
            FVector(0,0,274),FVector(91,525,169),FRotator(0,90,0));
        for (float Side : {-1.f,1.f})
        {
            Masonry(TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Wall_Decorative_B"),
                FVector(Side*493,Y,-4),FVector(445,105,201),180.f);
            Masonry(TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Wall"),
                FVector(Side*493,Y,-6),FVector(445,14,202));
            Masonry(TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Pillar"),FVector(Side*265,Y,-4),FVector(111,119,226));
            MedievalMesh(Arch,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Pillar"),
                FVector(Side*265,0,223),FVector(103,106,105));
            MedievalMesh(Arch,TEXT("Props"),TEXT("SM_Gargoyle_Statue_On_Stand"),
                FVector(Side*265,0,328),FVector(0,0,153),FRotator(0,-Side*33,0));
            for (float Face:{-1.f,1.f})
            {
                Masonry(TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Pillar"),
                    FVector(Side*278,Y+Face*79,-3),FVector(67,61,124));
                Torchlight(FVector(Side*278,Y+Face*79,121),1.f);
            }
            Masonry(TEXT("Props"),TEXT("SM_Decor_Chains_A"),
                FVector(Side*470,Y-56,60),FVector(335,9,123));
            Cave(TEXT("Bricks"),TEXT("SM_Cave_Brick_Pile02"),FVector(Side*506,Y-140,-8),
                FVector(190,157,54),Random.FRandRange(0,360));
            for (int32 I=0; I<8; ++I)
                Brick(FVector(Side*(27+I*54),Y,-9),FVector(53,84,13),0);
        }
    }
    for (const float Side : {-1.f,1.f})
    {
        for (int32 Row=0; Row<9; ++Row)
        {
            const float Y=-690.f+Row*413.f;
            const bool Breach=Y>565.f&&Y<1650.f;
            Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_Medium02"),
                FVector(Side*786,Y,-108),FVector(284,496,196),Side*Row*19);
            Cave(TEXT("Rocks"),Row%2?TEXT("SM_Cave_Rock_Large02"):TEXT("SM_Cave_Rock_Large01_REDO"),
                FVector(Side*(Breach?1040:920),Y,-99),FVector(402,543,Random.FRandRange(376,650)),Side*Random.FRandRange(0,55));
            Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_CurvedWall"),
                FVector(Side*1450,Y+25,-160),FVector(485,540,Random.FRandRange(540,970)),Side*Row*24.f);
            if (!Breach)
            {
                Masonry(TEXT("Architecture/Crypt"),Row%2?TEXT("SM_Crypt_Wall_Decorative_D"):TEXT("SM_Crypt_Wall_Decorative_A"),
                    FVector(Side*740,Y,-20),FVector(415,100,330),-Side*90);
                Masonry(TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Pillar"),
                    FVector(Side*716,Y-206,-8),FVector(125,110,389));
            }
            else
            {
                Cave(TEXT("Building"),TEXT("SM_Cave_Rock_Pillar_Broken01a"),
                    FVector(Side*795,Y,-90),FVector(146,145,Random.FRandRange(285,490)),Side*15.f);
                Cave(TEXT("Nature"),TEXT("SM_Cave_Roots01"),FVector(Side*630,Y,0),
                    FVector(262,340,33),Side*48);
                Cave(TEXT("Nature"),TEXT("SM_Cave_Tree01"),FVector(Side*928,Y,-92),
                    FVector(0,0,539),Side*119);
            }
            Cave(TEXT("Rocks"),TEXT("SM_Cave_StoneCluster03"),FVector(Side*610,Y+70,-9),
                FVector(142,175,42),Side*Row*35.f);
            for (int32 I=0; I<4; ++I)
            {
                const FVector P(Side*Random.FRandRange(490,654),Y+Random.FRandRange(-175,175),-4);
                Cave(TEXT("Nature"),Breach ? TEXT("SM_S_Soul_Plants_Fern") : TEXT("SM_Cave_Leaf_Pile01"),
                    P,FVector(0,0,Breach?Random.FRandRange(24,47):Random.FRandRange(8,14)),Random.FRandRange(0,360));
            }
        }
        for (int32 I=0; I<37; ++I)
        {
            const float Y=I*92-640;
            if (Y>610 && Y<1620) continue;
            Brick(FVector(Side*474,Y,-11),FVector(37,91,16),0.f);
            if (I%3)
                Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_Small01"),
                    FVector(Side*Random.FRandRange(425,620),Y,-7),FVector(65,46,18),Random.FRandRange(0,360));
        }
        // Shelves of offerings flank the entrance. Keep the nave empty for dodges.
        Masonry(TEXT("Architecture/Dungeon"),TEXT("SM_Fire_Pit"),FVector(Side*541,-277,-4),
            FVector(253,253,77));
        WorldEmitter(A,TEXT("/Game/MedievalDungeon/Particles/P_Pit_Fire.P_Pit_Fire"),
            FVector(Side*541,-277,40),.76f);
        WorldLight(A,FVector(Side*541,-277,109),FLinearColor(1,.39,.14),8200,461);
        for (int32 I=0; I<4; ++I)
        {
            Masonry(TEXT("Props"),I%2?TEXT("SM_Pot_B_Complete"):TEXT("SM_Pot_A_Complete"),
                FVector(Side*(536+I%2*67),-461+I/2*65,0),FVector(0,0,Random.FRandRange(34,65)));
        }
        const FVector Plinth(Side*568,109,0);
        Masonry(TEXT("Props"),TEXT("SM_Statue_Stand"),Plinth,FVector(138,138,71));
        Masonry(TEXT("Props"),TEXT("SM_Statue_Hooded"),Plinth+FVector(0,0,71),FVector(0,0,270),180.f+Side*66);
        WorldLight(A,Plinth+FVector(-Side*112,-30,131),FLinearColor(.18,.49,.63),3500,291);
        Cave(TEXT("Water"),TEXT("SM_Cave_Water_Plane_1000_Cut"),FVector(Side*827,1120,-5),
            FVector(804,1024,1),Side>0.f?180.f:0.f);
        WorldLight(A,FVector(Side*612,1070,178),FLinearColor(.04,.52,.65),19600,570);
        Cave(TEXT("Water"),TEXT("SM_S_Soul_Waterfall1"),FVector(Side*870,1140,-98),
            FVector(345,470,750),-Side*90);
        for (float Y:{1938.f,2267.f,2570.f})
        {
            Masonry(TEXT("Props"),TEXT("SM_Stone_Coffin"),FVector(Side*555,Y,0),
                FVector(112,242,83),Side*9.f);
            Torchlight(FVector(Side*550,Y+74,83),.65f);
        }
    }
    for (float Y:{-945.f,2930.f})
        for (float X:{-640.f,0.f,640.f})
            Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_Large02"),FVector(X,Y,-149),FVector(805,345,583),X*.23f);
    // Offset keys give the characters cast shadows and a cool edge against warm fire pools.
    Shaft(FVector(-500,282,842),FVector(124,-195,0),FLinearColor(.46,.72,1),158000);
    Shaft(FVector(510,1340,870),FVector(-74,1035,0),FLinearColor(.21,.74,.86),153000);
    Shaft(FVector(-488,2495,950),FVector(42,2058,0),FLinearColor(.48,.60,1),186000);
    WorldLight(A,FVector(248,-355,314),FLinearColor(.57,.71,.98),12750,746);
    WorldLight(A,FVector(-174,891,316),FLinearColor(.30,.62,.79),12400,785);
    WorldLight(A,FVector(176,1945,370),FLinearColor(.39,.58,.88),12000,944);
    for (float Y : {126.f,1110.f,2250.f})
        WorldEmitter(A,TEXT("/Game/SoulCave/Effects/Particles/Dust/P_DustFlow_Mobile.P_DustFlow_Mobile"),FVector(0,Y,135),.78f);

    // The sanctuary seal only lights once the Regent is dead.
    Masonry(TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Doorway"),FVector(0,2760,0),FVector(690,116,695));
    for (const float Side:{-1.f,1.f})
    {
        const FVector Base(Side*349,2668,0);
        Masonry(TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Pillar"),Base,FVector(182,172,490));
        Masonry(TEXT("Props"),TEXT("SM_Statue_Hooded"),Base+FVector(0,-119,0),FVector(0,0,379),180.f+Side*24);
        WorldLight(A,Base+FVector(-Side*70,-221,152),FLinearColor(.13,.57,.71),15500,481);
    }
    Masonry(TEXT("Props"),TEXT("SM_Alter"),FVector(0,2668,0),FVector(95,298,85),90.f);
    ReturnSeal=Actor(GetWorld(),FVector(0,2520,0));
    ReturnSeal->SetActorHiddenInGame(true);
    GroundRing(*ReturnSeal,126,4,7,FLinearColor(.15,.93,.81),2.2f);
    GroundRing(*ReturnSeal,105,2,8,FLinearColor(.8,.56,.23),2.5f);
    WorldLight(ReturnSeal,FVector(0,0,88),FLinearColor(.09,.88,.66),22500,450);
    WorldEmitter(ReturnSeal,TEXT("/Game/SoulCave/Effects/Particles/Dust/P_DustFlow_Mobile.P_DustFlow_Mobile"),
        FVector(0,0,86),.45f);
    // Low, cool moonlight preserves silhouette while local fire and spell light shape the scene.
    auto* Sun=GetWorld()->SpawnActor<ADirectionalLight>(FVector(0,0,1200),FRotator(-51,-36,0));
    Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);Sun->GetLightComponent()->SetIntensity(1.68f);Sun->GetLightComponent()->SetLightColor(FLinearColor(.35f,.48f,.72f));CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent())->ForwardShadingPriority=1;
    auto* Sky=GetWorld()->SpawnActor<ASkyLight>();auto* L=Sky->GetLightComponent();L->SetMobility(EComponentMobility::Movable);L->SourceType=SLS_SpecifiedCubemap;L->SetCubemap(LoadObject<UTextureCube>(nullptr,TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap")));L->SetIntensity(.38f);L->SetLightColor(FLinearColor(.35f,.5f,.7f));L->RecaptureSky();
    auto* Fog=GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0,0,-70),FRotator::ZeroRotator);
    Fog->GetComponent()->SetFogDensity(.033f);Fog->GetComponent()->SetFogHeightFalloff(.35f);Fog->GetComponent()->SetFogMaxOpacity(.7f);Fog->GetComponent()->SetFogInscatteringColor(FLinearColor(.045f,.09f,.16f));Fog->GetComponent()->SetStartDistance(180);Fog->GetComponent()->SetVolumetricFog(true);Fog->GetComponent()->SetVolumetricFogDistance(4000);Fog->GetComponent()->SetVolumetricFogScatteringDistribution(.25f);
}
void ACrownGameMode::BuildFrontierArt()
{
    AActor* Scene=Actor(GetWorld());
    FortressSet=Scene;
    Scene->Tags.Add(TEXT("CrownBatch"));
    FRandomStream Random(5521);
    const FVector CityCenter(6000,-2400,0);
    constexpr float CityRadius=2000.f;
    const auto Stone=[&](const TCHAR* Name, FVector P, FVector Size, float Yaw=0.f)
    {
        return MedievalMesh(Scene,TEXT("Architecture/Crypt"),Name,P,Size,FRotator(0,Yaw,0));
    };
    const auto Cave=[&](const TCHAR* Group, const TCHAR* Name, FVector P, FVector Size, float Yaw=0.f)
    {
        return SoulMesh(Scene,Group,Name,P,Size,FRotator(0,Yaw,0));
    };
    const auto Brick=[&](FVector P, FVector Size, float Yaw)
    {
        Cave(TEXT("Bricks"),TEXT("SM_Cave_Brick_01a2"),P,Size,Yaw);
    };
    const auto BeaconFire=[&](FVector P, float Scale)
    {
        MedievalMesh(Scene,TEXT("Props"),TEXT("SM_Statue_Stand"),P,FVector(124,124,56)*Scale);
        WorldEmitter(Scene,TEXT("/Game/MedievalDungeon/Particles/P_Pit_Fire.P_Pit_Fire"),
            P+FVector(0,0,49)*Scale,Scale);
        WorldLight(Scene,P+FVector(0,0,110)*Scale,FLinearColor(1.f,.35f,.084f),
            31000.f*Scale,455.f*Scale);
    };

    // A stone bridge above the flooded ravine. Only the original plane and
    // destructible fortifications participate in movement and hit tests.
    auto* Ground=Shape(Scene,TEXT("Cube"),FVector(6000,-300,-80),FVector(4600,8200,120),0x20282C,true);
    Ground->SetVisibility(false);
    Ground->SetCastShadow(false);
    Cave(TEXT("Nature"),TEXT("SM_Cave_Floor_Plane_100_10"),FVector(6000,-380,-335),
        FVector(20700,21300,1));
    Cave(TEXT("Water"),TEXT("SM_Cave_Water_Plane_1000_Cut"),FVector(6000,-380,-198),
        FVector(11100,13800,1));
    // Tile the paving at its native texel scale. Split the outer two aprons
    // from the centre lane with soldier courses and a circular watch plinth.
    for(int32 Row=0; Row<8; ++Row)
    {
        const float Y=-550.f+Row*500.f;
        for(int32 Lane=-2; Lane<=2; ++Lane)
        {
            const FVector Position(6000.f+Lane*500.f,Y,-1);
            const float Yaw=90.f*Random.RandRange(0,3);
            if(!Stone(TEXT("SM_Crypt_Floor"),Position,FVector(500,500,1),Yaw))
                Kit(Scene,TEXT("floor_tile_large"),Position,FVector(500,500,1),FRotator(0,Yaw,0));
        }
    }
    for(int32 I=0; I<48; ++I)
    {
        const float Angle=I*2.f*PI/48.f;
        const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
        Brick(FVector(6000,1000,-9)+Radial*364,FVector(I%6==0?104:54,49,14),
            FMath::RadiansToDegrees(Angle));
    }
    for(const float Side:{-1.f,1.f})
    {
        const float Verge=6000.f+Side*1290.f;
        for(int32 Course=0; Course<40; ++Course)
        {
            const float Y=-744.f+Course*100.f;
            Brick(FVector(6000.f+Side*510.f,Y,-12),FVector(35,100,15),0);
            Brick(FVector(Verge,Y,-36),FVector(131,101,57),0);
        }
        for(int32 Bay=0; Bay<7; ++Bay)
        {
            const float Y=-286.f+Bay*520.f;
            const FVector Foot(Verge,Y,-289);
            Stone(TEXT("SM_Crypt_Wall_Decorative_D"),Foot,FVector(524,95,298),Side*90.f);
            Stone(TEXT("SM_Crypt_Wall_Floor_Trim"),Foot+FVector(0,0,313),FVector(523,91,52),Side*90.f);
            const FVector Pier=Foot+FVector(0,-260,0);
            Stone(TEXT("SM_Crypt_Pillar"),Pier,FVector(164,154,452));
            if(Bay%3==1)
            {
                MedievalMesh(Scene,TEXT("Props"),TEXT("SM_Gargoyle_Statue_On_Stand"),Pier+FVector(0,0,163),
                    FVector(0,0,185),FRotator(0,-Side*102.f,0));
                Kit(Scene,TEXT("banner_patternA_red"),Pier+FVector(-Side*66,0,282),
                    FVector(89,12,131),FRotator(0,-Side*90.f,0));
            }
            else if(Bay%3==2)
                MedievalMesh(Scene,TEXT("Props"),TEXT("SM_Gargoyle_Statue"),Pier+FVector(0,0,163),
                    FVector(0,0,151),FRotator(0,-Side*110.f,0));

            // Fallen masonry and sparse tufts erode the straight edge of the bridge.
            for(int32 Patch=0; Patch<3; ++Patch)
            {
                const FVector Pos(Verge-Side*Random.FRandRange(78.f,144.f),Y+Random.FRandRange(-215.f,215.f),-4);
                Cave(TEXT("Rocks"),TEXT("SM_Cave_StoneCluster03"),Pos,FVector(130,202,17),Random.FRandRange(-30,30));
                if(Patch==0)
                    Cave(TEXT("Nature"),TEXT("SM_Cave_Grass01"),Pos,FVector(119,164,56),Random.FRandRange(0,360));
            }
        }

        // Broken, partially submerged colonnades flank the defended bridge.
        for(int32 Pier=0; Pier<6; ++Pier)
        {
            const float Y=-110.f+Pier*525.f;
            const FVector Base(6000.f+Side*1850.f,Y,-280);
            const bool Standing=(Pier==1||Pier==2||Pier==5);
            Cave(TEXT("Building"),Standing?TEXT("SM_Cave_Rock_Pillar03b"):TEXT("SM_Cave_Rock_Pillar_Broken01a"),
                Base,FVector(232,232,Standing?675:Random.FRandRange(204,414)),Side*25);
            if(Pier==1)
            {
                Stone(TEXT("SM_Crypt_Ceiling_Arch_A"),Base+FVector(0,262,641),FVector(95,530,215));
                WorldLight(Scene,Base+FVector(-Side*60,260,225),FLinearColor(.06f,.42f,.56f),34500,990);
            }
            Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_Medium02"),Base+FVector(Side*89,65,-55),
                FVector(344,358,Random.FRandRange(208,343)),Random.FRandRange(0,360));
        }
        for(int32 Ridge=0; Ridge<12; ++Ridge)
        {
            const float Y=-4740.f+Ridge*803.f;
            const float X=6000.f+Side*Random.FRandRange(2760.f,3175.f);
            Cave(TEXT("Rocks"),Ridge%2?TEXT("SM_Cave_Rock_Large02"):TEXT("SM_Cave_Rock_Large01_REDO"),
                FVector(X,Y,-367),FVector(1250,1350,Random.FRandRange(705,1370)),Random.FRandRange(0,360));
            const FVector Shore(X-Side*431,Y+131,-277);
            Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_Path_Single"),Shore,FVector(646,850,412),Side*37);
            Cave(TEXT("Nature"),Ridge%3?TEXT("SM_tree2"):TEXT("SM_Cave_Tree01"),
                Shore+FVector(0,0,308),FVector(0,0,Random.FRandRange(335,740)),Random.FRandRange(0,360));
        }
        // Opposing monumental sentinels frame the point where raiders appear.
        const FVector Post(6000.f+Side*948.f,2610,-22);
        Stone(TEXT("SM_Crypt_Pillar"),Post,FVector(307,297,217));
        MedievalMesh(Scene,TEXT("Props"),TEXT("SM_Statue_Hooded"),Post+FVector(0,0,217),
            FVector(0,0,509),FRotator(0,-Side*34,0));
        WorldLight(Scene,Post+FVector(-Side*95,-160,316),FLinearColor(.19f,.63f,.79f),62000,782);
        Cave(TEXT("Bricks"),TEXT("SM_Cave_Brick_Pile02"),Post+FVector(-Side*212,-100,14),FVector(237,210,100),Side*30);
    }
    for (float Side:{-1.f,1.f})
    {
        for(int32 I=0; I<4; ++I)
        {
            const FVector P(6000+Side*1089,-22+I*725,0);
            Stone(TEXT("SM_Crypt_Pillar"),P,FVector(134,134,140));
            BeaconFire(P+FVector(0,0,140),.82f);
            if(I%2==0)
                MedievalMesh(Scene,TEXT("Props"),TEXT("SM_Stone_Coffin"),
                    P+FVector(Side*58,208,0),FVector(113,235,73),FRotator(0,Side*16,0));
        }
    }
    for(int32 I=-4; I<=4; ++I)
    {
        const float X=6000.f+I*570;
        Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_Large02"),FVector(X,3550,-369),
            FVector(973,1145,Random.FRandRange(714,1370)),Random.FRandRange(0,360));
    }
    // A second ridge keeps the backdrop continuous in the lower city survey.
    for (int32 I=0; I<12; ++I)
        Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_CurvedWall"),
            FVector(1600+I*790,4280,-519),FVector(1600,1410,910+(I%3)*177),I*35);
    // A single raking moon key casts troop and parapet shadows over the entire road.
    auto* Moon=NewObject<USpotLightComponent>(Scene);
    Scene->AddInstanceComponent(Moon);
    Moon->SetupAttachment(Scene->GetRootComponent());
    Moon->SetRelativeLocation(FVector(5150,1470,1950));
    Moon->SetRelativeRotation(FVector(850,-710,-1950).Rotation());
    Moon->SetLightColor(FLinearColor(.45,.63,.95));
    Moon->SetIntensity(710000.f);
    Moon->SetAttenuationRadius(4175);
    Moon->SetInnerConeAngle(20);
    Moon->SetOuterConeAngle(45);
    Moon->SetSourceRadius(48);
    Moon->SetVolumetricScatteringIntensity(.25f);
    Moon->SetCastShadows(true);
    Moon->RegisterComponent();
    WorldLight(Scene,FVector(6460,290,770),FLinearColor(.41,.59,.83),79000.f,2250.f);
    WorldLight(Scene,FVector(5940,-2040,1240),FLinearColor(.40,.56,.83),284000.f,3400.f);
    WorldLight(Scene,FVector(6000,2550,460),FLinearColor(.18f,.38f,.64f),103000.f,1610.f);

    Route={FVector(6000,2200,60),FVector(6000,-450,60)};
    for(int32 Index=0; Index<2; ++Index)
    {
        auto* Site=GetWorld()->SpawnActor<ACrownBuildSite>(FVector(6000,Index==0?1000:-420,23),
            FRotator::ZeroRotator);
        Site->SiteIndex=Index;
        Site->Rebuild();
        Sites.Add(Site);
    }

    // A circular curtain wall follows CityFrontY. The two gate bastions sit
    // outside the destructible wall and keep the western and eastern wards lit.
    auto* Island=Shape(Scene,TEXT("Cylinder"),CityCenter-FVector(0,0,158),
        FVector(CityRadius*2.f,CityRadius*2.f,282),0x282D34);
    if(auto* Paving=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Kit/M_Slate.M_Slate")))
        Island->SetMaterial(0,Paving);
    constexpr int32 Segments=44;
    for(int32 Segment=2; Segment<Segments-1; ++Segment)
    {
        const float Angle=Segment*2.f*PI/Segments;
        const FVector Radial(FMath::Sin(Angle),FMath::Cos(Angle),0);
        const FVector Wall=CityCenter+Radial*CityRadius;
        const float Yaw=-FMath::RadiansToDegrees(Angle);
        Stone(TEXT("SM_Crypt_Wall_Decorative_D"),Wall-FVector(0,0,131),FVector(292,94,391),Yaw+180.f);
        Stone(TEXT("SM_Crypt_Wall"),Wall-Radial*51-FVector(0,0,22),FVector(292,41,282),Yaw);
        Brick(Wall+FVector(0,0,242),FVector(159,301,41),Yaw+90);
        for(const float Offset:{-73.f,73.f})
            Brick(Wall+Radial*38+FVector(Radial.Y,-Radial.X,0)*Offset+FVector(0,0,279),
                FVector(68,80,58),Yaw+90);
        Cave(TEXT("Rocks"),TEXT("SM_Cave_Rock_Medium02"),Wall+Radial*105-FVector(0,0,251),
            FVector(494,438,Random.FRandRange(269,390)),Yaw);
        if(Segment%4==0)
        {
            Stone(TEXT("SM_Crypt_Pillar"),Wall+Radial*25-FVector(0,0,97),FVector(205,220,489),Yaw);
            if(Segment<=12||Segment>=32)
                Kit(Scene,TEXT("banner_patternA_red"),Wall+Radial*108.f+FVector(0,0,113),
                    FVector(109,14,191),FRotator(0,Yaw+180.f,0));
        }
    }
    for(const float Side:{-1.f,1.f})
    {
        const FVector Bastion(6000.f+Side*503.f,-480,0);
        Stone(TEXT("SM_Crypt_Pillar"),Bastion-FVector(0,0,25),FVector(228,225,399));
        Brick(Bastion+FVector(0,0,355),FVector(230,232,52),0);
        BeaconFire(Bastion+FVector(0,0,405),1.27f);
    }

    // Arcades and warm lamplight lead inland along the command avenue.
    for(int32 Plaza=0; Plaza<6; ++Plaza)
        Stone(TEXT("SM_Crypt_Floor"),FVector(6000,-995.f-Plaza*504.f,-2),FVector(574,504,1));
    auto* Slate=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Kit/M_Slate.M_Slate"));
    auto* Cladding=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Choir/M_ChoirStone.M_ChoirStone"));
    const auto DressRoof=[&](UStaticMeshComponent* House)
    {
        if (!House||!Slate||!Cladding) return;
        for(int32 Slot=0;Slot<House->GetNumMaterials();++Slot)
        {
            const auto* Material=House->GetMaterial(Slot);
            if (!Material) continue;
            if (Material->GetName().StartsWith(TEXT("Wood"))) House->SetMaterial(Slot,Slate);
            if (Material->GetName().StartsWith(TEXT("Stone"))) House->SetMaterial(Slot,Cladding);
        }
    };
    const TCHAR* HouseA=TEXT("/Game/Art/HouseA/HouseA.HouseA");
    const TCHAR* HouseB=TEXT("/Game/Art/HouseB/HouseB.HouseB");
    for(const float Side:{-1.f,1.f})
    {
        for(int32 Block=0; Block<5; ++Block)
        {
            const float Y=-1231.f-Block*569.f;
            for(int32 Lot=0; Lot<3; ++Lot)
            {
                const float Offset=560.f+Lot*497.f;
                const FVector Base(6000.f+Side*Offset,Y+Random.FRandRange(-28.f,28.f),-15);
                if(FVector::Dist2D(Base,CityCenter)>1635.f) continue;
                const float Height=Random.FRandRange(246.f,318.f);
                const float Heading=Side*(Lot==0?90.f:0.f)+Random.FRandRange(-7.f,7.f);
                DressRoof(PlaceScenery(Scene,(Block+Lot)%2==0?HouseA:HouseB,Base,
                    FVector(424,475,Height),FRotator(0,Heading,0)));
                Stone(TEXT("SM_Crypt_Pillar"),Base+FVector(26,47,Height*.47f),FVector(55,65,Height*.76f),Heading);
                if (Lot>0 && Block%2)
                    WorldLight(Scene,Base+FVector(Side*161,179,155),FLinearColor(1,.41,.09),9600,300);
                if(Lot==0)
                    WorldLight(Scene,Base+FVector(-Side*228.f,85,119),
                        FLinearColor(1.f,.39f,.115f),24200.f,472.f);
            }
            const FVector Verge(6000.f+Side*287.f,Y,-8);
            Stone(TEXT("SM_Crypt_Wall_Floor_Trim"),Verge,FVector(569,33,32),90);
            if(Block%2==1)
            {
                const FVector Tree(6000.f+Side*1524.f,Y-184,-79);
                Cave(TEXT("Nature"),TEXT("SM_Aspen_Tree_01"),Tree,FVector(0,0,771),Side*Block*39);
            }
        }
    }
    const FVector Command(6000,-3320,-5);
    DressRoof(PlaceScenery(Scene,TEXT("/Game/Art/Barracks/Barracks.Barracks"),Command,
        FVector(0,0,468),FRotator(0,180.f,0)));
    WorldLight(Scene,Command+FVector(0,289,230),FLinearColor(1.f,.48f,.18f),74000.f,870.f);
    for(const float Side:{-1.f,1.f})
    {
        const FVector Pillar=Command+FVector(Side*246,357,0);
        Stone(TEXT("SM_Crypt_Pillar"),Pillar,FVector(111,118,193));
        MedievalMesh(Scene,TEXT("Props"),TEXT("SM_Statue_Hooded"),Pillar+FVector(0,0,193),
            FVector(0,0,241),FRotator(0,180,0));
    }

    for (float X:{-213.f,213.f})
    {
        const FVector Pier=Command+FVector(X,-233,0);
        Stone(TEXT("SM_Crypt_Pillar"),Pier,FVector(202,199,692));
        Stone(TEXT("SM_Crypt_Pillar"),Pier+FVector(0,0,688),FVector(134,131,151));
        BeaconFire(Pier+FVector(0,0,833),.95f);
    }
    // Keep the lantern sign directly above the clickable tavern.
    Stone(TEXT("SM_Crypt_Doorway"),TavernLocation+FVector(0,119,-60),FVector(350,71,267),180.f);
    Kit(Scene,TEXT("banner_patternB_blue"),TavernLocation+FVector(0,154,126),
        FVector(124,20,126),FRotator(0,180.f,0));
    BeaconFire(TavernLocation+FVector(-176,178,-56),.83f);
}
