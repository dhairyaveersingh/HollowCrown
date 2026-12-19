#include "CrownGame.h"
#include "CrownCombatTrails.h"
#include "CrownArt.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"

namespace Crown
{
UStaticMeshComponent* GroundRing(AActor& Owner, float Radius, float Width,
    float GroundHeight, FLinearColor Color, float Glow)
{
    auto* Ring = NewObject<UInstancedStaticMeshComponent>(&Owner);
    Owner.AddInstanceComponent(Ring);
    Ring->SetupAttachment(Owner.GetRootComponent());
    Ring->SetMobility(EComponentMobility::Movable);
    Ring->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ring->SetCastShadow(false);
    Crown::Emission(Ring, Color, Glow);
    Ring->RegisterComponent();

    constexpr int32 Segments = 64;
    const float ActorScale = Owner.GetActorScale3D().Z;
    const float SegmentLength = 2.f * PI * Radius / Segments * 1.014f;
    for (int32 Index = 0; Index < Segments; ++Index)
    {
        const float Yaw = Index * 360.f / Segments;
        const float Angle = FMath::DegreesToRadians(Yaw);
        const FVector Center(Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle),
            GroundHeight - Owner.GetActorLocation().Z);
        Ring->AddInstance(FTransform(FRotator(0.f, Yaw + 90.f, 0.f), Center / ActorScale,
            FVector(SegmentLength, Width*.38f, 2.f) / (100.f * ActorScale)));
        if (Index%4==0)
        {
            const FVector Tick=Center-FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Width*.96f;
            Ring->AddInstance(FTransform(FRotator(0.f,Yaw,0.f),Tick/ActorScale,
                FVector(Width*(Index%16==0 ? 2.9f : 1.15f),Width*.28f,2.f)/(100.f*ActorScale)));
        }
    }
    return Ring;
}
}

void ACrownMonster::BuildSiegeRegentVisuals()
{
    Crown::GroundRing(*this, 104.f, 9.f, 11.f, FLinearColor(.19f, .75f, 1.f), 3.f);
    AttackTell = Crown::GroundRing(*this, AttackReach, 17.f, 14.f, FLinearColor(1.f, .17f, .10f), 5.f);
    AttackTell->SetVisibility(false);

    auto* Glow = NewObject<UPointLightComponent>(this);
    AddInstanceComponent(Glow);
    Glow->SetupAttachment(GetRootComponent());
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetRelativeLocation(FVector(0.f, 0.f, 75.f));
    Glow->SetLightColor(FLinearColor(.16f, .58f, .88f));
    Glow->SetIntensity(26000.f);
    Glow->SetAttenuationRadius(430.f);
    Glow->SetCastShadows(false);
    Glow->RegisterComponent();
}

void ACrownMonster::TickSiegeRegent(ACrownGameMode& GameMode, float DeltaSeconds)
{
    const FVector Position = GetActorLocation();
    const auto InSlamRange = [&](const AActor* Target)
    {
        return IsValid(Target) &&
            FVector::DistSquared2D(Position, Target->GetActorLocation()) <= FMath::Square(AttackReach);
    };

    if (!bEnraged && Health->Current <= Health->Maximum * .5f)
    {
        bEnraged = true;
        Speed = 145.f;
        GameMode.Notify(TEXT("The Pale Regent is unbound. Watch for faster hammer strikes."));
        GameMode.Cue(7);
    }

    if (Windup > 0.f)
    {
        Windup = FMath::Max(0.f, Windup - DeltaSeconds);
        if (Windup > 0.f) return;

        AttackTell->SetVisibility(false);
        Crown::TraceFX(GetWorld(),{Crown::EStroke::Wave,Crown::ETone::Blood,
            FVector(Position.X,Position.Y,17),FVector::ZeroVector,AttackReach,.35f});
        Crown::TraceFX(GetWorld(),{Crown::EStroke::Sparks,Crown::ETone::Gold,
            Position,FVector::ZeroVector,AttackReach,.5f});
        Cooldown = bEnraged ? 1.15f : 1.65f;
        GameMode.Cue(7);
        if (InSlamRange(GameMode.Hero.Get()))
            GameMode.Hero->Hurt(bEnraged ? 30.f : 24.f);

        if (GameMode.Phase != ECrownPhase::Wave) return;
        for (ACrownDefender* Defender : GameMode.Defenders)
        {
            if (InSlamRange(Defender) && !Defender->bDead && !Defender->bDungeonCompanion &&
                !Defender->IsHidden() && Defender->IsMelee())
                Defender->Hit(bEnraged ? 33.f : 27.f);
        }

        if (ACrownBuildSite* Site = GameMode.FindSiegeTarget(this); InSlamRange(Site))
            Site->Hit(bEnraged ? 45.f : 36.f);
        return;
    }

    ACrownDefender* Blocker = GameMode.FindBlocker(this);
    EngagedDefender = Blocker;
    ACrownBuildSite* SiegeTarget = GameMode.FindSiegeTarget(this);
    AActor* Focus = Blocker;
    if (IsValid(GameMode.Hero.Get()) && GameMode.Hero->Health->Current > 0.f &&
        FVector::DistSquared2D(Position, GameMode.Hero->GetActorLocation()) <= FMath::Square(150.f))
        Focus = GameMode.Hero.Get();
    if (!Focus && InSlamRange(SiegeTarget))
        Focus = SiegeTarget;

    if (Focus)
    {
        const FVector Aim = Focus->GetActorLocation() - Position;
        SetActorRotation(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(-Aim.X, Aim.Y)), 0.f));
        State = EMonsterState::Attack;
        if (Cooldown <= 0.f)
        {
            Windup = bEnraged ? .55f : .82f;
            AttackTell->SetVisibility(true);
            GameMode.Cue(0);
        }
        return;
    }

    State = EMonsterState::Route;
    SetActorRotation(FRotator(0.f, 180.f, 0.f));
    const float Travel = Speed * DeltaSeconds;
    AddActorWorldOffset(FVector(0.f, -Travel, 0.f), false);
    RouteProgress += Travel;
    if (GetActorLocation().Y <= GameMode.CityFrontY(GetActorLocation().X))
        GameMode.ResolveMonster(this, true);
}
