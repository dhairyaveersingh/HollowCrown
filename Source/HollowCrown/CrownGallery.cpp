#include "CrownGame.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING
// One renderer launch for a reproducible review of the actual game and HUD.
// Usage: -CrownGallery=/absolute/directory -benchmark -fps=30 -seconds=30 -nosound
void ACrownGameMode::RunGallery(const FString& Directory)
{
    IFileManager::Get().MakeDirectory(*Directory,true);
    bAudio=false;
    auto Stage=[this](float Time,TFunction<void()> Callback)
    {
        FTimerHandle Handle;
        GetWorldTimerManager().SetTimer(Handle,FTimerDelegate::CreateWeakLambda(this,
            [Callback=MoveTemp(Callback)](){ Callback(); }),Time,false);
    };
    auto Shot=[&](float Time,const TCHAR* Name)
    {
        Stage(Time,[Path=FPaths::Combine(Directory,Name)](){
            FScreenshotRequest::RequestScreenshot(Path,true,false);
        });
    };
    Shot(3.f,TEXT("title.png"));
    Stage(3.3f,[this](){ StartRun(); });
    Shot(4.f,TEXT("party.png"));
    Stage(4.1f,[this](){ ShowPortrait(1); });
    Shot(4.53f,TEXT("mage.png"));
    Stage(4.6f,[this](){ ShowPortrait(3); });
    Shot(5.f,TEXT("guard.png"));
    Stage(5.3f,[this](){
        LaunchExpedition();
        for(ACrownMonster* M:Monsters) M->SetActorTickEnabled(false);
        for(ACrownDefender* D:DungeonParty) D->SetActorTickEnabled(false);
        NoticeTime=0;
    });
    Shot(7.f,TEXT("entry.png"));
    auto Room=[this](double Y)
    {
        Hero->SetActorLocation(FVector(0,Y,65));
        for (ACrownDefender* D:DungeonParty)
        {
            FVector P=D->GetActorLocation();
            P.Y=Y+90;
            D->SetActorLocation(P);
        }
        UpdateDungeonCamera(0.f);
    };
    Stage(7.1f,[this](){ Hero->Attack(); });
    Shot(7.2f,TEXT("strike.png"));
    Stage(7.3f,[Room](){ Room(843); });
    Shot(9.f,TEXT("breach.png"));
    Stage(9.3f,[this,Room](){
        Room(1920);
        DungeonBoss->SetActorLocationAndRotation(FVector(-80,2330,100),FRotator(0,180,0));
    });
    Shot(10.7f,TEXT("boss.png"));
    Stage(10.8f,[this](){ Hero->BeginCharge(); });
    Stage(11.f,[this](){ Hero->ReleaseCharge(); });
    Shot(11.15f,TEXT("nova.png"));
    Stage(11.25f,[this](){ DungeonBoss->Hit(10000); UpdateArtDirection(); });
    Shot(11.72f,TEXT("seal.png"));
    Stage(11.8f,[this](){
        EnterFortress();
        Crystals=600;
        ToggleTavern();
        SelectTavernVisitor(1);
        NoticeTime=0;
    });
    Shot(13.f,TEXT("tavern.png"));
    Stage(13.3f,[this](){
        ReturnFromTavern();
        for(int32 I=0;I<4;++I)
        {
            ToggleTavern();
            SelectTavernVisitor(I);
            Recruit(ERecruitClass(I));
            ReturnFromTavern();
            if (I<2) { SelectedSite=I; DeployRecruit(ERecruitClass(I)); }
            else DeployAt(ERecruitClass(I),FVector(I==2?5720:6280,380,20));
        }
        SelectedSite=1;
        DeployRecruit(ERecruitClass::Cannon);
        NoticeTime=0;
    });
    Shot(15.f,TEXT("siege.png"));
    Stage(15.3f,[this](){ ToggleOverworld(); NoticeTime=0; });
    Shot(17.f,TEXT("survey.png"));
    Stage(17.3f,[this](){
        ToggleOverworld(); Wave=2; StartWave(); SpawnClock=0; NoticeTime=0;
    });
    Shot(20.f,TEXT("battle.png"));
    Stage(20.3f,[this](){ SpawnedThisWave=WaveSize-1; SpawnClock=0; });
    Shot(23.f,TEXT("regent.png"));
}
#endif
