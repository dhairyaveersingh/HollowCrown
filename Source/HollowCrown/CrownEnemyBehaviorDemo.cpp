#include "CrownGame.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

void ACrownGameMode::RecordDungeonCombatDemo(const FString& OutputDirectory, bool bShowHealth)
{
    bAudio = false;
    StartRun();
    LaunchExpedition();
    if (!Hero || Monsters.IsEmpty()) return;

    ACrownMonster* Enemy = Monsters[0];
    for (ACrownMonster* Other : Monsters)
        if (Other != Enemy) ResolveMonster(Other, false);
    for (ACrownDefender* Companion : DungeonParty)
        Companion->Destroy();
    DungeonParty.Reset();

    Hero->SetActorLocationAndRotation(FVector(0, -5, 65), FRotator::ZeroRotator);
    Hero->Facing = FVector(0, 1, 0);
    Enemy->SetActorLocationAndRotation(FVector(85, 460, 60), FRotator(0, 180, 0));
    Enemy->SetActorTickEnabled(false);

    DungeonYaw = 55.f;
    DungeonPitch = -36.f;
    DungeonZoom = 690.f;
    UpdateDungeonCamera(0.f);

    IFileManager::Get().MakeDirectory(*OutputDirectory, true);
    const TWeakObjectPtr<ACrownMonster> DemoEnemy(Enemy);
    const TSharedRef<FTimerHandle> CaptureTimer = MakeShared<FTimerHandle>();
    auto Capture = [this, DemoEnemy, OutputDirectory, CaptureTimer, bShowHealth,
        Frame = 0, CounterStart = int32(INDEX_NONE)]() mutable
    {
        ACrownMonster* Monster = DemoEnemy.Get();
        if (Frame == 8 && Monster) Monster->SetActorTickEnabled(true);

        const float CounterHP = bShowHealth ? 76.f : 88.f;
        if (Hero->Health->Current <= CounterHP && CounterStart == INDEX_NONE) CounterStart = Frame + 8;
        if (Monster && CounterStart != INDEX_NONE && Frame >= CounterStart)
        {
            Hero->Facing = (Monster->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
            Hero->Attack();
        }

        Monster = DemoEnemy.Get();
        const bool bAlive = Monster && !Monster->bResolved;
        const int32 EnemyHP = bAlive ? FMath::RoundToInt(Monster->Health->Current) : 0;
        const TCHAR* Behavior = !bAlive ? TEXT("Death") :
            (Monster->State == EMonsterState::Chase ? TEXT("Chase") :
            (Monster->State == EMonsterState::Attack ? TEXT("Attack") : TEXT("Idle")));
        if (bShowHealth)
        {
            if (!bAlive && CounterStart != INDEX_NONE && Frame >= CounterStart + 12 && Hero->HealCharges == 2)
                Hero->HealParty();
            UE_LOG(LogTemp, Display, TEXT("CROWN_HEALTH_DEMO %03d %d %d %d"), Frame,
                FMath::RoundToInt(Hero->Health->Current), FMath::RoundToInt(Hero->Health->Maximum), Hero->HealCharges);
        }
        else
        {
            UE_LOG(LogTemp, Display, TEXT("CROWN_ENEMY_DEMO %03d %s %d %d"), Frame, Behavior,
                FMath::RoundToInt(Hero->Health->Current), EnemyHP);
        }
        const FString Path = FPaths::Combine(OutputDirectory, FString::Printf(TEXT("frame_%03d.png"), Frame));
        FScreenshotRequest::RequestScreenshot(Path, true, false);
        if (++Frame == (bShowHealth ? 86 : 66)) GetWorldTimerManager().ClearTimer(*CaptureTimer);
    };
    GetWorldTimerManager().SetTimer(*CaptureTimer, FTimerDelegate::CreateWeakLambda(this, MoveTemp(Capture)), .1f, true, .6f);
}
