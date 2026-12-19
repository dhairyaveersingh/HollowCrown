#include "CrownGame.h"
#include "CrownCombatTrails.h"
#include "CrownDynamicBeacon.h"
#include "CrownArt.h"
#include "CrownFabMesh.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/CommandLine.h"
#include "Misc/OutputDevice.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Components/BillboardComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Components/SkeletalMeshComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogCrown, Log, All);

namespace Crown
{
USkeletalMeshComponent* Model(AActor*,const FString&,float,float);
USkeletalMeshComponent* FabModel(AActor*,const FString&,float,float);
USkeletalMeshComponent* RecruitModel(AActor*,ERecruitClass,float,float);
void Animate(USkeletalMeshComponent*,const FString&);
void ReplaceGeometry(AActor*,UStaticMeshComponent* Keep=nullptr);
void WolfDetails(AActor*,USkeletalMeshComponent*,bool);

FLinearColor Color(uint32 Hex)
{
    return FLinearColor::FromSRGBColor(FColor((Hex>>16)&255,(Hex>>8)&255,Hex&255));
}
UStaticMeshComponent* Shape(AActor* Owner, const TCHAR* Type, FVector Position, FVector Size,
    uint32 Hex, bool bCollision=false, FRotator Rotation=FRotator::ZeroRotator)
{
    UStaticMeshComponent* Part=NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Part);
    Part->SetupAttachment(Owner->GetRootComponent());
    const FString Path=FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Type,Type);
    Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
    Part->SetRelativeLocation(Position);
    Part->SetRelativeScale3D(Size/100.f);
    Part->SetRelativeRotation(Rotation);
    Part->SetCollisionEnabled(bCollision?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
    Part->SetCollisionObjectType(bCollision?ECC_WorldStatic:ECC_WorldDynamic);
    Part->SetCollisionResponseToAllChannels(ECR_Block);
    Part->SetGenerateOverlapEvents(false);
    Part->bCastDynamicShadow=true;
    Part->RegisterComponent();
    UMaterialInterface* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if(Base)
    {
        UMaterialInstanceDynamic* Material=UMaterialInstanceDynamic::Create(Base,Owner);
        Material->SetVectorParameterValue(TEXT("Color"),Color(Hex));
        Part->SetMaterial(0,Material);
    }
    return Part;
}
AActor* Actor(UWorld* World, FVector Position=FVector::ZeroVector)
{
    AActor* A=World->SpawnActor<AActor>();
    USceneComponent* Root=NewObject<USceneComponent>(A);
    A->AddInstanceComponent(Root); A->SetRootComponent(Root); Root->RegisterComponent();
    A->SetActorLocation(Position); return A;
}
ACrownGameMode* Game(const UObject* Context)
{
    return Cast<ACrownGameMode>(UGameplayStatics::GetGameMode(Context));
}
void Beam(UWorld* World,FVector From,FVector To,uint32 Hex,float Thickness=7)
{
    const ETone Tone = (Hex==0xEE8B84 || Hex==0xEFC18C || Hex==0xF09B8F)
        ? ETone::Blood : (Hex==0xFFE0A4 ? ETone::Gold : ETone::Tide);
    TraceFX(World,{EStroke::Bolt,Tone,From,To-From,Thickness*.65f,.16f});
}
void Torch(AActor* A,FVector P)
{
    Shape(A,TEXT("Cube"),P,FVector(24,24,115),0x393044);
    Shape(A,TEXT("Sphere"),P+FVector(0,0,68),FVector(34,34,47),0xFFBB58);
    UPointLightComponent* Light=NewObject<UPointLightComponent>(A);
    A->AddInstanceComponent(Light); Light->SetupAttachment(A->GetRootComponent());
    Light->SetRelativeLocation(P+FVector(0,0,100)); Light->SetLightColor(Color(0xFFAB57));
    Light->SetIntensity(18000); Light->SetAttenuationRadius(400); Light->SetCastShadows(false); Light->RegisterComponent();
}
}
using namespace Crown;

ACrownHero::ACrownHero()
{
    PrimaryActorTick.bCanEverTick=true;
    Body=CreateDefaultSubobject<USphereComponent>(TEXT("Collision")); SetRootComponent(Body);
    Body->InitSphereRadius(28); Body->SetCollisionProfileName(TEXT("Pawn"));
    Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Health=CreateDefaultSubobject<UCrownHealth>(TEXT("Health"));
}
void ACrownHero::BeginPlay()
{
    Super::BeginPlay();
    CharacterMesh=FabModel(this,TEXT("Greystone"),185,-65);
    if(!CharacterMesh) CharacterMesh=Model(this,TEXT("Warrior"),158,-65);
    if(CharacterMesh) { Animate(CharacterMesh,TEXT("Idle_Weapon")); return; }
    Shape(this,TEXT("Cube"),FVector(0,0,2),FVector(45,29,48),0x3CC4C0);
    Shape(this,TEXT("Cube"),FVector(0,-17,0),FVector(46,8,58),0x1C536C);
    Shape(this,TEXT("Sphere"),FVector(0,0,40),FVector(35,32,32),0xE9C49B);
    Shape(this,TEXT("Cube"),FVector(0,-3,57),FVector(38,35,9),0xDCE8EC);
    Shape(this,TEXT("Cube"),FVector(-13,0,-34),FVector(14,23,30),0x222E43);
    Shape(this,TEXT("Cube"),FVector(13,0,-34),FVector(14,23,30),0x222E43);
    Sword=Shape(this,TEXT("Cube"),FVector(36,26,4),FVector(9,70,8),0xEFF5E9);
    Shape(this,TEXT("Cube"),FVector(36,0,4),FVector(29,9,10),0xDDAA51);
}
void ACrownHero::Tick(float Dt)
{
    Super::Tick(Dt);
    ACrownGameMode* G=Game(this);
    if(!G||G->bPaused||G->bTavernOpen||G->bOverworld||G->Phase==ECrownPhase::Victory||G->Phase==ECrownPhase::Defeat) return;
    Stamina=FMath::Min(100.f,Stamina+Dt*(bCharging?0.f:23.f));
    DodgeCooldown=FMath::Max(0.f,DodgeCooldown-Dt); NovaCooldown=FMath::Max(0.f,NovaCooldown-Dt); HealCooldown=FMath::Max(0.f,HealCooldown-Dt);
    if(DodgeTime>0) { const float DashStep=FMath::Min(Dt,DodgeTime);DodgeTime=FMath::Max(0.f,DodgeTime-Dt);FHitResult Hit;AddActorWorldOffset(DashDirection*1100*DashStep,true,&Hit); }
    if(bCharging) { SpellCharge=FMath::Min(1.2f,SpellCharge+Dt); if(ChargeVisual) ChargeVisual->SetRelativeScale3D(FVector(.14f+SpellCharge*.24f)); if(SpellCharge>=1.2f) ReleaseCharge(); }
    AttackCooldown=FMath::Max(0.f,AttackCooldown-Dt);
    const float BeforeHitGrace=Invulnerability;
    Invulnerability=FMath::Max(0.f,Invulnerability-Dt);
    Swing=FMath::Max(0.f,Swing-Dt);ComboReset=FMath::Max(0.f,ComboReset-Dt);
    VisualStride=FMath::Max(0.f,VisualStride-Dt);
    if (auto* Fab=Cast<UCrownFabMesh>(CharacterMesh))
    {
        const FName Strike=Combo==0?TEXT("Finisher"):(Combo==2?TEXT("Followup"):TEXT("Attack"));
        if (DodgeTime>0) Fab->PlayClip(TEXT("Dodge"));
        else if (bCharging) Fab->PlayClip(TEXT("Cast"));
        else if (Swing>0) Fab->PlayClip(Strike);
        else Fab->PlayClip(VisualStride>0?TEXT("Move"):TEXT("Idle"));
    }
    else if (CharacterMesh) Animate(CharacterMesh,DodgeTime>0?TEXT("Roll"):Swing>0?TEXT("Sword_AttackFast"):VisualStride>0?TEXT("Run_Weapon"):TEXT("Idle_Weapon"));
    if(Sword) Sword->SetRelativeRotation(FRotator(0,Swing>0?FMath::Sin(Swing*28)*65:0,0));
    if (BeforeHitGrace>.56f && Invulnerability<=.56f)
        TraceFX(GetWorld(),{EStroke::Sparks,ETone::Blood,GetActorLocation(),FVector::ZeroVector,96,.28f});
}
void ACrownHero::Move(FVector Direction,float Dt)
{
    MoveIntent=Direction.GetSafeNormal2D();
    ACrownGameMode* G=Game(this);
    if(!G || (G->Phase!=ECrownPhase::Dungeon&&G->Phase!=ECrownPhase::Wave&&G->Phase!=ECrownPhase::Preparation) || G->bPaused || G->bTavernOpen || G->bOverworld || DodgeTime>0 || Direction.IsNearlyZero()) return;
    VisualStride=.15f;
    Direction=Direction.GetSafeNormal(); Facing=Direction;
    SetActorRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(-Facing.X,Facing.Y)),0));
    AddActorWorldOffset(Direction*MoveSpeed*Dt*(bCharging?.55f:1.f),true);
    if(G->Phase!=ECrownPhase::Dungeon) { FVector P=GetActorLocation(); P.X=FMath::Clamp(P.X,4800.f,7200.f);P.Y=FMath::Clamp(P.Y,-250.f,2000.f);SetActorLocation(P); }
}
void ACrownHero::Attack()
{
    ACrownGameMode* G=Game(this);
    if(!G || (G->Phase!=ECrownPhase::Dungeon&&G->Phase!=ECrownPhase::Wave) || G->bPaused || DodgeTime>0 || bCharging || AttackCooldown>0) return;
    if(ComboReset<=0)Combo=0;
    Combo=(Combo+1)%3;ComboReset=1.2f;
    AttackCooldown=Combo==0?.52f:.34f; Swing=Combo==0?.46f:.31f; G->Cue(0);
    SetActorRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(-Facing.X,Facing.Y)),0));
    for(ACrownMonster* M:G->Monsters)
    {
        if(!IsValid(M)||M->bDefense!=(G->Phase==ECrownPhase::Wave)||M->bResolved) continue;
        FVector Delta=M->GetActorLocation()-GetActorLocation(); Delta.Z=0;
        if(Delta.Size()<=AttackRange && FVector::DotProduct(Delta.GetSafeNormal(),Facing)>.15f) {
            FHitResult Wall; FCollisionQueryParams Q;Q.AddIgnoredActor(this);Q.AddIgnoredActor(M);
            if(!GetWorld()->LineTraceSingleByObjectType(Wall,GetActorLocation(),M->GetActorLocation(),FCollisionObjectQueryParams(ECC_WorldStatic),Q)) {
                M->Hit(AttackDamage*(Combo==0?1.65f:1.f));
                if(IsValid(M)&&!M->bResolved&&Combo==0) M->Stunned=.25f;
            }
        }
    }
    // Alternate swing direction. The third strike leaves a heavier gilt edge.
    const FVector Axis(Facing.X,Facing.Y,Combo==2 ? -1.f : 1.f);
    TraceFX(GetWorld(),{EStroke::Slash,Combo==0 ? ETone::Gold : ETone::Tide,
        GetActorLocation()+FVector(0,0,21),Axis,AttackRange,Combo==0 ? .29f : .21f});
}
ACrownMonster::ACrownMonster()
{
    PrimaryActorTick.bCanEverTick=true;
    Body=CreateDefaultSubobject<USphereComponent>(TEXT("Collision")); SetRootComponent(Body);
    Body->InitSphereRadius(30); Body->SetCollisionProfileName(TEXT("Pawn"));
    Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Health=CreateDefaultSubobject<UCrownHealth>(TEXT("Health"));
}
void ACrownMonster::Initialize(bool bForDefense,bool bArmored,bool bWerewolf)
{
    bDefense=bForDefense; bTough=bArmored; bBoss=bWerewolf;
    Health->ResetHealth(bBoss?(bDefense?500.f:700.f):(bTough?150.f:(bDefense?60.f:56.f)));
    Speed=bBoss?(bDefense?110.f:275.f):(bDefense?(bTough?95.f:135.f):225.f);
    DetectionRange=bBoss?1000.f:800.f; AttackReach=bBoss?210.f:(bCaster?480.f:135.f);
    if (bBoss && bDefense) AttackReach = 235.f;
    State=bDefense?EMonsterState::Route:EMonsterState::Idle;
    if (bBoss || bTough) SetActorScale3D(FVector(bBoss ? 1.8f : 1.23f));
    CharacterMesh = bBoss
        ? FabModel(this, TEXT("Sevarog"), bDefense ? 205.f : 172.f, -50.f)
        : FabModel(this, TEXT("Barghest"), 112.f, -60.f);
    if (!CharacterMesh && !bBoss) CharacterMesh = FabModel(this, TEXT("Khaimera"), 155.f, -50.f);
    if (bBoss && !CharacterMesh)
        UE_LOG(LogCrown, Warning, TEXT("Sevarog unavailable. The Pale Regent is using the bundled stand-in. See README."));
    const bool bFabVisual = CharacterMesh != nullptr;
    if (!CharacterMesh) CharacterMesh=Model(this,TEXT("Yeti"),bBoss?170:130,-50);
    if (CharacterMesh)
    {
        Animate(CharacterMesh,TEXT("Idle"));
        if (!bFabVisual) WolfDetails(this,CharacterMesh,bBoss);
    }
    else
    {
        // Only construct the primitive emergency fallback when every mesh is unavailable.
        const uint32 Skin=bBoss?0x677688:(bTough?0xA56D45:0xA75C3D);
        Torso=Shape(this,TEXT("Sphere"),FVector(0,0,0),FVector(bBoss?65:44,36,50),Skin);
        Shape(this,TEXT("Sphere"),FVector(0,7,40),FVector(bBoss?58:44,35,32),Skin);
        // Long snout, pointed ears, tail and teeth distinguish Hollowbound from the wolf alpha.
        Shape(this,TEXT("Sphere"),FVector(0,30,36),FVector(bBoss?35:32,29,20),bBoss?0xA0A8AE:0xD39A63);
        Shape(this,TEXT("Cube"),FVector(0,47,40),FVector(19,7,9),0x242B39);
        for(float X:{-16.f,16.f})
        {
            Shape(this,TEXT("Cone"),FVector(X,2,69),FVector(22,20,bBoss?47:29),Skin);
            Shape(this,TEXT("Cube"),FVector(X,28,52),FVector(8,4,7),bBoss?0xF4CB68:0xF9DF8B);
            Shape(this,TEXT("Cube"),FVector(X*.65f,44,27),FVector(5,6,14),0xF3E6CE);
            Shape(this,TEXT("Cube"),FVector(X,0,-35),FVector(17,28,27),Skin);
        }
        Shape(this,TEXT("Cone"),FVector(0,-39,-12),FVector(17,17,bBoss?75:60),Skin,false,FRotator(-65,0,0));
        if(bBoss)
        {
            Shape(this,TEXT("Cube"),FVector(0,-5,14),FVector(83,43,20),0x8D9AA4);
            for(float X:{-41.f,41.f})
            {
                Shape(this,TEXT("Cube"),FVector(X,10,-3),FVector(18,30,40),Skin);
                for(int32 I=0;I<3;I++) Shape(this,TEXT("Cube"),FVector(X-5+I*5,30,-15),FVector(3,20,5),0xE9E6D9);
            }
        }
        else
        {
            Shape(this,TEXT("Cube"),FVector(31,27,-3),FVector(8,51,7),0xB9A58C);
            if(bTough)
            {
                Shape(this,TEXT("Cube"),FVector(0,0,7),FVector(59,45,21),0x586271);
                Shape(this,TEXT("Cube"),FVector(0,0,61),FVector(48,38,10),0x586271);
            }
        }
        for(float Side:{-1.f,1.f}) {
            Shape(this,TEXT("Sphere"),FVector(Side*30,0,2),FVector(24,29,45),Skin,false,FRotator(0,0,Side*15));
            Shape(this,TEXT("Sphere"),FVector(Side*31,12,-17),FVector(18,25,27),Skin);
            for(int32 I=0;I<3;I++) Shape(this,TEXT("Cone"),FVector(Side*(22+I*7),24,-22),FVector(4,5,20),0xE9D9B5,false,FRotator(-60,0,0));
            for(int32 I=0;I<4;I++) Shape(this,TEXT("Cone"),FVector(Side*(22+I*4),-8,37-I*8),FVector(18,25,36),bBoss?0xCBD0C1:0x5E493F,false,FRotator(0,0,Side*40));
        }
        if(bBoss) {
            Shape(this,TEXT("Cylinder"),FVector(0,2,66),FVector(57,42,12),0xC4A25A);
            for(int32 I=0;I<5;I++) { float A=I*2*PI/5; Shape(this,TEXT("Cone"),FVector(FMath::Cos(A)*24,2+FMath::Sin(A)*18,80),FVector(10,10,31),0xE3C981); }
            Shape(this,TEXT("Sphere"),FVector(0,25,73),FVector(13,10,17),0xE75267);
            Shape(this,TEXT("Cube"),FVector(0,-26,0),FVector(65,9,75),0x7A3045);
        }
    }
    if (bBoss && !bDefense)
        WorldLight(this,FVector(0,40,72),FLinearColor(.07,.52,.78),5900,325);
    if (!bBoss)
    {
        const FLinearColor Rim=bCaster?FLinearColor(.63f,.15f,1.f):
            (bTough?FLinearColor(1,.14,.044):FLinearColor(.83,.30,.095));
        WorldLight(this,FVector(-21,75,79),Rim,bTough?1770:1190,147);
    }
    if(bDefense && bBoss)
        BuildSiegeRegentVisuals();
    else if(!bDefense)
    {
        const float TellReach=bCaster?70.f:AttackReach;
        const FLinearColor TellColor=bBoss?FLinearColor(1,.19f,.10f):
            (bCaster?FLinearColor(1.f,.08f,.025f):FLinearColor(.95f,.31f,.095f));
        AttackTell=GroundRing(*this,TellReach,bBoss?15.f:9.f,7.f,TellColor,bBoss?3.f:1.8f);
        AttackTell->SetVisibility(false);
    }
}
ACrownPickup::ACrownPickup()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
void ACrownPickup::Tick(float Dt)
{
    Super::Tick(Dt); Age+=Dt;
    SetActorLocation(Origin+FVector(0,0,FMath::Sin(Age*3)*9)); AddActorLocalRotation(FRotator(0,50*Dt,0));
    ACrownGameMode* G=Game(this);
    if(G && G->Phase==ECrownPhase::Dungeon && G->Hero && FVector::Dist2D(GetActorLocation(),G->Hero->GetActorLocation())<85)
    {
        G->Crystals+=Value; G->Cue(2); G->Notify(FString::Printf(TEXT("+%d embers recovered"),Value)); Destroy();
    }
}

ACrownDefender::ACrownDefender()
{
    PrimaryActorTick.bCanEverTick=true;
    USphereComponent* Collision=CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
    Collision->InitSphereRadius(24); Collision->SetCollisionProfileName(TEXT("Pawn"));
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore); SetRootComponent(Collision);
    Health=CreateDefaultSubobject<UCrownHealth>(TEXT("Health"));
}
bool ACrownDefender::IsMelee() const { return Class==ERecruitClass::Fighter || Class==ERecruitClass::Tank; }
void ACrownDefender::Initialize(ERecruitClass NewClass,int32 ID,ACrownBuildSite* NewSite)
{
    Class=NewClass; RecruitID=ID; Site=NewSite; Home=GetActorLocation();
    SetActorScale3D(FVector(Class==ERecruitClass::Tank?1.75f:1.5f));
    uint32 Cloth=0x68BC88;
    switch(Class)
    {
    case ERecruitClass::Archer: Damage=16; Interval=.45f; Range=1050; Health->ResetHealth(80); break;
    case ERecruitClass::Mage: Cloth=0xB78CE8; Damage=48; Interval=1.7f; Range=1100; Health->ResetHealth(70); break;
    case ERecruitClass::Fighter: Cloth=0xE5B56C; Damage=25; Interval=.65f; Range=125; Health->ResetHealth(115); break;
    case ERecruitClass::Tank: Cloth=0x72ABD9; Damage=10; Interval=1.f; Range=125; BlockCapacity=3; Health->ResetHealth(260); break;
    }
    if(Class==ERecruitClass::Cannon) {
        Damage=85; Interval=2.8f; Range=1350; Health->ResetHealth(100); SetActorScale3D(FVector(1.2f));
        Shape(this,TEXT("Cube"),FVector(0,0,-15),FVector(72,100,30),0x674833);
        for(float X:{-44.f,44.f}) { Shape(this,TEXT("Cylinder"),FVector(X,0,-15),FVector(60,60,15),0xA18A55,false,FRotator(0,0,90)); }
        Weapon=Shape(this,TEXT("Cylinder"),FVector(0,25,17),FVector(42,42,125),0x38444D,false,FRotator(0,0,-80));
        Shape(this,TEXT("Cylinder"),FVector(0,86,27),FVector(34,34,8),0x101B23,false,FRotator(0,0,90));
        return;
    }
    CharacterMesh=RecruitModel(this,Class,Class==ERecruitClass::Tank?114.f:122.f,-55.f);
    if(CharacterMesh) { Animate(CharacterMesh,TEXT("Idle_Weapon")); return; }
    Shape(this,TEXT("Sphere"),FVector(0,0,0),FVector(46,32,58),Cloth);
    Shape(this,TEXT("Cube"),FVector(0,-21,0),FVector(48,8,58),Cloth);
    Shape(this,TEXT("Sphere"),FVector(0,0,40),FVector(34,30,35),0xE6BE98);
    for(float X:{-13.f,13.f}) Shape(this,TEXT("Cube"),FVector(X,0,-34),FVector(15,25,28),0x27364A);
    if(Class==ERecruitClass::Mage)
    {
        Shape(this,TEXT("Cone"),FVector(0,0,78),FVector(53,53,55),Cloth);
        Weapon=Shape(this,TEXT("Cube"),FVector(36,8,15),FVector(8,8,115),0x765B4B);
        Shape(this,TEXT("Sphere"),FVector(36,8,81),FVector(27,27,27),0xE4C9FF);
    }
    else if(Class==ERecruitClass::Archer)
    {
        Shape(this,TEXT("Cone"),FVector(0,-4,62),FVector(43,43,25),0x3E7559);
        Weapon=Shape(this,TEXT("Cube"),FVector(35,19,15),FVector(8,8,75),0xBE925B,false,FRotator(0,0,24));
        Shape(this,TEXT("Cube"),FVector(35,6,15),FVector(3,3,68),0xF5E9C6);
        Shape(this,TEXT("Cube"),FVector(-18,-24,10),FVector(15,15,70),0x674A3D);
    }
    else
    {
        Shape(this,TEXT("Cube"),FVector(0,-2,60),FVector(42,36,13),0xBCCAD2);
        Weapon=Shape(this,TEXT("Cube"),FVector(36,26,7),FVector(9,75,9),0xE2EFF5);
        Shape(this,TEXT("Cube"),FVector(36,0,7),FVector(28,8,10),0xEAC27D);
        if(Class==ERecruitClass::Tank)
        {
            Shape(this,TEXT("Cube"),FVector(-32,24,0),FVector(45,15,70),0x4E7CA9);
            Shape(this,TEXT("Cube"),FVector(-32,33,0),FVector(7,3,55),0xDEEAF1);
        }
    }
}

ACrownMonster* ACrownDefender::FindTarget() const
{
    ACrownGameMode* G=Game(this); if(!G||bDead) return nullptr;
    ACrownMonster* Best=nullptr; float Score=-MAX_flt;
    for(ACrownMonster* M:G->Monsters)
    {
        if(!IsValid(M)||M->bResolved||M->bDefense==bDungeonCompanion) continue;
        const float Distance=FVector::Dist2D(GetActorLocation(),M->GetActorLocation());
        if(IsMelee())
        {
            if(FVector::Dist2D(Home,M->GetActorLocation())>GuardRadius) continue;
            const float Candidate=-Distance;
            if(Candidate>Score) { Best=M; Score=Candidate; }
        }
        else if(Distance<=Range && M->RouteProgress>Score) { Best=M; Score=M->RouteProgress; }
    }
    return Best;
}
void ACrownDefender::Tick(float Dt)
{
    Super::Tick(Dt);
    ACrownGameMode* G=Game(this); if(!G||bDead||G->bPaused||IsHidden()) return;
    if(CharacterMesh) {
        FString Clip=TEXT("Idle_Weapon");
        const float AttackTime=Class==ERecruitClass::Mage?.75f:.35f;
        if(Cooldown>Interval-AttackTime) Clip=Class==ERecruitClass::Archer?TEXT("Bow_Attack_Shoot"):Class==ERecruitClass::Mage?TEXT("Spell1"):Class==ERecruitClass::Tank?TEXT("Staff_Attack"):TEXT("Sword_AttackFast");
        else if(bDungeonCompanion&&G->Hero&&FVector::Dist2D(GetActorLocation(),G->Hero->GetActorLocation())>210) Clip=TEXT("Run_Weapon");
        Animate(CharacterMesh,Clip);
    }
    DamageGrace=FMath::Max(0.f,DamageGrace-Dt);
    if(bDungeonCompanion) { if(G->Phase==ECrownPhase::Dungeon) TickDungeon(Dt); return; }
    if(G->Phase==ECrownPhase::Preparation) { SetActorLocation(Home); return; }
    if(G->Phase!=ECrownPhase::Wave) return;
    Cooldown=FMath::Max(0.f,Cooldown-Dt);
    if(Weapon&&IsMelee()) Weapon->SetRelativeRotation(FRotator(0,Cooldown>Interval-.2f?45.f:0.f,0));
    ACrownMonster* Target=FindTarget();
    if(!Target)
    {
        if(IsMelee()) SetActorLocation(FMath::VInterpConstantTo(GetActorLocation(),Home,Dt,200));
        return;
    }
    FVector Direction=Target->GetActorLocation()-GetActorLocation(); Direction.Z=0;
    SetActorRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(-Direction.X,Direction.Y)),0));
    if(IsMelee()&&Direction.Size()>100)
    {
        AddActorWorldOffset(Direction.GetSafeNormal()*FMath::Min(220*Dt,Direction.Size()-95),false);
        return;
    }
    if(Cooldown>0) return;
    Cooldown=Interval;
    const float ActualDamage=Damage*(Site&&!Site->bGround&&Site->bUpgraded?1.6f:1.f);
    const FVector From=GetActorLocation()+FVector(0,0,25), Impact=Target->GetActorLocation()+FVector(0,0,10);
    const uint32 Color=Class==ERecruitClass::Mage?0xD1A6FF:Class==ERecruitClass::Archer?0xA3F1B0:0xFFE0A4;
    Beam(GetWorld(),From,Impact,Color,Class==ERecruitClass::Mage?12:5);
    G->Cue(Class==ERecruitClass::Mage?4:3);
    if(Class==ERecruitClass::Mage||Class==ERecruitClass::Cannon)
    {
        const float Splash=Class==ERecruitClass::Cannon?210.f:135.f;
        // Copy impact position before damage can destroy the primary target.
        for(ACrownMonster* M:G->Monsters)
            if(IsValid(M)&&M->bDefense&&!M->bResolved&&FVector::Dist2D(M->GetActorLocation(),Impact)<Splash) M->Hit(ActualDamage);
        TraceFX(GetWorld(),{EStroke::Wave,Class==ERecruitClass::Mage ? ETone::Tide : ETone::Gold,
            FVector(Impact.X,Impact.Y,13),FVector::ZeroVector,Splash,.32f});
    }
    else Target->Hit(ActualDamage);
}
void ACrownDefender::Hit(float Amount)
{
    if(bDead||Amount<=0||DamageGrace>0) return;
    if(bDungeonCompanion) DamageGrace=.35f;
    if(Health->Damage(Amount)) Die();
}
void ACrownDefender::Die()
{
    if(bDead) return;
    bDead=true; Health->Damage(Health->Current);
    if(ACrownGameMode* G=Game(this)) G->RegisterDeath(this);
    if(IsValid(Site)) { Site->Garrison.Remove(this); Site->Occupant=Site->Garrison.IsEmpty()?nullptr:Site->Garrison[0]; }
    AActor* Memorial=Actor(GetWorld(),Home-FVector(0,0,bDungeonCompanion?70:(IsMelee()?70:265)));
    Shape(Memorial,TEXT("Cube"),FVector(0,0,20),FVector(10,10,48),0x8E8178);
    Shape(Memorial,TEXT("Cube"),FVector(0,0,28),FVector(38,9,9),0x8E8178);
    if(ACrownGameMode* G=Game(this)) G->RunActors.Add(Memorial);
    Memorial->SetLifeSpan(8); Destroy();
}

ACrownBuildSite::ACrownBuildSite()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Health=CreateDefaultSubobject<UCrownHealth>(TEXT("TowerHealth"));
}
void ACrownBuildSite::Rebuild()
{
    for(UStaticMeshComponent* Part:Structure) if(IsValid(Part)) Part->DestroyComponent();
    Structure.Empty(); bCollapsed=false; bUpgraded=false;
    Health->ResetHealth(bGround?1:(SiteIndex==0?260:420));
    if(bGround) return;
    // DeploymentOffset is measured to the character origin, 82 cm above the boots.
    const bool Main=SiteIndex==1;
    const float Width=Main?700.f:380.f, Height=Main?300.f:220.f;
    const float Depth=Main?220.f:300.f;
    const float Half=Width*.5f, Face=Depth*.5f;
    const auto Stone=[&](const TCHAR* Mesh, FVector Position, FVector Size, float Yaw=0.f)
    {
        const FRotator Rotation(0,Yaw,0);
        if(auto* Part=MedievalMesh(this,TEXT("Architecture/Crypt"),Mesh,Position,Size,Rotation))
            Structure.Add(Part);
        else
            Structure.Add(Kit(this,TEXT("wall"),Position,Size,Rotation,false));
    };

    // The gate is visible from both sides in the survey. Keep its shoulders low
    // enough that archers in the two outermost slots stay visible.
    for(const float Side:{-1.f,1.f})
    {
        const float Yaw=Side>0.f?180.f:0.f;
        Stone(Main?TEXT("SM_Crypt_Doorway"):TEXT("SM_Crypt_Wall_Decorative_B"),
            FVector(0,Side*(Face-18),-28),FVector(Main?392.f:Width,55,Height+29),Yaw);
        if(Main)
            for(const float Wing:{-1.f,1.f})
                Stone(TEXT("SM_Crypt_Wall_Decorative_D"),FVector(Wing*270,Side*(Face-18),-28),
                    FVector(171,48,Height+29),Yaw);
        Stone(TEXT("SM_Crypt_Wall"),FVector(Side*(Half-6),0,-28),FVector(Depth,20,Height+29),Side*90.f);
        Stone(TEXT("SM_Crypt_Wall_Floor_Trim"),FVector(0,Side*Face,Height-26),
            FVector(Width+42,65,36),Yaw);
        Stone(TEXT("SM_Crypt_Wall_Floor_Trim"),FVector(Side*Half,0,Height-26),
            FVector(Depth+34,59,36),90.f);
        for(const float Edge:{-1.f,1.f})
        {
            Stone(TEXT("SM_Crypt_Pillar"),FVector(Side*Half,Edge*Face,-28),FVector(90,90,Height+84));
            Structure.Add(Kit(this,TEXT("banner_patternA_red"),
                FVector(Side*Half,Edge*(Face+37),Height-173),FVector(67,9,121),
                FRotator(0,Edge>0.f?180.f:0.f,0),false));
            if(Main)
                Stone(TEXT("SM_Crypt_Pillar"),FVector(Side*188,Edge*Face,-28),FVector(70,70,Height+40));
        }
    }
    // Crenellations face the approach, leaving the camera side of the deck unobstructed.
    const int32 Teeth=Main?3:1;
    for(int32 I=-Teeth; I<=Teeth; ++I)
        Stone(TEXT("SM_Crypt_Pillar"),FVector(I*94,Face,Height+8),FVector(63,57,47));
    const FVector DeckSize(Width+30,Depth+30,1);
    if(auto* Deck=MedievalMesh(this,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Floor"),
        FVector(0,0,Height+7),DeckSize))
        Structure.Add(Deck);
    else
        Structure.Add(Kit(this,TEXT("floor_tile_large"),FVector(0,0,Height+6),DeckSize,
            FRotator::ZeroRotator,false));

    auto* Collision=Shape(this,TEXT("Cube"),FVector(0,0,Height*.5f),FVector(Width,Depth,Height),0x253344,true);
    Collision->SetVisibility(false);
    Collision->SetCastShadow(false);
    Structure.Add(Collision);
}
void ACrownBuildSite::Upgrade()
{
    if(bGround||bCollapsed||bUpgraded) return;
    bUpgraded=true;
    const float Previous=Health->Current;
    Health->Maximum+=80; Health->Current=FMath::Min(Health->Maximum,Previous+80);
    Health->OnChanged.Broadcast(Health->Current,Health->Maximum);
    Structure.Add(Kit(this,TEXT("sword_shield_gold"),FVector(0,SiteIndex==0?155.f:115.f,140),
        FVector(102,21,109),FRotator(0,180,0),false));
}
void ACrownBuildSite::Hit(float Amount)
{
    if(bGround||bCollapsed||Amount<=0) return;
    if(!Health->Damage(Amount)) return;
    bCollapsed=true; bUpgraded=false;
    for(UStaticMeshComponent* Part:Structure) if(IsValid(Part)) Part->DestroyComponent();
    Structure.Empty();
    const float Spread=SiteIndex==0?105.f:205.f;
    for(const float X:{-Spread,0.f,Spread})
        Structure.Add(Kit(this,TEXT("rubble_large"),FVector(X,X*.15f,0),FVector(170,158,80),
            FRotator(0,X*.45f,0),false));
    const auto Fallen=Garrison;
    for(ACrownDefender* D:Fallen) if(IsValid(D)&&!D->bDead) D->Die();
    Garrison.Empty(); Occupant=nullptr;
    if(ACrownGameMode* G=Game(this)) G->Notify(TEXT("A tower has fallen. Its entire garrison is lost. Recruit a replacement between waves."));
}

ACrownGameMode::ACrownGameMode()
{
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=nullptr; PlayerControllerClass=ACrownController::StaticClass();
    GateHealth=CreateDefaultSubobject<UCrownHealth>(TEXT("GateHealth"));
}
void ACrownGameMode::BeginPlay()
{
    Super::BeginPlay();
    BuildWorld();
    BuildFrontierArt();
    BuildTavernRoom();
    Camera=GetWorld()->SpawnActor<ACameraActor>();
    Camera->GetCameraComponent()->bConstrainAspectRatio=false;
    BuildPortraitStage();
    ShowPortrait(4);
    UpdateArtDirection();
    if(APlayerController* PC=UGameplayStatics::GetPlayerController(this,0)) PC->SetViewTarget(Camera);
    if(FParse::Param(FCommandLine::Get(),TEXT("CrownSmokeTest")))
    {
        bAudio=false; FTimerHandle TestHandle;
        GetWorldTimerManager().SetTimer(TestHandle,this,&ACrownGameMode::RunSmokeTests,.2f,false);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CrownTavernPreview")))
    { bAudio=false; StartRun(); LaunchExpedition(); bWerewolfCleared=true; EnterFortress(); Crystals=190; ToggleTavern(); SelectTavernVisitor(1); }
    if(FParse::Param(FCommandLine::Get(),TEXT("CrownCompanyPreview")))
    {
        bAudio=false; StartRun(); LaunchExpedition(); bWerewolfCleared=true; EnterFortress(); Crystals=500;
        for(int32 I=0;I<4;I++) { ToggleTavern(); SelectTavernVisitor(I); Recruit(ERecruitClass(I)); ToggleTavern();
            if(I<2) { SelectedSite=I; DeployRecruit(ERecruitClass(I)); }
            else DeployAt(ERecruitClass(I),FVector(6000+(I==2?-280:280),380,20));
        }
        SelectedSite=0; DeployRecruit(ERecruitClass::Cannon); SelectedSite=1; DeployRecruit(ERecruitClass::Cannon);
        ToggleTavern(); SelectTavernVisitor(0); Recruit(ERecruitClass::Archer); ToggleTavern(); DeployRecruit(ERecruitClass::Archer); NoticeTime=0;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("CrownLastAssaultPreview")) && Phase == ECrownPhase::Preparation)
    {
        Wave = 2;
        StartWave();
        SpawnedThisWave = WaveSize - 1;
        EnemiesLeft = 1;
        SpawnClock = 0.f;
        Tick(0.f);
        if (IsValid(SiegeBoss.Get()))
            SiegeBoss->SetActorLocation(FVector(6300,1760,100));
    }
    else if(FParse::Param(FCommandLine::Get(),TEXT("CrownHordePreview"))) { StartWave(); SpawnClock=0; }
    if(FParse::Param(FCommandLine::Get(),TEXT("CrownOverworldPreview"))) { bAudio=false; StartRun(); LaunchExpedition(); bWerewolfCleared=true; EnterFortress(); ToggleOverworld(); }
    if(FParse::Param(FCommandLine::Get(),TEXT("CrownPartyPreview"))) { bAudio=false; StartRun(); }
    if(FParse::Param(FCommandLine::Get(),TEXT("CrownDungeonEntryPreview")))
    {
        bAudio=false; StartRun(); LaunchExpedition(); NoticeTime=0;
        for (ACrownMonster* M : Monsters) M->SetActorTickEnabled(false);
        for (ACrownDefender* D : DungeonParty) D->SetActorTickEnabled(false);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CrownSanctumPreview"))) {
        bAudio=false;StartRun();LaunchExpedition();Hero->SetActorLocation(FVector(0,970,65));
        for(int32 I=0;I<DungeonParty.Num();I++)DungeonParty[I]->SetActorLocation(FVector(I?175:-175,1050,100));
        HeroTrail.Empty();HeroTrail.Add(Hero->GetActorLocation());UpdateDungeonCamera(0.f);NoticeTime=0;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("CrownDungeonPreview")))
    {
        bAudio = false;
        StartRun();
        LaunchExpedition();
        Hero->SetActorLocation(FVector(0, 1980, 65));
        DungeonBoss->SetActorLocationAndRotation(FVector(-70, 2330, 100), FRotator(0, 180, 0));
        for (int32 Index=0; Index<DungeonParty.Num(); ++Index)
            DungeonParty[Index]->SetActorLocation(FVector(Index ? 280 : -280, 2020, 100));
        HeroTrail.Reset();
        HeroTrail.Add(Hero->GetActorLocation());
        UpdateDungeonCamera(0.f);
        NoticeTime = 0.f;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CrownBeaconPreview")))
    {
        bAudio=false; ToggleBeaconInspection(); Beacon->ToggleSatellite();
        Beacon->SetActorRotation(FRotator(0,65,0));
        if(FParse::Param(FCommandLine::Get(),TEXT("BeaconOff")))
        { Beacon->ToggleLight(); Beacon->ToggleSatellite(); Beacon->SetActorRotation(FRotator(0,-25,0)); }
    }
    FString CombatDemoDirectory;
    if (FParse::Value(FCommandLine::Get(), TEXT("CrownHealthDemoDir="), CombatDemoDirectory))
        RecordDungeonCombatDemo(CombatDemoDirectory, true);
    else if (FParse::Value(FCommandLine::Get(), TEXT("CrownEnemyDemoDir="), CombatDemoDirectory))
        RecordDungeonCombatDemo(CombatDemoDirectory, false);
#if !UE_BUILD_SHIPPING
    FString Gallery;
    if (FParse::Value(FCommandLine::Get(),TEXT("CrownGallery="),Gallery))
        RunGallery(Gallery);
#endif
    FString CapturePath;
    if(FParse::Value(FCommandLine::Get(),TEXT("CrownCapture="),CapturePath))
    {
        FTimerHandle Handle;
        float CaptureDelay=2;FParse::Value(FCommandLine::Get(),TEXT("CrownCaptureDelay="),CaptureDelay);
        GetWorldTimerManager().SetTimer(Handle,FTimerDelegate::CreateLambda([CapturePath]()
        { FScreenshotRequest::RequestScreenshot(CapturePath,true,false); }),CaptureDelay,false);
    }
}
void ACrownGameMode::ToggleBeaconInspection()
{
    if(!Beacon||!Camera||bPaused||bTavernOpen||bOverworld) return;
    if(!bBeaconInspect&&Phase!=ECrownPhase::Menu&&Phase!=ECrownPhase::Preparation) return;
    if(bBeaconInspect)
    {
        Camera->GetCameraComponent()->ProjectionMode=bPreviousPerspective?ECameraProjectionMode::Perspective:ECameraProjectionMode::Orthographic;
        Camera->SetActorTransform(BeaconPreviousCamera);
        Camera->GetCameraComponent()->OrthoWidth=BeaconPreviousWidth;
        Beacon->SetRotationInput(0);
    }
    else
    {
        bPreviousPerspective=Camera->GetCameraComponent()->ProjectionMode==ECameraProjectionMode::Perspective;
        Camera->GetCameraComponent()->ProjectionMode=ECameraProjectionMode::Orthographic;
        BeaconPreviousCamera=Camera->GetActorTransform();
        BeaconPreviousWidth=Camera->GetCameraComponent()->OrthoWidth;
        Camera->GetCameraComponent()->OrthoWidth=850;
        Camera->SetActorLocation(Beacon->InitialLocation+FVector(0,-600,850));
        Camera->SetActorRotation(FRotator(-55,90,0));
    }
    bBeaconInspect=!bBeaconInspect;
}
void ACrownGameMode::SpawnPickup(FVector Position,int32 Value)
{
    ACrownPickup* P=GetWorld()->SpawnActor<ACrownPickup>(Position,FRotator::ZeroRotator);
    P->Value=Value; P->Origin=Position;
    // A small reliquary with a live flame and a warm pool of light.
    MedievalMesh(P,TEXT("Props"),TEXT("SM_Decor_Ring"),FVector(0,0,-20),FVector(34,8,47));
    WorldEmitter(P,TEXT("/Game/MedievalDungeon/Particles/P_Torch_Fire.P_Torch_Fire"),FVector(0,0,-17),.48f);
    WorldLight(P,FVector(0,0,2),FLinearColor(1,.44,.08),2250,171);
    Pickups.Add(P); RunActors.Add(P);
}
void ACrownGameMode::SpawnDungeon()
{
    Hero=GetWorld()->SpawnActor<ACrownHero>(FVector(0,-300,65),FRotator::ZeroRotator);
    Hero->Health->ResetHealth(100); RunActors.Add(Hero);
    // Register the combat material while selecting a party, before the first swing.
    UCrownCombatTrails::ForHero(Hero);
    const FVector Positions[]={FVector(-210,90,60),FVector(220,250,60),FVector(-280,1130,60),FVector(260,1270,60),FVector(-240,2160,60),FVector(240,2320,100)};
    for(int32 I=0;I<6;I++)
    {
        ACrownMonster* M=GetWorld()->SpawnActor<ACrownMonster>(Positions[I],FRotator::ZeroRotator);
        M->bCaster=I==3; M->Initialize(false,I==5,I==5); if(I==5) DungeonBoss=M;
        M->SetActorRotation(FRotator(0,180,0));
        Monsters.Add(M); RunActors.Add(M);
    }
    for(FVector P:{FVector(-440,300,65),FVector(440,1390,65),FVector(-410,2440,65),FVector(410,2530,65)}) SpawnPickup(P,15);
}
void ACrownGameMode::StartRun()
{
    CancelPlacement();
    UGameplayStatics::SetGamePaused(this,false); bPaused=false;
    for(AActor* A:RunActors) if(IsValid(A)) A->Destroy();
    RunActors.Empty(); Monsters.Empty(); Pickups.Empty(); Defenders.Empty(); Recruits.Empty(); DungeonParty.Empty(); HeroTrail.Empty();
    bTavernOpen=false; TavernSelection=INDEX_NONE; bWerewolfCleared=false; Casualties=0; LastCasualty.Empty(); SelectedPartySlot=0;
    for(ACrownBuildSite* Site:Sites) { Site->Occupant=nullptr; Site->Garrison.Empty(); Site->Rebuild(); }
    Crystals=60; Wave=0; EnemiesLeft=0; Elapsed=0; SelectedSite=INDEX_NONE; SiegeBoss=nullptr;
    GateHealth->ResetHealth(100); Phase=ECrownPhase::PartySelection;
    SpawnDungeon();
    if(APlayerController* PC=UGameplayStatics::GetPlayerController(this,0)) { PC->Possess(Hero); PC->SetViewTarget(Camera); }
    bOverworld=false;
    Camera->GetCameraComponent()->ProjectionMode=ECameraProjectionMode::Perspective;
    DungeonYaw=90.f;
    DungeonPitch=DefaultDungeonPitch;
    DungeonArm=DungeonBoomLength;
    DungeonZoom=DungeonBoomLength;
    CameraPan=FVector::ZeroVector;
    BattleZoom=1.f;
    CameraLens=70.f;
    ShowPortrait(int32(PartyChoices[0]));
    UpdateArtDirection();
    if (auto* Controller=Cast<ACrownController>(Hero->GetController())) Controller->SyncDungeonInput(false);
    Notify(TEXT("Choose two companions. The commander makes a party of three.")); Cue(5);
}
void ACrownGameMode::Interact()
{
    if(Phase==ECrownPhase::Dungeon && Hero&&!bOverworld)
    {
        if(FVector::Dist2D(Hero->GetActorLocation(),Exit)<210) { if(bWerewolfCleared) EnterFortress(); else Notify(TEXT("Defeat the Pale Regent before returning to the sanctuary.")); }
        else Notify(TEXT("Find the northern portal in the third room. Press E nearby to return."));
    }
}
void ACrownGameMode::EnterFortress()
{
    if(Phase!=ECrownPhase::Dungeon||!bWerewolfCleared) return;
    for(ACrownDefender* D:DungeonParty) if(IsValid(D)&&!D->bDead)
    {
        D->bDungeonCompanion=false;
        if (D->CharacterMesh) D->CharacterMesh->SetVisibility(true);
        D->SetActorHiddenInGame(true); D->SetActorEnableCollision(false); D->SetActorTickEnabled(false);
        if(Recruits.IsValidIndex(D->RecruitID)) Recruits[D->RecruitID].Status=ERecruitStatus::Reserve;
    }
    // Enemies and unclaimed embers left behind in the crypt should never
    // silhouette against the edge of the elevated city view.
    for (ACrownMonster* M:Monsters)
        if (IsValid(M) && !M->bDefense) { M->SetActorHiddenInGame(true); M->SetActorTickEnabled(false); }
    for (ACrownPickup* P:Pickups)
        if (IsValid(P)) { P->SetActorHiddenInGame(true); P->SetActorTickEnabled(false); }
    Phase=ECrownPhase::Preparation;
    if(Hero) { if (Hero->CharacterMesh) Hero->CharacterMesh->SetVisibility(true); Hero->SetActorHiddenInGame(false); Hero->SetActorEnableCollision(true); Hero->SetActorTickEnabled(true); Hero->SetActorLocation(FVector(6000,0,65)); Hero->Health->ResetHealth(100); Hero->Stamina=100; }
    SetBattleCamera();
    UpdateArtDirection();
    SelectedSite=0;
    Notify(TEXT("Visit the city tavern [T] to recruit. Archers/mages use towers; fighters/tanks use ground posts.")); Cue(5);
}
FString ACrownGameMode::ClassName(ERecruitClass Class)
{
    switch(Class)
    {
    case ERecruitClass::Archer: return TEXT("Archer");
    case ERecruitClass::Mage: return TEXT("Mage");
    case ERecruitClass::Fighter: return TEXT("Fighter");
    case ERecruitClass::Tank: return TEXT("Tank");
    case ERecruitClass::Cannon: return TEXT("Cannon");
    }
    return TEXT("Unknown");
}
int32 ACrownGameMode::RecruitCost(ERecruitClass Class) const
{
    switch(Class)
    {
    case ERecruitClass::Archer: return ArcherCost;
    case ERecruitClass::Mage: return MageCost;
    case ERecruitClass::Fighter: return FighterCost;
    case ERecruitClass::Tank: return TankCost;
    case ERecruitClass::Cannon: return 75;
    }
    return MAX_int32;
}
int32 ACrownGameMode::ReserveCount(ERecruitClass Class) const
{
    int32 Count=0;
    for(const FCrownRecruit& R:Recruits) if(R.Class==Class&&R.Status==ERecruitStatus::Reserve) Count++;
    return Count;
}
int32 ACrownGameMode::LivingDeployed() const
{
    int32 Count=0;
    for(const FCrownRecruit& R:Recruits) if(R.Status==ERecruitStatus::Deployed) Count++;
    return Count;
}
void ACrownGameMode::ToggleTavern()
{
    if(Phase!=ECrownPhase::Preparation||bPaused||bOverworld) return;
    if(bTavernOpen) { ReturnFromTavern(); return; }
    CancelPlacement();
    bTavernOpen=true; TavernSelection=INDEX_NONE;
    UpdateArtDirection();
    // Frame four full figures in the left 70% and leave space for their dossier.
    Camera->GetCameraComponent()->ProjectionMode=ECameraProjectionMode::Perspective;
    Camera->GetCameraComponent()->FieldOfView=52.f;
    const FVector Aim=TavernRoom+FVector(-198,-60,104);
    const FVector Arm(0,-1210,186);
    Camera->SetActorLocationAndRotation(Aim+Arm,(-Arm).Rotation());
    Notify(TEXT("Click a character to inspect abilities, then recruit them with embers."));
}
bool ACrownGameMode::Recruit(ERecruitClass Class)
{
    if(Phase!=ECrownPhase::Preparation||bPaused||!bTavernOpen||uint8(Class)>3||TavernSelection!=int32(Class)) return false;
    const int32 Cost=RecruitCost(Class);
    if(Crystals<Cost) { Notify(TEXT("Not enough embers to recruit this character.")); return false; }
    // One archetype per class: names provide identity, never rarity or stat ranks.
    static const TCHAR* Names[4][4]={{TEXT("Lark"),TEXT("Ash"),TEXT("Briar"),TEXT("Finch")},{TEXT("Iona"),TEXT("Lyra"),TEXT("Orin"),TEXT("Vesper")},{TEXT("Rowan"),TEXT("Rook"),TEXT("Kestrel"),TEXT("Flint")},{TEXT("Bram"),TEXT("Alder"),TEXT("Stone"),TEXT("Tor")}};
    int32 Index=0; for(const FCrownRecruit& R:Recruits) if(R.Class==Class) Index++;
    FCrownRecruit R; R.ID=Recruits.Num(); R.Class=Class;
    R.Name=Names[int32(Class)][Index%4];
    if(Index>=4) R.Name+=FString::Printf(TEXT(" %d"),Index/4+1);
    Recruits.Add(R); Crystals-=Cost;
    Notify(R.Name+TEXT(" joined your reserve. Close the tavern and select a position to deploy.")); Cue(2); return true;
}
bool ACrownGameMode::DeployRecruit(ERecruitClass Class)
{
    if(Class==ERecruitClass::Fighter||Class==ERecruitClass::Tank) { BeginPlacement(Class); return false; }
    return DeployAt(Class,FVector::ZeroVector,Sites.IsValidIndex(SelectedSite)?Sites[SelectedSite]:nullptr);
}
void ACrownGameMode::RegisterDeath(ACrownDefender* D)
{
    if(!D||!Recruits.IsValidIndex(D->RecruitID)) return;
    FCrownRecruit& R=Recruits[D->RecruitID];
    if(R.Status==ERecruitStatus::Dead) return;
    R.Status=ERecruitStatus::Dead; Casualties++;
    LastCasualty=R.Name+TEXT(" / ")+ClassName(R.Class);
    Notify(R.Name+TEXT(" has fallen. Recruit a new ")+ClassName(R.Class)+TEXT(" at the tavern between waves.")); Cue(1);
}
ACrownDefender* ACrownGameMode::FindBlocker(ACrownMonster* M) const
{
    if(!M) return nullptr;
    if(ACrownDefender* Existing=M->EngagedDefender.Get())
        if(!Existing->bDead&&FVector::Dist2D(Existing->GetActorLocation(),M->GetActorLocation())<=155) return Existing;
    ACrownDefender* Best=nullptr; float Score=-MAX_flt;
    for(ACrownDefender* D:Defenders)
    {
        if(!IsValid(D)||D->bDead||D->bDungeonCompanion||D->IsHidden()||!D->IsMelee()) continue;
        const float Distance=FVector::Dist2D(D->GetActorLocation(),M->GetActorLocation());
        if(Distance>145) continue;
        int32 Blocked=0;
        for(ACrownMonster* Other:Monsters)
            if(IsValid(Other)&&Other!=M&&!Other->bResolved&&Other->EngagedDefender.Get()==D) Blocked++;
        if(Blocked>=D->BlockCapacity) continue;
        const float Candidate=(D->Class==ERecruitClass::Tank?1000.f:0.f)-Distance;
        if(Candidate>Score) { Best=D; Score=Candidate; }
    }
    return Best;
}
ACrownBuildSite* ACrownGameMode::FindSiegeTarget(const ACrownMonster* M) const
{
    if(!M) return nullptr;
    ACrownBuildSite* Best=nullptr; float Closest=M->bTough?425:310;
    for(ACrownBuildSite* S:Sites)
    {
        if(S->bGround||S->bCollapsed) continue;
        const float Distance=FVector::Dist2D(S->GetActorLocation(),M->GetActorLocation());
        if(Distance<Closest) { Closest=Distance; Best=S; }
    }
    return Best;
}
bool ACrownGameMode::UpgradeTower()
{
    if(Phase!=ECrownPhase::Preparation||bOverworld||bPaused||bTavernOpen||!Sites.IsValidIndex(SelectedSite)) return false;
    ACrownBuildSite* S=Sites[SelectedSite];
    if(S->bGround||S->bCollapsed||S->bUpgraded||!IsValid(S->Occupant)) { Notify(TEXT("Select an occupied tower without an upgrade.")); return false; }
    if(Crystals<UpgradeCost) { Notify(TEXT("You need 35 embers to reinforce this tower.")); return false; }
    Crystals-=UpgradeCost; S->Upgrade(); Notify(TEXT("Tower reinforced: +80 durability and +60% defender damage.")); Cue(2); return true;
}
void ACrownGameMode::StartWave()
{
    if(Phase!=ECrownPhase::Preparation || bOverworld || bPaused || bTavernOpen) return;
    CancelPlacement();
    Wave++; WaveSize=Wave==1?6:(Wave==2?9:13); SpawnedThisWave=0; EnemiesLeft=WaveSize;
    SpawnClock=.7f; Phase=ECrownPhase::Wave;
    if (Wave == 3) Notify(TEXT("Final assault. Scouts report a familiar spirit behind the enemy ranks."));
    else Notify(FString::Printf(TEXT("Wave %d incoming. Hold the gate!"),Wave));
    Cue(5);
}
void ACrownGameMode::ResolveMonster(ACrownMonster* M,bool bReachedGate)
{
    if(!IsValid(M)||M->bResolved) return;
    M->bResolved=true;
    if(M->bDefense && Phase==ECrownPhase::Wave)
    {
        EnemiesLeft=FMath::Max(0,EnemiesLeft-1);
        if(bReachedGate)
        {
            Cue(1);
            const float GateDamage = M->bBoss ? GateHealth->Maximum : (M->bTough ? 20.f : 10.f);
            if (GateHealth->Damage(GateDamage))
            {
                Finish(false);
                if (M->bBoss) Notify(TEXT("The Pale Regent shattered the gate."));
            }
        }
        else if (M->bBoss) Notify(TEXT("The Pale Regent is banished. Hold until the last raiders fall."));
    }
    M->Destroy();
}
void ACrownGameMode::Finish(bool bWin)
{
    if(bTavernOpen) ReturnFromTavern();
    if(Hero){Hero->DodgeTime=0;Hero->bCharging=false;Hero->Invulnerability=0;Hero->SetActorHiddenInGame(false);if(Hero->ChargeVisual)Hero->ChargeVisual->SetVisibility(false);}
    bTavernOpen=false; Phase=bWin?ECrownPhase::Victory:ECrownPhase::Defeat;
    Notify(bWin?TEXT("The frontier stands. You held the last sanctuary."):TEXT("The frontier has fallen. Regroup and try again.")); Cue(bWin?6:7);
}
void ACrownGameMode::Notify(const FString& Text) { Notice=Text; NoticeTime=4.5f; }
void ACrownGameMode::TogglePause()
{
    if(Phase==ECrownPhase::Menu || Phase==ECrownPhase::PartySelection || Phase==ECrownPhase::Victory || Phase==ECrownPhase::Defeat) return;
    CancelPlacement();
    bPaused=!bPaused; UGameplayStatics::SetGamePaused(this,bPaused);
    if (auto* Controller=Cast<ACrownController>(UGameplayStatics::GetPlayerController(this,0)))
        Controller->SyncDungeonInput(Phase==ECrownPhase::Dungeon&&!bPaused);
}
void ACrownGameMode::Tick(float Dt)
{
    Super::Tick(Dt);
    TickAmbience();
    UpdateArtDirection();
    if(bPaused) return;
    NoticeTime=FMath::Max(0.f,NoticeTime-Dt);
    if(Phase==ECrownPhase::Dungeon || Phase==ECrownPhase::Preparation || Phase==ECrownPhase::Wave) Elapsed+=Dt;
    if(Phase==ECrownPhase::Dungeon && Hero&&!bOverworld)
    {
        if(HeroTrail.IsEmpty()||FVector::Dist2D(HeroTrail.Last(),Hero->GetActorLocation())>45)
        { HeroTrail.Add(Hero->GetActorLocation()); if(HeroTrail.Num()>90) HeroTrail.RemoveAt(0); }
        UpdateDungeonCamera(Dt);
    }
    if(Phase==ECrownPhase::Wave)
    {
        SpawnClock-=Dt;
        if(SpawnClock<=0 && SpawnedThisWave<WaveSize)
        {
            const bool bFinalAssault = Wave == 3;
            const int32 RaidersRemaining = WaveSize - SpawnedThisWave - (bFinalAssault ? 1 : 0);
            if (RaidersRemaining == 0 && bFinalAssault)
            {
                FActorSpawnParameters Spawn;
                Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                SiegeBoss = GetWorld()->SpawnActor<ACrownMonster>(FVector(6000,2200,100), FRotator(0,180,0), Spawn);
                if (SiegeBoss)
                {
                    SiegeBoss->Initialize(true, true, true);
                    Monsters.Add(SiegeBoss);
                    RunActors.Add(SiegeBoss);
                    ++SpawnedThisWave;
                    Notify(TEXT("The Pale Regent returns. Banish it before it reaches the gate."));
                    Cue(7);
                }
            }
            else
            {
                const int32 Group = FMath::Min(bFinalAssault ? 4 : 3, RaidersRemaining);
                for (int32 I=0; I<Group; ++I)
                {
                    const bool bToughRaider = bFinalAssault && SpawnedThisWave%3 == 2;
                    const float X = 6000.f+(I-(Group-1)*.5f)*(Group==4?360.f:480.f);
                    ACrownMonster* Raider = GetWorld()->SpawnActor<ACrownMonster>(
                        FVector(X,2200+(SpawnedThisWave%2)*55,60), FRotator::ZeroRotator);
                    if (!Raider) continue;
                    Raider->Initialize(true,bToughRaider);
                    Monsters.Add(Raider);
                    RunActors.Add(Raider);
                    ++SpawnedThisWave;
                }
            }
            SpawnClock=3.8f;
        }
        if(SpawnedThisWave==WaveSize && EnemiesLeft==0)
        {
            if(Wave==3) Finish(true);
            else { Phase=ECrownPhase::Preparation; Crystals+=WaveReward; Notify(TEXT("Wave cleared! +30 embers. Prepare for the next assault.")); Cue(6); }
        }
    }
    ActiveSounds.RemoveAll([](const TObjectPtr<USoundWaveProcedural>& S){ return !S || S->GetAvailableAudioByteCount()==0; });
}
void ACrownGameMode::Cue(int32 Kind)
{
    if(!bAudio || IsRunningCommandlet() || FParse::Param(FCommandLine::Get(),TEXT("nosound"))) return;
    static const float Frequencies[]={135,62,530,170,82,220,330,47};
    const float Duration=Kind==6?.36f:.12f;
    const int32 Rate=22050, Count=FMath::RoundToInt(Rate*Duration);
    TArray<int16> Samples; Samples.SetNumUninitialized(Count);
    for(int32 I=0;I<Count;I++)
    {
        const float T=I/float(Rate), Envelope=FMath::Sin(PI*I/Count)*FMath::Exp(-T*7);
        Samples[I]=int16(FMath::Sin(2*PI*(Frequencies[FMath::Clamp(Kind,0,7)]*T+(Kind==2?900*T*T:0)))*Envelope*1900);
    }
    USoundWaveProcedural* Sound=NewObject<USoundWaveProcedural>(this);
    Sound->SetSampleRate(Rate); Sound->NumChannels=1; Sound->Duration=Duration;
    Sound->SoundGroup=SOUNDGROUP_Effects; Sound->bLooping=false;
    Sound->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Count*sizeof(int16));
    ActiveSounds.Add(Sound); UGameplayStatics::PlaySound2D(this,Sound,.5f);
}

void ACrownController::BeginPlay()
{
    Super::BeginPlay(); bShowMouseCursor=true; bAutoManageActiveCameraTarget=false;
    bShouldPerformFullTickWhenPaused=true;
    FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); SetInputMode(Mode);
    Display=CreateWidget<UCrownHUD>(this,UCrownHUD::StaticClass());
    Display->AddToViewport(); Display->SetVisibility(ESlateVisibility::HitTestInvisible);
    if(ACrownGameMode* G=Game(this)) if(G->Camera) SetViewTarget(G->Camera);
}
void ACrownController::SetupInputComponent()
{
    Super::SetupInputComponent();
    // Enhanced Input extends UInputComponent with action bindings.
    UEnhancedInputComponent* Input=Cast<UEnhancedInputComponent>(InputComponent);
    if(!Input) return;
    Mapping=NewObject<UInputMappingContext>(this);
    auto Bind=[&](FKey Key,void(ACrownController::*Callback)())
    {
        UInputAction* Action=NewObject<UInputAction>(this); Action->ValueType=EInputActionValueType::Boolean;
        Action->bTriggerWhenPaused=true; Actions.Add(Action); Mapping->MapKey(Action,Key);
        Input->BindAction(Action,ETriggerEvent::Started,this,Callback);
        if(Key==EKeys::LeftMouseButton) Input->BindAction(Action,ETriggerEvent::Completed,this,&ACrownController::ReleasePrimary);
        if(Key==EKeys::Q) Input->BindAction(Action,ETriggerEvent::Completed,this,&ACrownController::ReleaseSpell);
    };
    // Beacon controls are active in its inspection view.

    Bind(EKeys::K,&ACrownController::BeaconLight);
    Bind(EKeys::B,&ACrownController::BeaconSatellite);
    Bind(EKeys::LeftMouseButton,&ACrownController::Primary);
    Bind(EKeys::RightMouseButton,&ACrownController::DodgeOrCancel);
    Bind(EKeys::Q,&ACrownController::ChargeSpell); Bind(EKeys::F,&ACrownController::Heal);
    Bind(EKeys::E,&ACrownController::Interact);
    Bind(EKeys::One,&ACrownController::Rapid); Bind(EKeys::Two,&ACrownController::Heavy);
    Bind(EKeys::Five,&ACrownController::Cannon); Bind(EKeys::O,&ACrownController::Overworld);
    Bind(EKeys::Three,&ACrownController::Fighter); Bind(EKeys::Four,&ACrownController::Tank);
    Bind(EKeys::T,&ACrownController::Tavern); Bind(EKeys::Enter,&ACrownController::ConfirmRecruit);
    Bind(EKeys::U,&ACrownController::Upgrade); Bind(EKeys::SpaceBar,&ACrownController::NextWave);
    Bind(EKeys::Escape,&ACrownController::Pause); Bind(EKeys::R,&ACrownController::Restart);
    Bind(EKeys::M,&ACrownController::ToggleAudio); Bind(EKeys::Tab,&ACrownController::SelectNext);
    if(ULocalPlayer* LP=GetLocalPlayer()) if(auto* Sub=LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>()) Sub->AddMappingContext(Mapping,0);
}
void ACrownController::PlayerTick(float Dt)
{
    Super::PlayerTick(Dt);
    ACrownGameMode* G=Game(this);
    SyncDungeonInput(G&&G->Phase==ECrownPhase::Dungeon&&!G->bPaused);
    if(G&&G->bDragging) UpdatePlacement();
    // Held keys give the beacon a direction; releasing them sends zero.
    if(G&&G->Beacon) G->Beacon->SetRotationInput(G->bBeaconInspect?float(IsInputKeyDown(EKeys::L))-float(IsInputKeyDown(EKeys::J)):0.f);
    if(G&&!G->bPaused&&!G->bTavernOpen&&!G->bBeaconInspect&&!G->bOverworld&&(G->Phase==ECrownPhase::Preparation||G->Phase==ECrownPhase::Wave)) {
        G->CameraPan+=FVector(float(IsInputKeyDown(EKeys::Left))-float(IsInputKeyDown(EKeys::Right)),float(IsInputKeyDown(EKeys::Up))-float(IsInputKeyDown(EKeys::Down)),0)*Dt*650;
        G->CameraPan.X=FMath::Clamp(G->CameraPan.X,-700.f,700.f); G->CameraPan.Y=FMath::Clamp(G->CameraPan.Y,-550.f,550.f);
        if(WasInputKeyJustPressed(EKeys::MouseScrollUp)) G->BattleZoom=FMath::Clamp(G->BattleZoom-.1f,.65f,1.4f);
        if(WasInputKeyJustPressed(EKeys::MouseScrollDown)) G->BattleZoom=FMath::Clamp(G->BattleZoom+.1f,.65f,1.4f);
        G->SetBattleCamera();
    }
    if(!G||G->bOverworld||G->bTavernOpen||G->bPaused||(G->Phase!=ECrownPhase::Dungeon&&G->Phase!=ECrownPhase::Wave&&G->Phase!=ECrownPhase::Preparation)||!G->Hero) return;
    const float Right = float(IsInputKeyDown(EKeys::D)) - float(IsInputKeyDown(EKeys::A));
    const float Forward = float(IsInputKeyDown(EKeys::W)) - float(IsInputKeyDown(EKeys::S));
    FVector Move(-Right, Forward, 0.f);
    if (bDungeonInputCaptured)
    {
        if (WasInputKeyJustPressed(EKeys::MouseScrollUp))
            G->DungeonZoom=FMath::Max(650.f,G->DungeonZoom-90.f);
        if (WasInputKeyJustPressed(EKeys::MouseScrollDown))
            G->DungeonZoom=FMath::Min(1130.f,G->DungeonZoom+90.f);
        float MouseX, MouseY;
        GetInputMouseDelta(MouseX, MouseY);
        const float Turn = float(IsInputKeyDown(EKeys::Right)) - float(IsInputKeyDown(EKeys::Left));
        G->DungeonYaw = FRotator::NormalizeAxis(G->DungeonYaw + MouseX * .19f + Turn * 100.f * Dt);
        G->DungeonPitch = FMath::Clamp(G->DungeonPitch + MouseY * .16f, -56.f, -23.f);
        const FRotationMatrix Heading(FRotator(0.f, G->DungeonYaw, 0.f));
        Move = Heading.GetScaledAxis(EAxis::X) * Forward + Heading.GetScaledAxis(EAxis::Y) * Right;
    }
    G->Hero->Move(Move,Dt);
    if(IsInputKeyDown(EKeys::LeftMouseButton)&&(G->Phase==ECrownPhase::Dungeon||G->Phase==ECrownPhase::Wave)) AimAttack();
}
void ACrownController::Cannon() { if(auto* G=Game(this)) if(!G->bOverworld&&!G->bBeaconInspect) G->DeployRecruit(ERecruitClass::Cannon); }
void ACrownController::Overworld() { if(auto* G=Game(this)) G->ToggleOverworld(); }
void ACrownController::InspectBeacon() { if(auto* G=Game(this)) G->ToggleBeaconInspection(); }
void ACrownController::BeaconLight() { if(auto* G=Game(this)) if(G->bBeaconInspect) G->Beacon->ToggleLight(); }
void ACrownController::BeaconSatellite() { if(auto* G=Game(this)) if(G->bBeaconInspect) G->Beacon->ToggleSatellite(); }
void ACrownController::Primary()
{
    ACrownGameMode* G=Game(this); if(!G||G->bBeaconInspect||G->bOverworld) return;
    if (G->Phase==ECrownPhase::Dungeon&&!G->bPaused) { AimAttack(); return; }
    float X=0,Y=0; if(!GetMousePosition(X,Y)) return;
    if(Display && Display->HandleClick(FVector2D(X,Y))) return;
    if(G->bPaused) return;
    if(G->bTavernOpen)
    {
        int32 Width,Height; GetViewportSize(Width,Height);
        float BestDistance=90.f*Width/1440.f; int32 Best=INDEX_NONE;
        for(int32 I=0;I<G->TavernVisitors.Num();I++)
        {
            FVector2D At;
            if (!ProjectWorldLocationToScreen(G->TavernVisitors[I],At)) continue;
            // Use a full-height hit region, including the head and feet.
            const float D=FVector2D(At.X-X,(At.Y-Y)*.51f).Size();
            if(D<BestDistance) { BestDistance=D; Best=I; }
        }
        if(Best>=0) G->SelectTavernVisitor(Best);
        return;
    }
    if(G->Phase==ECrownPhase::Wave && G->Hero)
    {
        FVector Origin,Ray;
        if(DeprojectMousePositionToWorld(Origin,Ray)&&FMath::Abs(Ray.Z)>.001f)
        {
            const float T=(G->Hero->GetActorLocation().Z-Origin.Z)/Ray.Z;
            if(T>0) { const FVector Aim=(Origin+Ray*T-G->Hero->GetActorLocation()).GetSafeNormal2D(); if(!Aim.IsNearlyZero()) G->Hero->Facing=Aim; }
        }
        G->Hero->Attack();
    }
    if(G->Phase==ECrownPhase::Preparation)
    {
        FVector2D Tavern; ProjectWorldLocationToScreen(G->TavernLocation+FVector(0,0,180),Tavern);
        int32 Width,Height; GetViewportSize(Width,Height);
        const float ClickRadius=70.f*Width/1440.f;
        if(FVector2D::Distance(Tavern,FVector2D(X,Y))<ClickRadius) { G->ToggleTavern(); return; }
        for(ACrownDefender* D:G->Defenders) if(IsValid(D)&&!D->bDead&&!D->IsHidden()) {
            FVector2D Screen; ProjectWorldLocationToScreen(D->GetActorLocation()+FVector(0,0,30),Screen);
            if(FVector2D::Distance(Screen,FVector2D(X,Y))<30.f*Width/1440.f) { G->BeginPlacement(D->Class,D); UpdatePlacement(); return; }
        }
        FVector Origin,Ray; if(DeprojectMousePositionToWorld(Origin,Ray)&&FMath::Abs(Ray.Z)>.001f) {
            FVector Point=Origin+Ray*((23-Origin.Z)/Ray.Z);
            for(ACrownBuildSite* Site:G->Sites) {
                FVector2D Screen; ProjectWorldLocationToScreen(Site->GetActorLocation()+FVector(0,0,250),Screen);
                const FVector2D Delta=Screen-FVector2D(X,Y);
                if(FMath::Abs(Delta.X)<(Site->SiteIndex==0?110:190)*Width/1440.f&&FMath::Abs(Delta.Y)<90*Width/1440.f) { G->SelectedSite=Site->SiteIndex; return; }
            }
            if(G->DragClass==ERecruitClass::Fighter||G->DragClass==ERecruitClass::Tank) { G->BeginPlacement(G->DragClass); UpdatePlacement(); }
        }
    }
}
void ACrownController::Interact() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) if(!G->bPaused) G->Interact(); }
void ACrownController::Rapid() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) { if(G->Phase==ECrownPhase::PartySelection) G->ChoosePartyClass(ERecruitClass::Archer); else if(G->bTavernOpen) G->SelectTavernVisitor(0); else G->DeployRecruit(ERecruitClass::Archer); } }
void ACrownController::Heavy() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) { if(G->Phase==ECrownPhase::PartySelection) G->ChoosePartyClass(ERecruitClass::Mage); else if(G->bTavernOpen) G->SelectTavernVisitor(1); else G->DeployRecruit(ERecruitClass::Mage); } }
void ACrownController::Fighter() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) { if(G->Phase==ECrownPhase::PartySelection) G->ChoosePartyClass(ERecruitClass::Fighter); else if(G->bTavernOpen) G->SelectTavernVisitor(2); else G->DeployRecruit(ERecruitClass::Fighter); } }
void ACrownController::Tank() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) { if(G->Phase==ECrownPhase::PartySelection) G->ChoosePartyClass(ERecruitClass::Tank); else if(G->bTavernOpen) G->SelectTavernVisitor(3); else G->DeployRecruit(ERecruitClass::Tank); } }
void ACrownController::Tavern() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) G->ToggleTavern(); }
void ACrownController::ConfirmRecruit() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) if(G->bTavernOpen&&G->TavernSelection>=0) G->Recruit(ERecruitClass(G->TavernSelection)); }
void ACrownController::Upgrade() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) G->UpgradeTower(); }
void ACrownController::NextWave() { if(auto* G=Game(this)) if((G->Phase==ECrownPhase::Dungeon||G->Phase==ECrownPhase::Wave)&&G->Hero) { G->Hero->Dodge(); return; } if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) { if(G->Phase==ECrownPhase::Menu) G->StartRun(); else if(G->Phase==ECrownPhase::PartySelection) G->LaunchExpedition(); else G->StartWave(); } }
void ACrownController::Pause() { if(auto* G=Game(this)) if(G->bDragging) { G->CancelPlacement(); return; } if(auto* State=Game(this)) if(State->bBeaconInspect) { State->ToggleBeaconInspection(); return; } if(auto* G=Game(this)) { if(G->bOverworld) G->ToggleOverworld(); else if(G->bTavernOpen) G->ToggleTavern(); else G->TogglePause(); } }
void ACrownController::Restart() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) if(G->Phase==ECrownPhase::Victory||G->Phase==ECrownPhase::Defeat||G->bPaused) G->StartRun(); }
void ACrownController::ToggleAudio() { if(auto* G=Game(this)) { G->bAudio=!G->bAudio; G->Notify(G->bAudio?TEXT("Sound enabled"):TEXT("Sound muted")); } }
void ACrownController::SelectNext() { if(auto* State=Game(this)) if(State->bBeaconInspect) return; if(auto* G=Game(this)) { if(G->Phase==ECrownPhase::PartySelection) { G->SelectedPartySlot=(G->SelectedPartySlot+1)%2; G->ShowPortrait(int32(G->PartyChoices[G->SelectedPartySlot])); return; } if(G->Phase==ECrownPhase::Preparation&&!G->bPaused&&!G->bTavernOpen) G->SelectedSite=(G->SelectedSite+1)%G->Sites.Num(); } }

void ACrownGameMode::ChoosePartyClass(ERecruitClass Class)
{
    if(Phase!=ECrownPhase::PartySelection||uint8(Class)>3||PartyChoices.Num()!=2) return;
    ShowPortrait(int32(Class));
    PartyChoices[SelectedPartySlot]=Class; SelectedPartySlot=(SelectedPartySlot+1)%2;
}
void ACrownGameMode::LaunchExpedition()
{
    if(Phase!=ECrownPhase::PartySelection||PartyChoices.Num()!=2) return;
    for(ERecruitClass C:PartyChoices) if(uint8(C)>3) return;
    static const TCHAR* Names[]={TEXT("Lark"),TEXT("Iona"),TEXT("Rowan"),TEXT("Bram")};
    HeroTrail.Add(Hero->GetActorLocation());
    for(int32 I=0;I<2;I++)
    {
        FCrownRecruit R; R.ID=Recruits.Num(); R.Class=PartyChoices[I]; R.Status=ERecruitStatus::Expedition;
        R.Name=Names[int32(R.Class)]; if(I==1&&PartyChoices[0]==PartyChoices[1]) R.Name+=TEXT(" II"); Recruits.Add(R);
        const float Z=R.Class==ERecruitClass::Tank?109.f:96.f;
        const FVector Position=Hero->GetActorLocation()+FVector(I==0?-153:153,95,Z-Hero->GetActorLocation().Z);
        ACrownDefender* D=GetWorld()->SpawnActor<ACrownDefender>(Position,FRotator::ZeroRotator);
        D->Initialize(R.Class,R.ID,nullptr); D->bDungeonCompanion=true; D->PartySlot=I;
        if (D->CharacterMesh)
            D->CharacterMesh->AddLocalOffset(FVector(0.f,0.f,-8.f));
        DungeonParty.Add(D); Defenders.Add(D); RunActors.Add(D);
    }
    Phase=ECrownPhase::Dungeon;
    UpdateArtDirection();
    UpdateDungeonCamera(0.f);
    if (auto* Controller=Cast<ACrownController>(Hero->GetController())) Controller->SyncDungeonInput(true);
    Notify(TEXT("Party of three assembled. Hollowbound guard the ruins; defeat the Pale Regent to unlock the exit."));
}
bool ACrownGameMode::IsDungeonMemberAlive(const AActor* Member) const
{
    if(!IsValid(Member)) return false;
    if(Member==Hero) return Hero&&Hero->Health->Current>0;
    if(const ACrownDefender* D=Cast<ACrownDefender>(Member)) return D->bDungeonCompanion&&!D->bDead&&D->Health->Current>0;
    return false;
}
AActor* ACrownGameMode::FindDungeonTarget(const ACrownMonster* M) const
{
    if(!M) return nullptr;
    AActor* Best=nullptr; float BestScore=-MAX_flt;
    auto Consider=[&](AActor* Member)
    {
        if(!IsDungeonMemberAlive(Member)) return;
        const float Distance=FVector::Dist2D(M->GetActorLocation(),Member->GetActorLocation());
        if(Distance>M->DetectionRange) return;
        const ACrownDefender* D=Cast<ACrownDefender>(Member);
        const float Score=(D&&D->Class==ERecruitClass::Tank&&Distance<230?400.f:0.f)-Distance;
        if(Score>BestScore) { Best=Member; BestScore=Score; }
    };
    Consider(Hero); for(ACrownDefender* D:DungeonParty) Consider(D); return Best;
}
void ACrownGameMode::DamageDungeonMember(AActor* Member,float Amount)
{
    if(Phase!=ECrownPhase::Dungeon||!IsDungeonMemberAlive(Member)) return;
    if(Member==Hero) Hero->Hurt(Amount);
    else if(ACrownDefender* D=Cast<ACrownDefender>(Member)) D->Hit(Amount);
}
void ACrownDefender::TickDungeon(float Dt)
{
    ACrownGameMode* G=Game(this); if(!G||!G->Hero||bDead) return;
    Cooldown=FMath::Max(0.f,Cooldown-Dt);
    ACrownMonster* Target=nullptr; float Closest=MAX_flt;
    const FVector Leader=G->Hero->GetActorLocation();
    for(ACrownMonster* M:G->Monsters)
    {
        if(!IsValid(M)||M->bResolved||M->bDefense) continue;
        if(FVector::Dist2D(Leader,M->GetActorLocation())>(IsMelee()?430.f:680.f)) continue;
        const float Distance=FVector::Dist2D(GetActorLocation(),M->GetActorLocation());
        FHitResult Sight; FCollisionQueryParams Query; Query.AddIgnoredActor(this); Query.AddIgnoredActor(M);
        if(GetWorld()->LineTraceSingleByObjectType(Sight,GetActorLocation()+FVector(0,0,15),M->GetActorLocation()+FVector(0,0,15),FCollisionObjectQueryParams(ECC_WorldStatic),Query)) continue;
        if(Distance<Closest) { Closest=Distance; Target=M; }
    }
    FVector Desired=Leader;
    if(!G->HeroTrail.IsEmpty())
        Desired=G->HeroTrail[FMath::Max(0,G->HeroTrail.Num()-3)];
    FVector TrailDirection=(Leader-Desired).GetSafeNormal2D();
    if(TrailDirection.IsNearlyZero()) TrailDirection=G->Hero->Facing.GetSafeNormal2D();
    const FVector Right=FVector::CrossProduct(FVector::UpVector,TrailDirection);
    const FVector Formation=Desired+Right*(PartySlot==0?144.f:-144.f);
    // Keep the wide formation from steering a follower into the jamb of a doorway.
    const bool NearDoor=FMath::Abs(Formation.Y-550.f)<170.f||FMath::Abs(Formation.Y-1650.f)<170.f;
    Desired.X=FMath::Clamp(Formation.X,NearDoor?-122.f:-565.f,NearDoor?122.f:565.f);
    Desired.Y=FMath::Clamp(Formation.Y,-660.f,2640.f);
    Desired.Z=GetActorLocation().Z;
    if(Target&&IsMelee()) { Desired=Target->GetActorLocation(); Desired.Z=GetActorLocation().Z; }
    const bool CanAttack=Target&&Closest<=(IsMelee()?125.f:Range);
    if(!Target||!IsMelee()||!CanAttack)
    {
        const int32 MyRoom=FMath::Clamp(FMath::FloorToInt((GetActorLocation().Y+550)/1100),0,2);
        const int32 GoalRoom=FMath::Clamp(FMath::FloorToInt((Desired.Y+550)/1100),0,2);
        if(MyRoom!=GoalRoom) Desired=FVector(0,MyRoom<GoalRoom?MyRoom*1100+650:MyRoom*1100-650,Desired.Z);
        FVector Delta=Desired-GetActorLocation(); Delta.Z=0;
        if(Delta.Size()>50)
        {
            if(!CanAttack)
                SetActorRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(-Delta.X,Delta.Y)),0));
            const FVector Step=Delta.GetSafeNormal()*FMath::Min(390*Dt,Delta.Size()-40);
            FHitResult HitResult; AddActorWorldOffset(Step,true,&HitResult);
            if(HitResult.bBlockingHit) AddActorWorldOffset(FVector::VectorPlaneProject(Step,HitResult.Normal)*(1-HitResult.Time),true);
        }
        if(FVector::Dist2D(GetActorLocation(),Leader)>950) SetActorLocation(Desired,false);
    }
    if(!CanAttack||Cooldown>0) return;
    Cooldown=Interval;
    FVector Direction=Target->GetActorLocation()-GetActorLocation(); Direction.Z=0;
    SetActorRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(-Direction.X,Direction.Y)),0));
    const FVector Impact=Target->GetActorLocation();
    Beam(GetWorld(),GetActorLocation()+FVector(0,0,25),Impact,Class==ERecruitClass::Mage?0xC9ACFF:0xA1F1BC,Class==ERecruitClass::Mage?11:5);
    if(Class==ERecruitClass::Mage)
    {
        for(ACrownMonster* M:G->Monsters) if(IsValid(M)&&!M->bDefense&&!M->bResolved&&FVector::Dist2D(M->GetActorLocation(),Impact)<135) M->Hit(Damage);
    }
    else Target->Hit(Damage);
    if(Weapon&&IsMelee()) Weapon->SetRelativeRotation(FRotator(0,45,0));
}

namespace Crown
{
UTexture2D* CharacterSprite(ERecruitClass Class)
{
    TArray<FColor> Pixels; Pixels.Init(FColor(0,0,0,0),32*48);
    auto Rect=[&](int32 X,int32 Y,int32 W,int32 H,uint32 Hex)
    {
        const FColor C((Hex>>16)&255,(Hex>>8)&255,Hex&255,255);
        for(int32 J=FMath::Max(0,Y);J<FMath::Min(48,Y+H);J++) for(int32 I=FMath::Max(0,X);I<FMath::Min(32,X+W);I++) Pixels[J*32+I]=C;
    };
    const uint32 Cloth=Class==ERecruitClass::Archer?0x52A97D:Class==ERecruitClass::Mage?0xAA79DB:Class==ERecruitClass::Fighter?0xDDAA62:0x659BC8;
    Rect(8,16,17,20,0x253044); Rect(10,17,13,18,Cloth);
    Rect(10,5,12,12,0x253044); Rect(12,7,8,9,0xE7BE99);
    Rect(13,10,2,2,0x233044); Rect(18,10,2,2,0x233044);
    Rect(11,34,4,9,0x394354); Rect(18,34,4,9,0x394354);
    Rect(9,42,7,3,0x1F2939); Rect(18,42,7,3,0x1F2939);
    Rect(6,19,4,13,Cloth); Rect(24,19,4,13,Cloth);
    Rect(6,30,4,4,0xE7BE99); Rect(24,30,4,4,0xE7BE99);
    if(Class==ERecruitClass::Archer)
    {
        Rect(9,5,14,4,0x32644D); Rect(7,9,17,2,0x32644D);
        Rect(28,17,2,19,0xB99158); Rect(26,15,2,5,0xB99158); Rect(26,33,2,5,0xB99158);
        Rect(25,18,1,17,0xE3D5B2); Rect(21,26,11,1,0xDDEAD7);
    }
    else if(Class==ERecruitClass::Mage)
    {
        for(int32 J=0;J<9;J++) Rect(16-J/2,J,2+J,1,Cloth);
        Rect(8,8,18,3,0x73549B); Rect(9,32,17,10,Cloth);
        Rect(28,13,2,31,0xB89167); Rect(26,9,6,7,0x87DEEC); Rect(28,8,2,2,0xD7FFFF);
        Rect(15,23,3,5,0xE6CF91); Rect(15,34,2,3,0xDBC5F2);
    }
    else
    {
        Rect(10,5,13,4,0xA9B9C6); Rect(10,18,14,11,0x9EABB5);
        Rect(15,18,3,13,Cloth); Rect(25,14,3,18,0xDFEDF1); Rect(23,31,7,2,0xE6BB69);
        if(Class==ERecruitClass::Tank)
        {
            Rect(7,16,20,16,Cloth); Rect(2,23,11,15,0x263C56); Rect(3,24,9,12,0x8AAED0);
            Rect(7,25,2,10,0xF0D58E); Rect(4,28,7,2,0xF0D58E);
        }
    }
    UTexture2D* Texture=UTexture2D::CreateTransient(32,48,PF_B8G8R8A8);
    Texture->Filter=TF_Nearest; Texture->SRGB=true; Texture->NeverStream=true;
    void* Data=Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
    FMemory::Memcpy(Data,Pixels.GetData(),Pixels.Num()*sizeof(FColor));
    Texture->GetPlatformData()->Mips[0].BulkData.Unlock(); Texture->UpdateResource(); return Texture;
}
}
void ACrownGameMode::BuildTavernRoom()
{
    AActor* Room=Actor(GetWorld(),TavernRoom);
    TavernSet.Add(Room);
    Room->Tags.Add(TEXT("CrownBatch"));
    Shape(Room,TEXT("Cube"),FVector(0,0,-92),FVector(2870,2350,42),0x17161A);
    for (int32 X=-2; X<=2; ++X)
        for (int32 Y=-2; Y<=1; ++Y)
            MedievalMesh(Room,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Floor"),
                FVector(X*319,Y*344,0),FVector(319,344,1));
    for (int32 X=-4; X<=4; ++X)
        MedievalMesh(Room,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Wall"),
            FVector(X*317,520,0),FVector(319,65,556));
    for (float X : {-780.f,780.f})
        for (int32 I=0; I<4; ++I)
            Kit(Room,TEXT("wall_half"),FVector(X,-385+I*259,0),FVector(261,89,137),FRotator(0,90,0));
    for(float X:{-700.f,700.f}) {
        MedievalMesh(Room,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Pillar"),
            FVector(X,465,0),FVector(116,116,385));
        Kit(Room,TEXT("torch_lit"),FVector(X,400,180),FVector(0,0,120));
        WorldLight(Room,FVector(X,350,270),FLinearColor(1,.58f,.25f),36500,650,false);
        for (int32 I=0;I<3;++I)
            MedievalMesh(Room,TEXT("Props"),TEXT("SM_Pot_C_Complete"),
                FVector(X*.78f+I*32,346,115),FVector(0,0,42+I*7));
    }
    MedievalMesh(Room,TEXT("Architecture/Dungeon"),TEXT("SM_DoorWay"),
        FVector(0,461,0),FVector(105,321,403),FRotator(0,90,0));
    MedievalMesh(Room,TEXT("Architecture/Dungeon"),TEXT("SM_Fire_Pit"),
        FVector(0,384,0),FVector(170,163,55));
    WorldEmitter(Room,TEXT("/Game/MedievalDungeon/Particles/P_Pit_Fire.P_Pit_Fire"),
        FVector(0,384,44),.78f);
    WorldLight(Room,FVector(0,357,126),FLinearColor(1,.51f,.21f),13000,397);
    for(float X:{-300.f,300.f}) {
        MedievalMesh(Room,TEXT("Props"),TEXT("SM_Table"),FVector(X,345,0),FVector(380,160,115));
        MedievalMesh(Room,TEXT("Props"),TEXT("SM_Pot_A_Complete"),FVector(X+90,345,115),FVector(43,43,48));
        Kit(Room,TEXT("banner_patternA_red"),FVector(X,467,140),FVector(124,22,176));
    }
    for(float X:{-595.f,595.f})
    {
        MedievalMesh(Room,TEXT("Props"),TEXT("SM_Table"),FVector(X,-310,0),FVector(300,196,114));
        MedievalMesh(Room,TEXT("Props"),TEXT("SM_Pot_B_Complete"),FVector(X-55,-310,115),FVector(0,0,51));
        MedievalMesh(Room,TEXT("Props"),TEXT("SM_CandleStick_Iron"),FVector(X+43,-338,115),FVector(0,0,44));
        WorldEmitter(Room,TEXT("/Game/MedievalDungeon/Particles/PS_CandleFlame.PS_CandleFlame"),FVector(X+43,-338,158),1.f);
        WorldLight(Room,FVector(X,-300,190),FLinearColor(1,.65f,.32f),3800,350);
    }
    for(float X:{-551.f,-179.f,179.f,551.f})
    {
        MedievalMesh(Room,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Pillar"),FVector(X,399,0),FVector(114,113,510));
        MedievalMesh(Room,TEXT("Architecture/Crypt"),TEXT("SM_Crypt_Ceiling_Arch_A"),FVector(X-186,378,262),
            FVector(95,378,144),FRotator(0,90,0));
        MedievalMesh(Room,TEXT("Props"),TEXT("SM_Decor_Chains_A"),FVector(X-186,316,233),FVector(371,13,155));
        MedievalMesh(Room,TEXT("Props"),TEXT("SM_Candle_Holder"),FVector(X,237,0),FVector(0,0,171));
        WorldEmitter(Room,TEXT("/Game/MedievalDungeon/Particles/P_Torch_Fire.P_Torch_Fire"),FVector(X,237,166),.53f);
        WorldLight(Room,FVector(X,174,189),FLinearColor(1,.41,.09),9900,360);
    }
    WorldLight(Room,FVector(-130,-287,342),FLinearColor(1,.77,.52),24200,877,true);
    WorldLight(Room,FVector(120,128,226),FLinearColor(.28,.56,.85),16400,519);
    WorldLight(Room,FVector(-365,111,265),FLinearColor(.22,.48,.80),12200,448);
    TavernVisitors.Empty();ClassSprites.Empty();TavernMarkers.Empty();
    for(int32 I=0;I<4;I++) {
        ClassSprites.Add(CharacterSprite(ERecruitClass(I)));
        const FVector P=TavernRoom+FVector(247-I*179,-60,115);TavernVisitors.Add(P);
        AActor* Visitor=Actor(GetWorld(),P);Visitor->SetActorRotation(FRotator(0,I==0?162:180,0));
        Visitor->Tags.Add(TEXT("CrownOffFrontier"));
        TavernSet.Add(Visitor);
        auto* Mesh=RecruitModel(Visitor,ERecruitClass(I),I==1?266:(I==0?233:239),-114);
        if (auto* Fab=Cast<UCrownFabMesh>(Mesh)) Fab->PlayClip(I==0?TEXT("Tavern"):TEXT("Portrait"));
        else if (Mesh) Animate(Mesh,TEXT("Idle_Weapon"));
        auto* Marker=GroundRing(*Visitor,76,3,3,FLinearColor(1,.54,.18),1.75f);
        Marker->SetVisibility(false);
        TavernMarkers.Add(Marker);
    }
}

void ACrownGameMode::SelectTavernVisitor(int32 Index)
{
    if(!bTavernOpen||Phase!=ECrownPhase::Preparation||Index<0||Index>3) return;
    TavernSelection=Index;
    for(int32 I=0;I<TavernMarkers.Num();I++) TavernMarkers[I]->SetVisibility(I==Index);
}
void ACrownGameMode::ReturnFromTavern()
{
    bTavernOpen=false; TavernSelection=INDEX_NONE;
    for(UStaticMeshComponent* M:TavernMarkers) M->SetVisibility(false);
    SetBattleCamera();
    UpdateArtDirection();
}
