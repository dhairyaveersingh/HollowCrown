#include "CrownGame.h"
#include "CrownCombatTrails.h"
#include "CrownArt.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
namespace Crown {
UStaticMeshComponent* Shape(AActor*,const TCHAR*,FVector,FVector,uint32,bool=false,FRotator=FRotator::ZeroRotator);
void Emission(UStaticMeshComponent* Part,FLinearColor Color,float Power)
{
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Kit/M_Ember.M_Ember"))) {
        auto* M=UMaterialInstanceDynamic::Create(Base,Part); M->SetVectorParameterValue(TEXT("Tint"),Color);M->SetScalarParameterValue(TEXT("Glow"),Power);Part->SetMaterial(0,M);
    }
}
void Halo(UWorld* W,FVector P,float Radius,uint32 C)
{
    const ETone Tone = C==0xADDEAF ? ETone::Gold : ETone::Tide;
    TraceFX(W,{EStroke::Wave,Tone,P,FVector::ZeroVector,Radius,.42f});
    TraceFX(W,{EStroke::Sparks,Tone,P,FVector::ZeroVector,Radius*.8f,.47f});
}
}
using namespace Crown;
static ACrownGameMode* GM(UObject* O) { return Cast<ACrownGameMode>(UGameplayStatics::GetGameMode(O)); }
void ACrownHero::Dodge()
{
    auto* G=GM(this); if(!G||G->bPaused||(G->Phase!=ECrownPhase::Dungeon&&G->Phase!=ECrownPhase::Wave)||DodgeCooldown>0||Stamina<28) return;
    if(bCharging) { bCharging=false; SpellCharge=0; if(ChargeVisual) ChargeVisual->SetVisibility(false); }
    Stamina-=28; DodgeCooldown=.6f; DodgeTime=.22f; Invulnerability=.32f; DashDirection=!MoveIntent.IsNearlyZero()?MoveIntent:Facing.IsNearlyZero()?FVector(0,1,0):Facing.GetSafeNormal2D();
    TraceFX(GetWorld(),{EStroke::Wake,ETone::Tide,GetActorLocation(),DashDirection,0,.255f});
    G->Cue(3);
}
void ACrownHero::BeginCharge()
{
    auto* G=GM(this); if(!G||G->bPaused||(G->Phase!=ECrownPhase::Dungeon&&G->Phase!=ECrownPhase::Wave)||NovaCooldown>0||DodgeTime>0||Stamina<45||bCharging) return;
    bCharging=true; SpellCharge=0;
    if(!ChargeVisual) { ChargeVisual=Shape(this,TEXT("Sphere"),FVector(0,0,85),FVector(22,22,22),0x8AD4EB); Emission(ChargeVisual,FLinearColor(.12f,.55f,.75f),6); }
    ChargeVisual->SetCastShadow(false);
    ChargeVisual->SetVisibility(true);
    TraceFX(GetWorld(),{EStroke::Charge,ETone::Tide,GetActorLocation(),FVector::ZeroVector,122.f,1.2f});
}
void ACrownHero::ReleaseCharge()
{
    if(!bCharging) return;
    auto* G=GM(this); bCharging=false; if(ChargeVisual) ChargeVisual->SetVisibility(false);
    if(!G||G->bPaused||(G->Phase!=ECrownPhase::Dungeon&&G->Phase!=ECrownPhase::Wave)||Stamina<45) { SpellCharge=0; return; }
    const float Charge=FMath::Clamp(SpellCharge/1.2f,0.f,1.f),Radius=210+Charge*160,Damage=32+Charge*40;
    SpellCharge=0; Stamina-=45;NovaCooldown=5.5f;
    Halo(GetWorld(),GetActorLocation()-FVector(0,0,40),Radius,0x89D9F3);
    TraceFX(GetWorld(),{EStroke::Wave,ETone::Gold,GetActorLocation(),FVector::ZeroVector,Radius*.64f,.28f});
    for(ACrownMonster* M:G->Monsters) if(IsValid(M)&&!M->bResolved&&M->bDefense==(G->Phase==ECrownPhase::Wave)&&FVector::Dist2D(GetActorLocation(),M->GetActorLocation())<Radius) {
        FHitResult H; FCollisionQueryParams Q;Q.AddIgnoredActor(this);Q.AddIgnoredActor(M);
        if(GetWorld()->LineTraceSingleByObjectType(H,GetActorLocation(),M->GetActorLocation(),FCollisionObjectQueryParams(ECC_WorldStatic),Q)) continue;
        M->Hit(Damage); if(IsValid(M)&&!M->bResolved) M->Stunned=M->bBoss?.25f:1.1f;
    }
    G->Cue(4); G->Notify(Charge>.8f?TEXT("CINDER NOVA / Fully charged. The Hollowbound stagger."):TEXT("CINDER NOVA / Quick release."));
}
void ACrownController::DodgeOrCancel() { if(auto* G=GM(this)) { if(G->Hero&&(G->Phase==ECrownPhase::Dungeon||G->Phase==ECrownPhase::Wave)) G->Hero->Dodge();else G->CancelPlacement(); } }
void ACrownController::ChargeSpell() { if(auto* G=GM(this)) if(G->Hero) G->Hero->BeginCharge(); }
void ACrownController::ReleaseSpell() { if(auto* G=GM(this)) if(G->Hero) G->Hero->ReleaseCharge(); }
void ACrownController::Heal() { if(auto* G=GM(this)) if(G->Hero) G->Hero->HealParty(); }
void ACrownController::AimAttack()
{
    auto* G=GM(this); if(!G||!G->Hero||G->bPaused||G->bTavernOpen||G->bOverworld||G->bDragging) return;
    if (G->Phase==ECrownPhase::Dungeon)
    {
        const FVector ViewForward = FRotator(0.f, G->DungeonYaw, 0.f).Vector();
        G->Hero->Facing = ViewForward;
        float Best = 0.62f;
        const FVector Origin = G->Hero->GetActorLocation();
        for (const ACrownMonster* Enemy : G->Monsters)
        {
            if (!IsValid(Enemy) || Enemy->bDefense || Enemy->bResolved) continue;
            const FVector Delta = Enemy->GetActorLocation() - Origin;
            const float Distance = Delta.Size2D();
            if (Distance > G->Hero->AttackRange + 20.f) continue;
            const FVector Aim = Delta.GetSafeNormal2D();
            const float Score = FVector::DotProduct(Aim, ViewForward) - Distance * .001f;
            if (Score <= Best) continue;
            FHitResult Hit;
            FCollisionQueryParams Query;
            Query.AddIgnoredActor(G->Hero);
            Query.AddIgnoredActor(Enemy);
            if (GetWorld()->LineTraceSingleByObjectType(Hit, Origin, Enemy->GetActorLocation(),
                FCollisionObjectQueryParams(ECC_WorldStatic), Query)) continue;
            Best = Score;
            G->Hero->Facing = Aim;
        }
        G->Hero->Attack();
        return;
    }
    float X,Y; int32 W,H;GetViewportSize(W,H);if(!GetMousePosition(X,Y)||Y<95.f*W/1440.f||Y>H-126.f*W/1440.f)return;
    FVector O,R; if(DeprojectMousePositionToWorld(O,R)&&FMath::Abs(R.Z)>.001f) {
        FVector Aim=(O+R*((G->Hero->GetActorLocation().Z-O.Z)/R.Z)-G->Hero->GetActorLocation()).GetSafeNormal2D();
        if(!Aim.IsNearlyZero()) G->Hero->Facing=Aim;
    }
    G->Hero->Attack();
}
ACrownSpellBolt::ACrownSpellBolt()
{
    PrimaryActorTick.bCanEverTick=true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
void ACrownSpellBolt::Initialize(FVector Aim,AActor* Source)
{
    Caster=Source; Direction=(Aim-GetActorLocation()).GetSafeNormal2D();
    const FLinearColor Fire(1.f,.09f,.025f);
    auto* Orb=Shape(this,TEXT("Sphere"),FVector::ZeroVector,FVector(22,22,22),0xF45726);
    Orb->SetCastShadow(false);
    Emission(Orb,Fire,9);
    WorldLight(this,FVector::ZeroVector,Fire,7300,238);
    SetLifeSpan(4);
}
void ACrownSpellBolt::Tick(float Dt)
{
    auto* G=GM(this);if(!G||G->bPaused||G->Phase!=ECrownPhase::Dungeon)return;
    Age+=Dt; FVector A=GetActorLocation(),B=A+Direction*620*Dt;
    FHitResult Wall;FCollisionQueryParams Q;Q.AddIgnoredActor(this);if(Caster.IsValid())Q.AddIgnoredActor(Caster.Get());
    if(GetWorld()->LineTraceSingleByObjectType(Wall,A,B,FCollisionObjectQueryParams(ECC_WorldStatic),Q)) { Destroy();return; }
    SetActorLocation(B);
    if (FMath::FloorToInt(Age*28.f)!=FMath::FloorToInt((Age-Dt)*28.f))
        TraceFX(GetWorld(),{EStroke::Bolt,ETone::Blood,B,-Direction*78.f,7.f,.13f});
    auto Hit=[&](AActor* Member) {
        if(!G->IsDungeonMemberAlive(Member))return false;
        if(FVector::Dist2D(B,Member->GetActorLocation())<50) { G->DamageDungeonMember(Member,16);TraceFX(GetWorld(),{EStroke::Sparks,ETone::Blood,B,FVector::ZeroVector,94,.28f});Destroy();return true; }return false;
    };
    if(Hit(G->Hero))return;for(ACrownDefender* D:G->DungeonParty)if(Hit(D))return;
}
