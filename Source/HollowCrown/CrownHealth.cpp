#include "CrownGame.h"

namespace Crown
{
ACrownGameMode* Game(const UObject* Context);
void Halo(UWorld* World, FVector Position, float Radius, uint32 Color);
}

void UCrownHealth::ResetHealth(float NewMaximum)
{
    Maximum = FMath::Max(1.f, NewMaximum);
    Current = Maximum;
    OnChanged.Broadcast(Current, Maximum);
}

bool UCrownHealth::Damage(float Amount)
{
    if (!FMath::IsFinite(Amount) || Amount <= 0.f || Current <= 0.f) return false;

    Current = FMath::Clamp(Current - Amount, 0.f, Maximum);
    OnChanged.Broadcast(Current, Maximum);
    return Current <= 0.f;
}

bool UCrownHealth::Heal(float Amount)
{
    if (!FMath::IsFinite(Amount) || Amount <= 0.f || Current <= 0.f || Current >= Maximum)
        return false;

    Current = FMath::Min(Maximum, Current + Amount);
    OnChanged.Broadcast(Current, Maximum);
    return true;
}

void ACrownHero::Hurt(float Amount)
{
    ACrownGameMode* GameMode = Crown::Game(this);
    if (!GameMode || (GameMode->Phase != ECrownPhase::Dungeon && GameMode->Phase != ECrownPhase::Wave) ||
        Invulnerability > 0.f || !FMath::IsFinite(Amount) || Amount <= 0.f)
        return;

    Invulnerability = .65f;
    GameMode->Cue(1);
    if (Health->Damage(Amount)) GameMode->Finish(false);
}

void ACrownHero::HealParty()
{
    ACrownGameMode* GameMode = Crown::Game(this);
    if (!GameMode || GameMode->bPaused || HealCharges <= 0 || HealCooldown > 0.f ||
        (GameMode->Phase != ECrownPhase::Dungeon && GameMode->Phase != ECrownPhase::Wave))
        return;

    TArray<ACrownDefender*> WoundedCompanions;
    if (GameMode->Phase == ECrownPhase::Dungeon)
    {
        for (ACrownDefender* Companion : GameMode->DungeonParty)
        {
            if (GameMode->IsDungeonMemberAlive(Companion) &&
                Companion->Health->Current < Companion->Health->Maximum)
            {
                WoundedCompanions.Add(Companion);
            }
        }
    }

    const bool bWardenWounded = Health->Current > 0.f && Health->Current < Health->Maximum;
    if (!bWardenWounded && WoundedCompanions.IsEmpty()) return;

    --HealCharges;
    HealCooldown = 8.f;
    Health->Heal(45.f);
    for (ACrownDefender* Companion : WoundedCompanions)
    {
        if (Companion->Health->Heal(40.f))
            Crown::Halo(GetWorld(), Companion->GetActorLocation() - FVector(0, 0, 70), 65.f, 0xADDEAF);
    }

    Crown::Halo(GetWorld(), GetActorLocation() - FVector(0, 0, 45), 110.f, 0xADDEAF);
    GameMode->Cue(2);
    GameMode->Notify(FString::Printf(TEXT("DAWNSAP / %d flask%s remain."),
        HealCharges, HealCharges == 1 ? TEXT("") : TEXT("s")));
}
