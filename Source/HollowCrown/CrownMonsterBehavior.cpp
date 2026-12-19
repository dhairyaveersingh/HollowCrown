#include "CrownGame.h"
#include "CrownCombatTrails.h"
#include "CrownArt.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

namespace Crown
{
ACrownGameMode* Game(const UObject* Context);
void Beam(UWorld* World, FVector From, FVector To, uint32 Color, float Thickness);
void Animate(USkeletalMeshComponent* Mesh, const FString& Clip);
}

void ACrownMonster::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ACrownGameMode* GameMode = Crown::Game(this);
    if (!GameMode || bResolved || GameMode->bPaused) return;

    Stunned = FMath::Max(0.f, Stunned - DeltaSeconds);
    if (Stunned > 0.f) return;

    UpdatePresentation(DeltaSeconds);
    Cooldown = FMath::Max(0.f, Cooldown - DeltaSeconds);

    if (bDefense && GameMode->Phase == ECrownPhase::Wave)
        TickSiege(*GameMode, DeltaSeconds);
    else if (!bDefense && GameMode->Phase == ECrownPhase::Dungeon)
        TickDungeon(*GameMode, DeltaSeconds);
}

void ACrownMonster::UpdatePresentation(float DeltaSeconds)
{
    const bool bSiegeBite = bDefense && !bBoss && State == EMonsterState::Attack && Cooldown > .75f;
    if (CharacterMesh)
    {
        const bool bMoving = State == EMonsterState::Chase || State == EMonsterState::Route;
        const TCHAR* Clip = (Windup > 0.f || bSiegeBite) ? TEXT("Punch") : (bMoving ? TEXT("Run") : TEXT("Idle"));
        Crown::Animate(CharacterMesh, Clip);
    }

    Flash = FMath::Max(0.f, Flash - DeltaSeconds);
    if (Torso) Torso->SetVisibility(Flash <= 0.f);
}

void ACrownMonster::TickDungeon(ACrownGameMode& GameMode, float DeltaSeconds)
{
    if (bBoss && !bEnraged && Health->Current <= Health->Maximum * .5f)
    {
        bEnraged = true;
        Speed = 320.f;
        GameMode.Notify(TEXT("THE PALE REGENT IS UNBOUND. Its attacks now come faster."));
        GameMode.Cue(7);
    }

    if (Windup > 0.f)
    {
        Windup = FMath::Max(0.f, Windup - DeltaSeconds);
        if (AttackTell) AttackTell->SetVisibility(Windup > 0.f);
        if (Windup <= 0.f) Attack(GameMode);
        return;
    }

    AActor* Target = GameMode.FindDungeonTarget(this);
    DungeonTarget = Target;
    if (!Target)
    {
        State = EMonsterState::Idle;
        if (AttackTell) AttackTell->SetVisibility(false);
        return;
    }

    const FVector Direction = Target->GetActorLocation() - GetActorLocation();
    FaceDirection(Direction);
    if (Direction.Size2D() <= AttackReach)
    {
        State = EMonsterState::Attack;
        if (Cooldown <= 0.f)
        {
            Windup = bBoss ? .65f : .42f;
            if (AttackTell) AttackTell->SetVisibility(true);
            GameMode.Cue(0);
        }
        return;
    }

    State = EMonsterState::Chase;
    MoveTowardsPlayer(*Target, DeltaSeconds);
}

void ACrownMonster::FaceDirection(const FVector& Direction)
{
    if (!Direction.IsNearlyZero())
        SetActorRotation(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(-Direction.X, Direction.Y)), 0.f));
}

void ACrownMonster::MoveTowardsPlayer(const AActor& Target, float DeltaSeconds)
{
    const FVector Position = GetActorLocation();
    FVector Goal = Target.GetActorLocation();
    Goal.Z = Position.Z;

    const int32 MyRoom = FMath::Clamp(FMath::FloorToInt((Position.Y + 550) / 1100), 0, 2);
    const int32 TargetRoom = FMath::Clamp(FMath::FloorToInt((Goal.Y + 550) / 1100), 0, 2);
    // Cross room boundaries through the connecting doorway.
    if (MyRoom != TargetRoom)
        Goal = FVector(0, MyRoom < TargetRoom ? MyRoom * 1100 + 650 : MyRoom * 1100 - 650, Position.Z);

    const FVector Delta = Goal - Position;
    const FVector Step = Delta.GetSafeNormal() * FMath::Min(Speed * DeltaSeconds, Delta.Size());
    FHitResult Hit;
    AddActorWorldOffset(Step, true, &Hit);
    if (Hit.bBlockingHit)
        AddActorWorldOffset(FVector::VectorPlaneProject(Step, Hit.Normal) * (1 - Hit.Time), true);
}

void ACrownMonster::Attack(ACrownGameMode& GameMode)
{
    AActor* Target = DungeonTarget.Get();
    if (bCaster && GameMode.IsDungeonMemberAlive(Target))
    {
        const FVector Origin = GetActorLocation() + FVector(0, 0, 30);
        auto* Bolt = GetWorld()->SpawnActor<ACrownSpellBolt>(Origin, FRotator::ZeroRotator);
        if (Bolt)
        {
            Bolt->Initialize(Target->GetActorLocation(), this);
            GameMode.RunActors.Add(Bolt);
        }
    }
    else if (bBoss)
    {
        StrikeDungeonTarget(GameMode, GameMode.Hero);
        for (ACrownDefender* Defender : GameMode.DungeonParty)
            StrikeDungeonTarget(GameMode, Defender);
    }
    else
    {
        StrikeDungeonTarget(GameMode, Target);
    }

    Cooldown = bBoss ? (bEnraged ? .9f : 1.35f) : 1.05f;
}

void ACrownMonster::StrikeDungeonTarget(ACrownGameMode& GameMode, AActor* Target)
{
    if (!GameMode.IsDungeonMemberAlive(Target)) return;

    const FVector Position = GetActorLocation();
    const FVector TargetPosition = Target->GetActorLocation();
    if (FVector::Dist2D(Position, TargetPosition) > AttackReach + 25.f) return;

    Crown::Beam(GetWorld(), Position + FVector(0, 0, 25), TargetPosition, bBoss ? 0xEE8B84 : 0xEFC18C, 9);
    FHitResult Wall;
    FCollisionQueryParams Query;
    Query.AddIgnoredActor(this);
    Query.AddIgnoredActor(Target);
    const FVector Height(0, 0, 15);
    if (!GetWorld()->LineTraceSingleByObjectType(Wall, Position + Height, TargetPosition + Height,
        FCollisionObjectQueryParams(ECC_WorldStatic), Query))
    {
        GameMode.DamageDungeonMember(Target, bBoss ? 24.f : 12.f);
    }
}

void ACrownMonster::TickSiege(ACrownGameMode& GameMode, float DeltaSeconds)
{
    if (bBoss)
    {
        TickSiegeRegent(GameMode, DeltaSeconds);
        return;
    }

    const FVector Position = GetActorLocation();
    ACrownHero* Hero = GameMode.Hero;
    if (Hero && Hero->Health->Current > 0.f && FVector::Dist2D(Position, Hero->GetActorLocation()) < 130.f)
    {
        State = EMonsterState::Attack;
        FaceDirection(Hero->GetActorLocation() - Position);
        if (Cooldown <= 0.f)
        {
            Cooldown = 1.2f;
            Hero->Hurt(bTough ? 19.f : 11.f);
        }
        return;
    }

    ACrownDefender* Blocker = GameMode.FindBlocker(this);
    EngagedDefender = Blocker;
    if (Blocker)
    {
        State = EMonsterState::Attack;
        FVector Direction = Blocker->GetActorLocation() - Position;
        Direction.Z = 0.f;
        const float Distance = Direction.Size();
        FaceDirection(Direction);
        if (Distance > 105.f)
            AddActorWorldOffset(Direction.GetSafeNormal() * FMath::Min(Speed * DeltaSeconds, Distance - 100.f), false);
        if (Distance <= 125.f && Cooldown <= 0.f)
        {
            Cooldown = bTough ? 1.25f : 1.1f;
            Blocker->Hit(bTough ? 22.f : 12.f);
        }
        return;
    }

    if (ACrownBuildSite* Site = GameMode.FindSiegeTarget(this))
    {
        State = EMonsterState::Attack;
        if (Cooldown <= 0.f)
        {
            Cooldown = 1.4f;
            Crown::Beam(GetWorld(), Position + FVector(0, 0, 30), Site->GetActorLocation() + FVector(0, 0, 100), 0xF09B8F, 10);
            Site->Hit(bTough ? 24.f : 12.f);
        }
        return;
    }

    State = EMonsterState::Route;
    const FVector Direction(0, -1, 0);
    const float Travel = Speed * DeltaSeconds;
    AddActorWorldOffset(Direction * Travel, false);
    RouteProgress += Travel;
    const FVector NewPosition = GetActorLocation();
    if (NewPosition.Y <= GameMode.CityFrontY(NewPosition.X)) GameMode.ResolveMonster(this, true);
    FaceDirection(Direction);
}

void ACrownMonster::Hit(float Damage)
{
    if (bResolved) return;

    Flash = .15f;
    const bool bFatal = Damage >= Health->Current;
    Crown::TraceFX(GetWorld(),{Crown::EStroke::Sparks,bFatal ? Crown::ETone::Tide : Crown::ETone::Gold,
        GetActorLocation()+FVector(0,0,20),FVector::ZeroVector,bFatal ? 155.f : 82.f,bFatal ? .51f : .24f});
    if (bFatal && bBoss)
        Crown::TraceFX(GetWorld(),{Crown::EStroke::Wave,Crown::ETone::Tide,
            GetActorLocation(),FVector::ZeroVector,350.f,.7f});
    if (Torso) Torso->SetVisibility(false);

    if (Health->Damage(Damage)) Die();
}

void ACrownMonster::Die()
{
    if (ACrownGameMode* GameMode = Crown::Game(this))
    {
        if (!bDefense)
        {
            if (bBoss) GameMode->bWerewolfCleared = true;
            GameMode->SpawnPickup(GetActorLocation(), bTough ? 20 : 10);
        }
        GameMode->ResolveMonster(this, false);
    }
    else
    {
        bResolved = true;
        Destroy();
    }
}
