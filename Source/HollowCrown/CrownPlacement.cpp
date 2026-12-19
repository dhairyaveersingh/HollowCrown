#include "CrownGame.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
namespace Crown {
UStaticMeshComponent* Shape(AActor*,const TCHAR*,FVector,FVector,uint32,bool=false,FRotator=FRotator::ZeroRotator);
AActor* Actor(UWorld*,FVector=FVector::ZeroVector);
}
using namespace Crown;

float ACrownGameMode::CityFrontY(float X)
{
    const float DX=FMath::Clamp(X-6000,-1990.f,1990.f);
    return -2400+FMath::Sqrt(2000*2000-DX*DX);
}
FVector ACrownGameMode::SnapCell(FVector P) const
{
    return FVector(6000+FMath::RoundToFloat((P.X-6000)/140)*140,FMath::RoundToFloat(P.Y/140)*140,23);
}
bool ACrownGameMode::CanPlaceGround(FVector P,const ACrownDefender* Ignore) const
{
    P=SnapCell(P);
    if(P.X<4800||P.X>7200||P.Y<0||P.Y>1820) return false;
    for(const ACrownBuildSite* S:Sites) if(!S->bGround&&FMath::Abs(P.X-S->GetActorLocation().X)<(S->SiteIndex==0?280:450)&&FMath::Abs(P.Y-S->GetActorLocation().Y)<260) return false;
    for(const ACrownDefender* D:Defenders) if(IsValid(D)&&D!=Ignore&&!D->bDead&&!D->IsHidden()&&D->IsMelee()&&FVector::Dist2D(P,D->Home)<100) return false;
    return true;
}
bool ACrownGameMode::DeployAt(ERecruitClass C,FVector Point,ACrownBuildSite* Tower,ACrownDefender* Moving)
{
    if(Phase!=ECrownPhase::Preparation||bPaused||bTavernOpen||bOverworld||bBeaconInspect||uint8(C)>4) return false;
    const bool Melee=C==ERecruitClass::Fighter||C==ERecruitClass::Tank;
    Point=SnapCell(Point);
    if(Moving&&(!IsValid(Moving)||Moving->bDead||Moving->IsHidden()||Moving->Class!=C||!Defenders.Contains(Moving))) return false;
    if(Melee) {
        if(!CanPlaceGround(Point,Moving)) { Notify(TEXT("Choose an open ground block outside the tower and city.")); return false; }
    } else {
        if(!IsValid(Tower)||!Sites.Contains(Tower)||Tower->bGround) { Notify(TEXT("Drop ranged defenders and cannons on a tower or the frontier wall.")); return false; }
        if(Moving&&Moving->Site==Tower) { SelectedSite=Tower->SiteIndex; return true; }
        if(Tower->LivingCount()>=Tower->Capacity()) { Notify(TEXT("This garrison is full. Drop on the other structure.")); return false; }
    }
    int32 ID=Moving?Moving->RecruitID:INDEX_NONE;
    if(!Moving&&C!=ERecruitClass::Cannon) {
        for(const FCrownRecruit& R:Recruits) if(R.Class==C&&R.Status==ERecruitStatus::Reserve) { ID=R.ID; break; }
        if(ID==INDEX_NONE) { Notify(TEXT("No reserve of this class. Recruit at the tavern first.")); return false; }
    }
    if(!Moving&&C==ERecruitClass::Cannon&&Crystals<75) { Notify(TEXT("A cannon and crew cost 75 crystals.")); return false; }
    ACrownBuildSite* S=Tower;
    if(Melee) {
        S=GetWorld()->SpawnActor<ACrownBuildSite>(Point,FRotator::ZeroRotator);
        if(!S) return false;
        S->bGround=true; S->SiteIndex=INDEX_NONE; S->Rebuild(); RunActors.Add(S);
    } else if(S->bCollapsed) S->Rebuild();
    const FVector Position=S->GetActorLocation()+(Melee?FVector(0,0,C==ERecruitClass::Tank?86:73):S->DeploymentOffset());
    ACrownDefender* D=Moving;
    if(Moving) {
        ACrownBuildSite* Old=Moving->Site;
        if(IsValid(Old)) { Old->Garrison.Remove(Moving); Old->Occupant=Old->Garrison.IsEmpty()?nullptr:Old->Garrison[0]; if(Old->bGround) Old->Destroy(); }
        D->Site=S; D->Home=Position; D->SetActorLocation(Position);
    } else {
        D=GetWorld()->SpawnActor<ACrownDefender>(Position,FRotator::ZeroRotator);
        if(!D) { if(Melee) S->Destroy(); return false; }
        if(C==ERecruitClass::Cannon) { FCrownRecruit R; R.ID=Recruits.Num(); R.Class=C; R.Name=TEXT("Cannon crew"); ID=R.ID; Recruits.Add(R); Crystals-=75; }
        D->Initialize(C,ID,S);
        for(ACrownDefender* Survivor:DungeonParty) if(IsValid(Survivor)&&!Survivor->bDead&&Survivor->RecruitID==ID) D->Health->Current=FMath::Min(D->Health->Maximum,Survivor->Health->Current);
        Recruits[ID].Status=ERecruitStatus::Deployed; Defenders.Add(D); RunActors.Add(D);
    }
    S->Garrison.Add(D); if(!IsValid(S->Occupant)) S->Occupant=D;
    if(!Melee) SelectedSite=S->SiteIndex;
    Notify(Moving?TEXT("Defender repositioned. Health and identity retained."):TEXT("Defender deployed. Drag another reserve onto the field or a structure.")); Cue(2); return true;
}
bool ACrownGameMode::PlacementAvailable() const
{
    if(DraggedDefender) return true;
    return DragClass==ERecruitClass::Cannon?Crystals>=75:ReserveCount(DragClass)>0;
}
void ACrownGameMode::BeginPlacement(ERecruitClass C,ACrownDefender* Moving)
{
    if(Phase!=ECrownPhase::Preparation||bPaused||bTavernOpen||bOverworld||bBeaconInspect||uint8(C)>4) return;
    CancelPlacement(); DragClass=C; DraggedDefender=Moving; bDragging=true;
    PlacementGhost=Actor(GetWorld());
    PlacementMarker=Shape(PlacementGhost,TEXT("Cube"),FVector(0,0,8),FVector(132,132,5),0x79E0B0);
}
void ACrownGameMode::CancelPlacement()
{
    if(IsValid(PlacementGhost)) PlacementGhost->Destroy();
    PlacementGhost=nullptr; PlacementMarker=nullptr; DraggedDefender=nullptr; HoverTower=nullptr; bDragging=false; bPlacementValid=false;
}
void ACrownController::UpdatePlacement()
{
    ACrownGameMode* G=Cast<ACrownGameMode>(UGameplayStatics::GetGameMode(this)); if(!G||!G->bDragging) return;
    FVector O,R; float X,Y; if(!GetMousePosition(X,Y)||!DeprojectMousePositionToWorld(O,R)||FMath::Abs(R.Z)<.001f) { G->bPlacementValid=false; return; }
    G->PlacementPoint=G->SnapCell(O+R*((23-O.Z)/R.Z));
    G->HoverTower=nullptr;
    const bool Melee=G->DragClass==ERecruitClass::Fighter||G->DragClass==ERecruitClass::Tank;
    if(!Melee) {
        int32 W,H; GetViewportSize(W,H); float Best=MAX_flt;
        for(ACrownBuildSite* S:G->Sites) {
            FVector2D At; ProjectWorldLocationToScreen(S->GetActorLocation()+FVector(0,0,250),At);
            FVector2D D=At-FVector2D(X,Y);
            if(FMath::Abs(D.X)<(S->SiteIndex==0?130:230)*W/1440.f&&FMath::Abs(D.Y)<100*W/1440.f&&D.Size()<Best) { Best=D.Size(); G->HoverTower=S; }
        }
    }
    int32 W,H; GetViewportSize(W,H);
    const bool InField=Y>95.f*W/1440.f&&Y<(H-156.f*W/1440.f);
    G->bPlacementValid=InField&&G->PlacementAvailable()&&(Melee?G->CanPlaceGround(G->PlacementPoint,G->DraggedDefender):(G->HoverTower&&(G->HoverTower->LivingCount()<G->HoverTower->Capacity()||(G->DraggedDefender&&G->DraggedDefender->Site==G->HoverTower))));
    if(G->PlacementGhost) G->PlacementGhost->SetActorLocation(!Melee&&G->HoverTower?G->HoverTower->GetActorLocation()+G->HoverTower->DeploymentOffset():G->PlacementPoint);
    if(G->PlacementMarker) if(auto* M=Cast<UMaterialInstanceDynamic>(G->PlacementMarker->GetMaterial(0))) M->SetVectorParameterValue(TEXT("Color"),G->bPlacementValid?FLinearColor(.1f,.8f,.45f):FLinearColor(.9f,.1f,.12f));
}
void ACrownController::ReleasePrimary()
{
    ACrownGameMode* G=Cast<ACrownGameMode>(UGameplayStatics::GetGameMode(this)); if(!G||!G->bDragging) return;
    UpdatePlacement();
    if(G->bPlacementValid) G->DeployAt(G->DragClass,G->PlacementPoint,G->HoverTower,G->DraggedDefender);
    else G->Notify(TEXT("Placement cancelled. Drop on an open block or a compatible structure; no crystals spent."));
    G->CancelPlacement();
}
void ACrownController::CancelDrag()
{
    if(auto* G=Cast<ACrownGameMode>(UGameplayStatics::GetGameMode(this))) G->CancelPlacement();
}
