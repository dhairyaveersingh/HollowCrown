#include "CrownGame.h"
#include "CrownDynamicBeacon.h"
#include "CrownFabMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "HAL/PlatformMisc.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"

void ACrownGameMode::RunSmokeTests()
{
    int32 Failures=0,Checks=0; bAudio=false;
    auto Check=[&](bool Good,const TCHAR* Description)
    { Checks++; if(!Good) Failures++; UE_LOG(LogTemp,Display,TEXT("CROWN_TEST %s: %s"),Good?TEXT("PASS"):TEXT("FAIL"),Description); };
    auto Fresh=[&]() { PartyChoices={ERecruitClass::Archer,ERecruitClass::Tank}; StartRun(); LaunchExpedition(); };
    auto BlankCity=[&]()
    {
        Fresh(); DungeonBoss->Hit(10000); EnterFortress();
        for(ACrownDefender* D:DungeonParty) if(IsValid(D)) D->Destroy();
        DungeonParty.Empty(); Defenders.Empty(); Recruits.Empty(); Casualties=0; Crystals=60;
    };
    auto Hire=[&](ERecruitClass C)
    { if(!bTavernOpen) ToggleTavern(); SelectTavernVisitor(int32(C)); const bool Good=Recruit(C); ToggleTavern(); return Good; };
    auto Enemy=[&](FVector P,bool Tough=false,bool Defense=true)
    { ACrownMonster* M=GetWorld()->SpawnActor<ACrownMonster>(P,FRotator::ZeroRotator); M->Initialize(Defense,Tough); Monsters.Add(M); RunActors.Add(M); return M; };
    Check(PortraitStage && !PortraitStage->IsHidden() && Portrait && DungeonSet->IsHidden() &&
        FortressSet->IsHidden(),TEXT("Opening portrait isolates the Warden from the inactive play spaces"));
    StartRun();
    Check(Phase==ECrownPhase::PartySelection&&DungeonParty.IsEmpty(),TEXT("Run begins at party selection, before combat"));
    Check(PartyChoices.Num()==2&&Recruits.IsEmpty(),TEXT("Two companion slots plus fixed commander"));
    SelectedPartySlot=0; ChoosePartyClass(ERecruitClass::Mage);
    Check(PartyChoices[0]==ERecruitClass::Mage&&SelectedPartySlot==1,TEXT("Choosing a class fills selected companion slot"));
    const auto* Preview=Cast<UCrownFabMesh>(Portrait);
    Check(Preview && PortraitRole==int32(ERecruitClass::Mage) && Preview->Clips.Contains(TEXT("Portrait")),
        TEXT("Party selection displays the chosen class with its presentation pose"));
    const ERecruitClass Before=PartyChoices[1]; ChoosePartyClass(ERecruitClass(255));
    Check(PartyChoices[1]==Before,TEXT("Invalid party classes rejected"));
    Fresh();
    Check(Phase==ECrownPhase::Dungeon&&DungeonParty.Num()==2&&Hero,TEXT("Expedition has exactly three members"));
    const auto* Warden=Cast<UCrownFabMesh>(Hero->CharacterMesh);
    Check(Warden && Warden->Clips.Contains(TEXT("Followup")) && Warden->Clips.Contains(TEXT("Finisher")),
        TEXT("Commander has matching clips for all three sword swings"));
    Check(PortraitStage->IsHidden() && !DungeonSet->IsHidden() && FortressSet->IsHidden() &&
        ReturnSeal->IsHidden(),TEXT("Expedition enables the crypt and keeps its exit dormant"));
    Check(Archways.Num()==2 && !Archways[0]->IsHidden(),TEXT("The crypt has two vaulted thresholds"));
    const FVector SpawnPosition=Hero->GetActorLocation();
    Check(Camera->GetCameraComponent()->ProjectionMode==ECameraProjectionMode::Perspective &&
        Camera->GetActorLocation().Y<SpawnPosition.Y-450.f &&
        Camera->GetActorLocation().Z>SpawnPosition.Z+480.f &&
        Camera->GetActorRotation().Pitch<-33.f,
        TEXT("Dungeon view starts above and behind the commander with room for the party"));
    Hero->SetActorLocation(FVector(0,300,65));
    UpdateDungeonCamera(0.f);
    const float OpenArm=DungeonArm;
    Hero->SetActorLocation(FVector(0,625,65));
    UpdateDungeonCamera(0.f);
    Check(Archways[0]->IsHidden() && !Archways[1]->IsHidden(),
        TEXT("Only the intervening arch cuts away when crossing the first door"));
    Hero->SetActorLocation(FVector(620,300,65));
    DungeonYaw=180.f;
    UpdateDungeonCamera(0.f);
    Check(OpenArm>800.f&&DungeonArm<100.f&&Camera->GetActorLocation().X<685.f &&
        Camera->GetActorLocation().Z>SpawnPosition.Z+480.f,
        TEXT("Dungeon camera retracts at the crypt wall and retains its elevated view"));
    Hero->SetActorLocation(SpawnPosition);
    DungeonYaw=90.f;
    UpdateDungeonCamera(0.f);
    Check(Recruits.Num()==2&&Recruits[0].Status==ERecruitStatus::Expedition&&Crystals==60,TEXT("Starter companions have identities and no recruitment charge"));
    LaunchExpedition(); Check(DungeonParty.Num()==2&&Recruits.Num()==2,TEXT("Launch cannot duplicate party members"));
    Check(Monsters.Num()==6&&Pickups.Num()==4&&Sites.Num()==2,TEXT("Dungeon encounters and exactly two defensive structures exist"));
    Check(DungeonBoss->bBoss&&DungeonBoss->Health->Maximum==700,TEXT("Final dungeon encounter is the Pale Regent"));
    Check(!Monsters[0]->bBoss&&!Monsters[0]->bTough,TEXT("Ordinary dungeon enemies are basic kobolds"));
    Check(ClassSprites.Num()==4&&ClassSprites[0]->GetSizeX()==32&&TavernVisitors.Num()==4,TEXT("Four runtime pixel sprites exist in separate tavern room"));
    Check(!Recruit(ERecruitClass::Archer),TEXT("Cannot recruit in dungeon"));
    EnterFortress(); Check(Phase==ECrownPhase::Dungeon,TEXT("Cannot skip the Regent through direct exit transition"));
    Hero->SetActorLocation(Exit); Interact(); Check(Phase==ECrownPhase::Dungeon,TEXT("Exit interaction stays locked while the Regent lives"));
    Fresh();
    Hero->SetActorLocation(FVector(0,0,65));
    for(ACrownDefender* D:DungeonParty) D->SetActorLocation(FVector(0,-1200,100));
    ACrownMonster* Probe=Monsters[0]; Probe->SetActorLocation(FVector(0,260,60));
    for(int32 I=0;I<35;I++) { Probe->Tick(.1f); Hero->Tick(.1f); }
    Check(Probe->GetActorLocation().Y<160,TEXT("Kobold actually chases through Unreal collision world"));
    Check(Hero->Health->Current<100,TEXT("Kobold connects real melee damage after chase"));
    Hero->Health->ResetHealth(100); Hero->Invulnerability=0;
    Hero->SetActorLocation(Probe->GetActorLocation()+FVector(0,-100,5)); Probe->Cooldown=0; Probe->Windup=0;
    Probe->Tick(.01f);
    Check(Probe->Windup>0&&Hero->Health->Current==100,TEXT("Kobold attack has a visible, non-instant windup"));
    Check(Probe->AttackTell&&Probe->AttackTell->IsVisible(),TEXT("Attack telegraph appears during windup"));
    Hero->SetActorLocation(Hero->GetActorLocation()+FVector(0,-400,0)); Probe->Tick(.5f);
    Check(Hero->Health->Current==100,TEXT("Moving out of attack radius dodges the strike"));
    Check(!Probe->AttackTell->IsVisible(),TEXT("Attack telegraph clears after impact"));
    Hero->SetActorLocation(FVector(0,800,65)); Probe->SetActorLocation(FVector(280,460,60)); Probe->Windup=0; Probe->Cooldown=0;
    for(int32 I=0;I<25;I++) { Probe->Tick(.1f); Hero->Tick(.1f); }
    Check(Probe->GetActorLocation().Y>560,TEXT("Kobold pursues through doorway rather than dropping aggro at room boundary"));
    Hero->Health->ResetHealth(100); Hero->Invulnerability=0;
    Probe->SetActorLocation(FVector(0,500,60)); Hero->SetActorLocation(FVector(0,600,65));
    Probe->Windup=0; Probe->Cooldown=0; Probe->Tick(.01f); Probe->Tick(.5f);
    Check(Hero->Health->Current==88,TEXT("Attack through an open doorway still hits"));
    Probe->SetActorLocation(FVector(460,500,60)); Hero->SetActorLocation(FVector(460,600,65));
    Hero->Invulnerability=0; const float WallHP=Hero->Health->Current;
    Probe->Windup=0; Probe->Cooldown=0; Probe->Tick(.01f); Probe->Tick(.5f);
    Check(Hero->Health->Current==WallHP,TEXT("A room wall blocks melee damage"));
    // Companions are real attack targets and keep permanent death records.
    Fresh(); Hero->SetActorLocation(FVector(0,-1000,65));
    ACrownDefender* Archer=DungeonParty[0]; ACrownDefender* Tank=DungeonParty[1];
    Archer->SetActorLocation(FVector(0,100,96)); Tank->SetActorLocation(FVector(0,-1000,109));
    Probe=Monsters[0]; Probe->SetActorLocation(FVector(0,200,60)); Probe->Cooldown=0;
    Check(FindDungeonTarget(Probe)==Archer,TEXT("Kobolds can target companions instead of only commander"));
    Probe->Tick(.01f); Probe->Tick(.5f);
    Check(Archer->Health->Current==68,TEXT("Kobold damage applies to companion health"));
    Tank->SetActorLocation(FVector(50,150,109));
    Check(FindDungeonTarget(Probe)==Tank,TEXT("Tank draws nearby dungeon attacks"));
    Archer->DamageGrace=0; Archer->Hit(10000);
    Check(Archer->bDead&&Recruits[Archer->RecruitID].Status==ERecruitStatus::Dead&&Casualties==1,TEXT("Dungeon companion death is permanent"));
    Check(FindDungeonTarget(Probe)!=Archer,TEXT("Dead companion cannot be targeted"));
    DungeonBoss->Hit(10000); Check(bWerewolfCleared,TEXT("Regent defeat unlocks dungeon exit"));
    const float WoundedTank=Tank->Health->Current-40; Tank->Health->Current=WoundedTank;
    Hero->SetActorLocation(Exit); Interact();
    Check(Phase==ECrownPhase::Preparation,TEXT("Cleared exit returns to fortress"));
    Check(ReserveCount(ERecruitClass::Tank)==1&&ReserveCount(ERecruitClass::Archer)==0,TEXT("Only surviving companions join city reserve"));
    Check(DeployAt(ERecruitClass::Tank,FVector(6420,140,23)),TEXT("Surviving dungeon member can deploy to city defense"));
    Check(Defenders.Last()->Health->Current==WoundedTank,TEXT("Surviving companion retains wounds after transfer"));
    Check(Recruits[Archer->RecruitID].Status==ERecruitStatus::Dead,TEXT("Returning to city does not revive fallen companion"));
    // Following uses a trail of positions the commander actually walked through.
    Fresh(); for(ACrownMonster* M:Monsters) M->SetActorLocation(FVector(0,2600,60));
    Hero->SetActorLocation(FVector(0,300,65)); HeroTrail.Empty();
    for(int32 Y=-300;Y<=300;Y+=45) HeroTrail.Add(FVector(0,Y,65));
    Archer=DungeonParty[0]; const float Far=FVector::Dist2D(Archer->GetActorLocation(),Hero->GetActorLocation());
    for(int32 I=0;I<50;I++) Archer->Tick(.05f);
    Check(FVector::Dist2D(Archer->GetActorLocation(),Hero->GetActorLocation())<Far,TEXT("Companion follows the commander trail"));
    // Werewolf attacks are area strikes and the lower-health phase is faster.
    Fresh(); Hero->SetActorLocation(FVector(0,2200,65)); DungeonBoss->SetActorLocation(FVector(0,2320,100));
    DungeonParty[0]->SetActorLocation(FVector(-70,2200,96)); DungeonParty[1]->SetActorLocation(FVector(70,2200,109));
    DungeonBoss->Cooldown=0; DungeonBoss->Tick(.01f); DungeonBoss->Tick(.7f);
    Check(Hero->Health->Current==76&&DungeonParty[0]->Health->Current==56&&DungeonParty[1]->Health->Current==236,TEXT("Regent swipe can damage all three nearby party members"));
    DungeonBoss->Hit(400); DungeonBoss->Tick(.01f);
    Check(DungeonBoss->bEnraged&&DungeonBoss->Speed==320,TEXT("Regent speeds up below half health"));
    // Imported, animated models must be present; fallback shapes are not an asset upgrade.
    Check(Hero->CharacterMesh&&DungeonParty[0]->CharacterMesh&&DungeonBoss->CharacterMesh,TEXT("Textured imported character and monster skeletal meshes are loaded"));
    Check(Hero->CharacterMesh->GetSkeletalMeshAsset()&&DungeonBoss->CharacterMesh->GetAnimInstance(),TEXT("Character meshes have skeletons and live animation instances"));
    PartyChoices={ERecruitClass::Mage,ERecruitClass::Fighter}; StartRun(); LaunchExpedition();
    auto* MageMesh=Cast<UCrownFabMesh>(DungeonParty[0]->CharacterMesh);
    auto* FighterMesh=Cast<UCrownFabMesh>(DungeonParty[1]->CharacterMesh);
    USkeletalMesh* MageSkin=MageMesh?MageMesh->GetSkeletalMeshAsset():nullptr;
    USkeletalMesh* FighterSkin=FighterMesh?FighterMesh->GetSkeletalMeshAsset():nullptr;
    Check(MageSkin&&MageSkin->GetName()==TEXT("SevarogChronos"),TEXT("Dungeon mage uses the installed Paragon Chronos skin"));
    Check(FighterSkin&&FighterSkin->GetName()==TEXT("Greystone_Dragonlord"),TEXT("Dungeon fighter uses the installed Paragon Dragonlord skin"));
    auto CompatibleClips=[](const UCrownFabMesh* Mesh)
    {
        if(!Mesh||!Mesh->GetSkeletalMeshAsset()) return false;
        for(const FName Clip : {FName(TEXT("Idle")),FName(TEXT("Move")),FName(TEXT("Attack")),FName(TEXT("Cast"))})
        {
            const UAnimSequence* Sequence=Mesh->Clips.FindRef(Clip);
            if(!Sequence||Sequence->GetSkeleton()!=Mesh->GetSkeletalMeshAsset()->GetSkeleton()) return false;
        }
        return true;
    };
    Check(CompatibleClips(MageMesh)&&CompatibleClips(FighterMesh),TEXT("Mage and fighter have compatible Paragon idle, movement and combat clips"));
    DungeonParty[0]->Cooldown=DungeonParty[0]->Interval; DungeonParty[0]->Tick(.01f);
    Check(MageMesh&&MageMesh->GetSingleNodeInstance()&&MageMesh->Clips.FindRef(TEXT("Cast"))&&
        MageMesh->GetSingleNodeInstance()->GetCurrentAsset()==MageMesh->Clips.FindRef(TEXT("Cast")),
        TEXT("Mage attack cooldown plays the Paragon casting animation"));
    BlankCity(); const FVector Outside=Camera->GetActorLocation(); ToggleTavern();
    Check(TavernSet.Num()==5 && !TavernSet[0]->IsHidden() && FortressSet->IsHidden() &&
        Camera->GetCameraComponent()->ProjectionMode==ECameraProjectionMode::Perspective,
        TEXT("The tavern frames four characters with the battleground hidden"));
    bool TavernMageMatches=false,TavernFighterMatches=false;
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if(!It->ActorHasTag(TEXT("CrownOffFrontier"))) continue;
        const auto* VisitorMesh=It->FindComponentByClass<UCrownFabMesh>();
        if(!VisitorMesh) continue;
        if(It->GetActorLocation().Equals(TavernVisitors[1],1.f)) TavernMageMatches=VisitorMesh->GetSkeletalMeshAsset()==MageSkin;
        if(It->GetActorLocation().Equals(TavernVisitors[2],1.f)) TavernFighterMatches=VisitorMesh->GetSkeletalMeshAsset()==FighterSkin;
    }
    Check(MageSkin&&FighterSkin&&TavernMageMatches&&TavernFighterMatches,TEXT("Tavern mage and fighter show the same Paragon skins as dungeon companions"));
    Check(bTavernOpen&&Camera->GetActorLocation().X>11000,TEXT("Tavern remains a physically separate room"));
    Check(!Recruit(ERecruitClass::Archer)&&Crystals==60,TEXT("Inspect before hiring; selection does not spend"));
    SelectTavernVisitor(0); Check(Recruit(ERecruitClass::Archer)&&Crystals==20,TEXT("Selected archer hired with shared crystals"));
    SelectTavernVisitor(1); Check(!Recruit(ERecruitClass::Mage)&&Crystals==20,TEXT("Unaffordable hire is rejected"));
    StartWave(); Check(Phase==ECrownPhase::Preparation,TEXT("Wave start blocked inside tavern"));
    ToggleTavern(); Check(Camera->GetActorLocation().Equals(Outside),TEXT("Leaving tavern restores strategy camera"));
    Check(TavernSet[0]->IsHidden() && !FortressSet->IsHidden() && DungeonSet->IsHidden(),
        TEXT("Closing the tavern restores the causeway and hides the interior"));
    Check(Sites.Num()==2&&!Sites[0]->bGround&&!Sites[1]->bGround&&Sites[0]->Capacity()==3&&Sites[1]->Capacity()==6,TEXT("Only frontier tower and six-position main wall are fixed sites"));
    Check(Sites[0]->GetActorLocation().Y>Sites[1]->GetActorLocation().Y,TEXT("Frontier tower stands toward the northern attackers"));
    SelectedSite=0; Check(DeployRecruit(ERecruitClass::Archer),TEXT("Reserve archer deploys into selected tower"));
    Crystals=1000; Hire(ERecruitClass::Mage); Check(DeployAt(ERecruitClass::Mage,FVector::ZeroVector,Sites[0]),TEXT("Mixed ranged classes share a tower"));
    ACrownDefender* SiegeMage=Defenders.Last();
    Check(DeployAt(ERecruitClass::Cannon,FVector::ZeroVector,Sites[0]),TEXT("Cannon occupies third tower slot"));
    const int32 FullMoney=Crystals; Check(!DeployAt(ERecruitClass::Cannon,FVector::ZeroVector,Sites[0])&&Crystals==FullMoney,TEXT("Full tower rejects cannon without charge"));
    Archer=Sites[0]->Garrison[0];
    Archer->Health->Current=37;
    Check(DeployAt(ERecruitClass::Archer,FVector::ZeroVector,Sites[1],Archer)&&Archer->Health->Current==37&&Sites[0]->LivingCount()==2&&Sites[1]->LivingCount()==1,TEXT("Dragging between structures preserves health and transfers membership"));
    Check(FVector::Dist2D(Sites[0]->Garrison[0]->Home,Sites[0]->Garrison[1]->Home)>90,TEXT("Remaining garrison positions stay distinct"));
    Hire(ERecruitClass::Fighter); Hire(ERecruitClass::Tank);
    Check(!DeployAt(ERecruitClass::Fighter,FVector(4300,280,23))&&ReserveCount(ERecruitClass::Fighter)==1,TEXT("Outside-field drop preserves the reserve"));
    Check(!DeployAt(ERecruitClass::Fighter,Sites[0]->GetActorLocation()),TEXT("Melee drop cannot overlap tower footprint"));
    Check(DeployAt(ERecruitClass::Fighter,FVector(5570,429,23)),TEXT("Fighter deploys on an arbitrary clicked field cell"));
    ACrownDefender* Fighter=Defenders.Last();
    Check(SiegeMage->CharacterMesh&&Fighter->CharacterMesh&&MageSkin&&FighterSkin&&
        SiegeMage->CharacterMesh->GetSkeletalMeshAsset()==MageSkin&&Fighter->CharacterMesh->GetSkeletalMeshAsset()==FighterSkin,
        TEXT("Tower mage and ground fighter retain their dungeon Paragon skins"));
    Check(Fighter->Home.Equals(FVector(5580,420,96)),TEXT("Ground placement snaps to a 140cm block"));
    Check(!DeployAt(ERecruitClass::Tank,FVector(5580,420,23))&&ReserveCount(ERecruitClass::Tank)==1,TEXT("Occupied ground cell rejects a second unit"));
    Check(DeployAt(ERecruitClass::Tank,FVector(6420,140,23)),TEXT("Tank can deploy to a separate free cell")); Tank=Defenders.Last();
    const int32 FighterID=Fighter->RecruitID; Fighter->Health->Current=80;
    Check(DeployAt(ERecruitClass::Fighter,FVector(5440,700,23),nullptr,Fighter)&&Fighter->RecruitID==FighterID&&Fighter->Health->Current==80,TEXT("Ground drag moves a living defender without healing or duplicating identity"));
    const FVector GoodHome=Fighter->Home; Check(!DeployAt(ERecruitClass::Fighter,FVector(9000,0,23),nullptr,Fighter)&&Fighter->Home==GoodHome,TEXT("Invalid reposition leaves original placement intact"));
    BeginPlacement(ERecruitClass::Tank); Check(bDragging&&PlacementMarker,TEXT("Pressing a reserve card starts drag preview")); CancelPlacement();
    Check(!bDragging&&!PlacementGhost&&!DraggedDefender,TEXT("Cancellation clears preview and movement state"));
    SelectedSite=0; const int32 BeforeUpgrade=Crystals; Check(UpgradeTower()&&Crystals==BeforeUpgrade-35&&Sites[0]->Health->Maximum==340,TEXT("Shared crystal reinforcement works with mixed garrison"));
    int32 Deaths=Casualties; Sites[0]->Hit(10000); Check(Sites[0]->bCollapsed&&Casualties==Deaths+2&&Sites[0]->LivingCount()==0,TEXT("Collapse kills the entire remaining garrison"));
    SelectedSite=0; Check(DeployRecruit(ERecruitClass::Cannon)&&!Sites[0]->bCollapsed,TEXT("New crew rebuilds a collapsed defense"));
    Check(CityFrontY(6000)>CityFrontY(5000),TEXT("City contact boundary follows the curved wall"));
    StartWave(); const int32 FirstCount=Monsters.Num(); Tick(.8f);
    Check(SpawnedThisWave==3&&Monsters.Num()==FirstCount+3,TEXT("First wave spawns a three-monster group in one update"));
    ACrownMonster* Left=Monsters[Monsters.Num()-3]; ACrownMonster* Right=Monsters.Last();
    Check(FMath::Abs(Left->GetActorLocation().X-Right->GetActorLocation().X)>900&&Left->GetActorLocation().Y>2100,TEXT("Group enters across the top edge rather than single file"));
    const auto* DungeonMobMesh=Cast<UCrownFabMesh>(Monsters[0]->CharacterMesh);
    const auto* WaveMobMesh=Cast<UCrownFabMesh>(Left->CharacterMesh);
    Check(DungeonMobMesh&&WaveMobMesh&&
        DungeonMobMesh->GetSkeletalMeshAsset()==WaveMobMesh->GetSkeletalMeshAsset(),
        TEXT("Wave troops use the same Barghest model as dungeon mobs"));
    bool SameClips= DungeonMobMesh&&WaveMobMesh;
    for (const FName Clip : {FName(TEXT("Idle")),FName(TEXT("Move")),FName(TEXT("Attack"))})
        SameClips=SameClips&&DungeonMobMesh->Clips.FindRef(Clip)&&
            DungeonMobMesh->Clips.FindRef(Clip)==WaveMobMesh->Clips.FindRef(Clip);
    Check(SameClips,TEXT("Dungeon and wave mobs share their idle, run and bite animations"));
    ACrownMonster* ArmoredMob=Enemy(FVector(7200,4000,60),true);
    Check(ArmoredMob->CharacterMesh&&WaveMobMesh&&
        ArmoredMob->CharacterMesh->GetSkeletalMeshAsset()==WaveMobMesh->GetSkeletalMeshAsset()&&
        ArmoredMob->Health->Maximum==150&&ArmoredMob->GetActorScale3D().X>1.2f,
        TEXT("Armored wave troops use Barghest while retaining their elite size and health"));
    ArmoredMob->Destroy();
    FVector AdvanceBefore=Left->GetActorLocation(); Left->Tick(.1f);
    Check(FMath::IsNearlyEqual(Left->GetActorLocation().X,AdvanceBefore.X)&&Left->GetActorLocation().Y<AdvanceBefore.Y,TEXT("Unblocked monster advances straight south with no lane funnel"));
    Check(!DeployAt(ERecruitClass::Tank,FVector(5300,0,23))&&!DeployAt(ERecruitClass::Fighter,FVector(5300,0,23),nullptr,Fighter),TEXT("New placement and repositioning locked during combat"));
    // Ground retaliation, splash and cannon behavior remain active on the open field.
    auto* A=Enemy(Fighter->GetActorLocation()+FVector(85,0,0)); Fighter->Cooldown=0; Fighter->Tick(.01f);
    Check(A->Health->Current==35,TEXT("Freely placed fighter performs actual melee damage"));
    A->Cooldown=0; A->Tick(.01f); Check(Fighter->Health->Current==68,TEXT("Free ground defender blocks and receives retaliation")); ResolveMonster(A,false);
    TArray<ACrownMonster*> Group; for(int32 I=0;I<4;I++) Group.Add(Enemy(Tank->GetActorLocation()+FVector(85,I*3,0)));
    for(int32 I=0;I<4;I++) { Group[I]->Cooldown=1; Group[I]->Tick(.01f); }
    Check(Group[0]->EngagedDefender.Get()==Tank&&Group[2]->EngagedDefender.Get()==Tank&&Group[3]->EngagedDefender.Get()!=Tank,TEXT("A freely placed tank blocks three enemies; fourth passes"));
    for(auto* M:Group) ResolveMonster(M,false);
    ACrownDefender* Cannon=Sites[0]->Occupant; A=Enemy(Cannon->Home+FVector(180,0,-250),true); auto* C=Enemy(A->GetActorLocation()+FVector(120,0,0),true);
    A->RouteProgress=5000; C->RouteProgress=4900;
    Cannon->Cooldown=0; Cannon->Tick(.01f); Check(A->Health->Current==65&&C->Health->Current==65,TEXT("Cannon splash damages grouped armored enemies"));
    BlankCity(); ToggleOverworld(); Check(bOverworld,TEXT("Circular city can be inspected from overworld")); StartWave(); Check(Phase==ECrownPhase::Preparation,TEXT("Overview blocks hidden combat")); ToggleOverworld();
    // Resolve, swept dodges, charge timing and limited healing.
    Fresh(); Hero->Facing=FVector(0,1,0); Hero->Dodge();
    Check(Hero->Stamina==72&&Hero->DodgeTime>0&&Hero->Invulnerability>0,TEXT("Dodge spends resolve and opens an invulnerability window"));
    const FVector DodgeStart=Hero->GetActorLocation();Hero->Tick(.1f);
    Check(Hero->GetActorLocation().Y>DodgeStart.Y+100,TEXT("Dodge actually moves the commander using swept collision"));
    const float Protected=Hero->Health->Current;Hero->Hurt(20);Check(Hero->Health->Current==Protected,TEXT("Dodge invulnerability rejects damage"));
    Hero->Stamina=5;Hero->DodgeCooldown=0;Hero->DodgeTime=0;Hero->Dodge();Check(Hero->Stamina==5&&Hero->DodgeTime==0,TEXT("Insufficient resolve prevents another dodge"));
    Fresh(); Hero->SetActorLocation(FVector(0,0,65));Probe=Monsters[0];Probe->SetActorLocation(FVector(0,240,60));
    Hero->BeginCharge();Hero->SpellCharge=1.2f;Hero->ReleaseCharge();
    Check(Hero->Stamina==55&&Hero->NovaCooldown>5&&!Hero->bCharging,TEXT("Charged nova spends resolve once and starts cooldown"));
    Check(Probe->bResolved,TEXT("Fully charged nova applies lethal area damage"));
    const float NovaMoney=Hero->Stamina;Hero->ReleaseCharge();Check(Hero->Stamina==NovaMoney,TEXT("Repeated charge release cannot duplicate an ability"));
    Fresh();const int32 FullFlasks=Hero->HealCharges;Hero->HealParty();Check(Hero->HealCharges==FullFlasks,TEXT("Healing a healthy party does not waste a flask"));
    Hero->Health->Current=30;DungeonParty[0]->Health->Current=20;Hero->HealParty();
    Check(Hero->Health->Current==75&&DungeonParty[0]->Health->Current==60&&Hero->HealCharges==1,TEXT("Dawnsap heals commander and living companions with one flask"));
    Hero->HealParty();Check(Hero->HealCharges==1,TEXT("Flask cooldown prevents accidental repeat spending"));
    Hero->HealCooldown=0.f; Hero->HealParty();
    Check(Hero->Health->Current==100&&Hero->HealCharges==0,TEXT("Dawnsap caps the Warden at maximum health"));
    Check(Hero->Health->Damage(250.f)&&Hero->Health->Current==0.f,TEXT("Lethal damage clamps health to zero"));
    Check(!Hero->Health->Heal(45.f)&&Hero->Health->Current==0.f,TEXT("Healing cannot revive a fallen character"));
    Fresh(); Hero->SetActorLocation(FVector(0,0,65));Hero->Invulnerability=0;
    auto* Bolt=GetWorld()->SpawnActor<ACrownSpellBolt>(FVector(0,100,65),FRotator::ZeroRotator);Bolt->Initialize(Hero->GetActorLocation(),Monsters[3]);Bolt->Tick(.1f);
    Check(Hero->Health->Current==84,TEXT("Enemy spell bolt applies real collision-range damage"));
    Fresh();Hero->SetActorLocation(FVector(650,0,65));Hero->Facing=FVector(1,0,0);Hero->Dodge();Hero->Tick(.2f);
    Check(Hero->GetActorLocation().X<675,TEXT("Swept dodge cannot tunnel through a sanctuary wall"));
    Fresh();Hero->SetActorLocation(FVector(460,500,65));Probe=Monsters[0];Probe->SetActorLocation(FVector(460,600,60));
    Hero->BeginCharge();Hero->SpellCharge=1.2f;Hero->ReleaseCharge();Check(Probe->Health->Current==56,TEXT("Cinder Nova cannot damage enemies through solid stone"));
    Fresh();DungeonBoss->Hit(10000);EnterFortress();Check(!Hero->IsHidden()&&Hero->Health->Current==100,TEXT("Commander remains playable and recovers before the siege"));
    StartWave();const float SiegeHeroHP=Hero->Health->Current;Hero->Invulnerability=0;Hero->Hurt(11);
    Check(Hero->Health->Current==SiegeHeroHP-11,TEXT("Commander can take real damage during the siege"));
    Fresh();Hero->Facing=FVector(0,1,0);Hero->MoveIntent=FVector(0,-1,0);Hero->Dodge();Check(Hero->DashDirection.Y<0,TEXT("Directional dodge follows movement input while sword aim faces the enemy"));
    // Complete dungeon with commander input simulated, companions and enemy AI running normally.
    Fresh(); int32 Waypoint=0; const float Stops[]={150,470,850,1300,1580,1900,2260};
    for(int32 Step=0;Step<5000&&Phase==ECrownPhase::Dungeon&&!bWerewolfCleared;Step++)
    {
        ACrownMonster* Nearest=nullptr; float Distance=MAX_flt;
        for(ACrownMonster* M:Monsters) if(IsValid(M)&&!M->bResolved&&!M->bDefense)
        { float D=FVector::Dist2D(Hero->GetActorLocation(),M->GetActorLocation()); if(D<Distance) { Distance=D; Nearest=M; } }
        if(Nearest&&Nearest->Windup>0&&Distance<Nearest->AttackReach+100)
            Hero->Move((Hero->GetActorLocation()-Nearest->GetActorLocation()).GetSafeNormal2D(),.05f);
        else if(Nearest&&Distance<155)
        { Hero->Facing=(Nearest->GetActorLocation()-Hero->GetActorLocation()).GetSafeNormal2D(); Hero->Attack(); }
        else if(Waypoint<7)
        {
            FVector Goal(0,Stops[Waypoint],65); if(FVector::Dist2D(Hero->GetActorLocation(),Goal)<55) Waypoint++;
            else Hero->Move((Goal-Hero->GetActorLocation()).GetSafeNormal2D(),.05f);
        }
        else if(Nearest) Hero->Move((Nearest->GetActorLocation()-Hero->GetActorLocation()).GetSafeNormal2D(),.05f);
        if(Nearest&&Distance<330&&Hero->NovaCooldown<=0&&Hero->Stamina>=45) { Hero->BeginCharge();Hero->SpellCharge=1.2f;Hero->ReleaseCharge(); }
        if(Hero->Health->Current<45) Hero->HealParty();
        Tick(.05f); Hero->Tick(.05f);
        for(ACrownDefender* D:DungeonParty) if(IsValid(D)&&!D->bDead) D->Tick(.05f);
        for(ACrownMonster* M:Monsters) if(IsValid(M)&&!M->bResolved&&!M->bDefense) M->Tick(.05f);
    }
    UE_LOG(LogTemp,Display,TEXT("DUNGEON_INTEGRATION phase=%d bossCleared=%d heroHP=%f hero=%s"),int32(Phase),bWerewolfCleared,Hero->Health->Current,*Hero->GetActorLocation().ToString());
    Check(bWerewolfCleared&&Phase==ECrownPhase::Dungeon&&Hero->Health->Current>0,TEXT("Three-member party can traverse dungeon and defeat the Regent using real combat"));
    BlankCity();
    Wave = 2;
    StartWave();
    Tick(.8f);
    Tick(4.f);
    Tick(4.f);
    Check(SpawnedThisWave == 12 && EnemiesLeft == 13 && !IsValid(SiegeBoss.Get()),
        TEXT("Final assault fields three formations before the Pale Regent reinforcement"));
    Tick(4.f);
    Check(IsValid(SiegeBoss.Get()) && SiegeBoss->bBoss && SiegeBoss->bDefense && SpawnedThisWave == 13,
        TEXT("The Pale Regent returns once and counts toward final assault victory"));
    if (IsValid(SiegeBoss.Get()))
    {
        Hero->SetActorLocation(SiegeBoss->GetActorLocation() - FVector(0,120,35));
        SiegeBoss->Tick(.01f);
        Check(SiegeBoss->Windup > 0.f && SiegeBoss->AttackTell && SiegeBoss->AttackTell->IsVisible(),
            TEXT("Returned Regent marks its slam radius before damage"));
        const float HealthBeforeSlam = Hero->Health->Current;
        Hero->SetActorLocation(SiegeBoss->GetActorLocation() - FVector(0,300,35));
        SiegeBoss->Tick(1.f);
        Check(Hero->Health->Current == HealthBeforeSlam && !SiegeBoss->AttackTell->IsVisible(),
            TEXT("Commander can evade the returned Regent's slam"));
        SiegeBoss->Hit(10000.f);
        Check(EnemiesLeft == 12 && Phase == ECrownPhase::Wave,
            TEXT("Banishing the Regent leaves the remaining raiders in play"));
    }
    // Defense integration retains all three waves and their economy.
    BlankCity(); Crystals=190;
    Hire(ERecruitClass::Archer); SelectedSite=0; DeployRecruit(ERecruitClass::Archer);
    Hire(ERecruitClass::Mage); SelectedSite=1; DeployRecruit(ERecruitClass::Mage);
    Hire(ERecruitClass::Fighter); DeployAt(ERecruitClass::Fighter,FVector(5580,420,23));
    Hire(ERecruitClass::Tank); DeployAt(ERecruitClass::Tank,FVector(6420,140,23));
    Check(Crystals==5&&LivingDeployed()==4,TEXT("Four-class defense company fits dungeon resource budget"));
    for(int32 Round=1;Round<=3;Round++)
    {
        StartWave();
        for(int32 Step=0;Step<12000&&Phase==ECrownPhase::Wave;Step++)
        {
            ACrownMonster* Target=nullptr;float Closest=MAX_flt;
            for(ACrownMonster* M:Monsters)if(IsValid(M)&&!M->bResolved&&M->bDefense){float D=FVector::Dist2D(M->GetActorLocation(),Hero->GetActorLocation());if(D<Closest){Closest=D;Target=M;}}
            if(Target&&Closest<180){Hero->Facing=(Target->GetActorLocation()-Hero->GetActorLocation()).GetSafeNormal2D();Hero->Attack();}
            if(Target&&Closest<330&&Hero->Stamina>=45&&Hero->NovaCooldown<=0){Hero->BeginCharge();Hero->SpellCharge=1.2f;Hero->ReleaseCharge();}
            if(Hero->Health->Current<45)Hero->HealParty();
            Hero->Tick(.05f);Tick(.05f);
            for(ACrownDefender* D:Defenders) if(IsValid(D)&&!D->bDead&&!D->IsHidden()) D->Tick(.05f);
            for(ACrownMonster* M:Monsters) if(IsValid(M)&&!M->bResolved&&M->bDefense) M->Tick(.05f);
        }
        Check(Phase==(Round==3?ECrownPhase::Victory:ECrownPhase::Preparation),TEXT("Normal combat clears defense wave"));
        if(Round==1&&Phase==ECrownPhase::Preparation) { SelectedSite=1; UpgradeTower(); }
    }
    Check(Phase==ECrownPhase::Victory&&GateHealth->Current>0,TEXT("Full three-wave defense remains winnable"));
    Fresh(); Hero->Hurt(10000); Check(Phase==ECrownPhase::Defeat,TEXT("Commander death ends expedition"));
    BlankCity(); StartWave(); GateHealth->Current=10; A=Enemy(Route.Last()); ResolveMonster(A,true);
    Check(Phase==ECrownPhase::Defeat&&GateHealth->Current==0,TEXT("Gate destruction triggers defeat"));
    StartRun(); Check(Phase==ECrownPhase::PartySelection&&Recruits.IsEmpty()&&Casualties==0&&!bWerewolfCleared&&!bTavernOpen,TEXT("Restart resets roster and boss, then returns to party setup"));
    UE_LOG(LogTemp,Display,TEXT("CROWN_TEST_RESULT checks=%d failures=%d"),Checks,Failures);
    FPlatformMisc::RequestExitWithStatus(false,Failures?1:0);
}
