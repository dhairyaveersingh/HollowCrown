#include "CrownCombatTrails.h"
#include "CrownGame.h"
#include "Camera/CameraActor.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "ProceduralMeshComponent.h"

using Crown::FStroke;
using Crown::EStroke;
using Crown::ETone;

namespace
{
const FLinearColor Palettes[] = {
    FLinearColor(.14f,.8f,.88f), FLinearColor(1.f,.51f,.12f), FLinearColor(1.f,.071f,.026f)
};
}

void Crown::TraceFX(UWorld* World, FStroke Stroke)
{
    if (!FApp::CanEverRender() || !World) return;
    const auto* Game = World->GetAuthGameMode<ACrownGameMode>();
    if (!Game || !IsValid(Game->Hero.Get())) return;
    if (auto* FX=UCrownCombatTrails::ForHero(Game->Hero)) FX->Push(Stroke);
}

UCrownCombatTrails* UCrownCombatTrails::ForHero(ACrownHero* Hero)
{
    if (!FApp::CanEverRender() || !IsValid(Hero)) return nullptr;
    auto* FX=Hero->FindComponentByClass<UCrownCombatTrails>();
    if (!FX)
    {
        FX=NewObject<UCrownCombatTrails>(Hero);
        Hero->AddInstanceComponent(FX);
        FX->RegisterComponent();
        FX->Prepare();
        FX->SetComponentTickEnabled(false);
    }
    return FX;
}

UCrownCombatTrails::UCrownCombatTrails()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UCrownCombatTrails::Prepare()
{
    auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Kit/M_Ember.M_Ember"));
    AActor* Hero = GetOwner();
    Ribbons = NewObject<UProceduralMeshComponent>(Hero);
    Hero->AddInstanceComponent(Ribbons);
    Ribbons->SetupAttachment(Hero->GetRootComponent());
    Ribbons->SetAbsolute(true,true,true);
    Ribbons->SetCastShadow(false);
    Ribbons->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ribbons->SetCanEverAffectNavigation(false);

    // Immutable index buffers. Reverse faces keep ribbons visible from both camera angles.
    TArray<int32> Indices;
    for (int32 I=0; I<Budget*4; I+=4)
        Indices.Append({I,I+1,I+2, I,I+2,I+3, I,I+2,I+1, I,I+3,I+2});
    for (int32 I=0; I<int32(ETone::Count); ++I)
    {
        Layers[I].Points.Init(FVector::ZeroVector,Budget*4);
        Ribbons->CreateMeshSection(I,Layers[I].Points,Indices,{},{},{},{},false);
        Ribbons->SetMeshSectionVisible(I,false);
        if (auto* Tint = UMaterialInstanceDynamic::Create(Material,Ribbons))
        {
            Tint->SetVectorParameterValue(TEXT("Tint"),Palettes[I]);
            Tint->SetScalarParameterValue(TEXT("Glow"),4.8f);
            Ribbons->SetMaterial(I,Tint);
        }
    }
    Ribbons->RegisterComponent();

    Flash = NewObject<UPointLightComponent>(Hero);
    Hero->AddInstanceComponent(Flash);
    Flash->SetupAttachment(Hero->GetRootComponent());
    Flash->SetAbsolute(true,true,true);
    Flash->SetCastShadows(false);
    Flash->SetIntensity(0);
    Flash->SetAttenuationRadius(300);
    Flash->RegisterComponent();
}

void UCrownCombatTrails::Push(const FStroke& Stroke)
{
    if (!Ribbons) Prepare();
    if (Active.Num()<64) Active.Add(Stroke);
    SetComponentTickEnabled(true);
}

void UCrownCombatTrails::FBatch::Quad(FVector A,FVector B,FVector C,FVector D)
{
    if (Used+4>Points.Num()) return;
    Points[Used++]=A; Points[Used++]=B; Points[Used++]=C; Points[Used++]=D;
}

void UCrownCombatTrails::Draw(const FStroke& S, const FVector& Eye)
{
    FBatch& Layer = Layers[int32(S.Tone)];
    const float T = S.Age/S.Duration;
    const float Fade = 1.f-T;
    const auto Streak = [&](const FVector& Start,const FVector& End,float Width)
    {
        const FVector Side = FVector::CrossProduct(End-Start,Eye-Start).GetSafeNormal()*Width;
        const FVector Mid = FMath::Lerp(Start,End,.69f);
        Layer.Quad(Start,Mid+Side,End,Mid-Side);
    };

    if (S.Kind==EStroke::Slash || S.Kind==EStroke::Wave)
    {
        const bool bSlash=S.Kind==EStroke::Slash;
        const int32 N=bSlash ? 22 : 40;
        const float Head=bSlash ? FMath::Min(1.f,.18f+T*1.68f) : 1.f;
        const float Tail=bSlash ? T*T : 0.f;
        const float Radius=bSlash ? S.Radius*(1.f-.045f*Fade) : S.Radius*(1.f-.84f*Fade*Fade*Fade);
        const FVector Axis=bSlash ? S.Direction.GetSafeNormal2D() : FVector::ForwardVector;
        const float Sign=S.Direction.Z<0 ? -1.f : 1.f;
        FVector PrevEdge,PrevInner;
        for (int32 I=0; I<=N; ++I)
        {
            const float U=float(I)/N;
            const float Along=FMath::Lerp(Tail,Head,U);
            const FVector Radial=Axis.RotateAngleAxis(bSlash ? Sign*(Along-.5f)*148 : U*360, FVector::UpVector);
            const float Z=bSlash ? (Along-.5f)*-49.f : 0.f;
            const FVector Edge=S.Origin+Radial*Radius+FVector(0,0,Z);
            const float Width=bSlash ? (S.Tone==ETone::Gold ? 22.f : 14.f)*FMath::Sin(U*PI)*Fade
                : (6.f+Radius*.025f)*Fade*(I%10==0 ? 1.85f : 1.f);
            const FVector Inner=Edge-Radial*Width;
            if (I>0)
            {
                Layer.Quad(PrevEdge,Edge,Inner,PrevInner);
                if (bSlash && I>3 && I<19)
                {
                    const FVector Lift(0,0,9.f*Sign);
                    Layer.Quad(PrevEdge+Lift,Edge+Lift,Edge+Lift-Radial*Width*.16f,PrevEdge+Lift-Radial*Width*.16f);
                }
            }
            PrevEdge=Edge;
            PrevInner=Inner;
        }
    }
    else if (S.Kind==EStroke::Sparks)
    {
        // Repeat the same launch vectors throughout the lifetime of each burst.
        FRandomStream Stream(FMath::RoundToInt(S.Origin.X*5.+S.Origin.Y));
        for (int32 I=0; I<12; ++I)
        {
            FVector Ray=Stream.VRand();
            Ray.Z=FMath::Abs(Ray.Z)+.09;
            const FVector Span=Ray*Stream.FRandRange(.45f,1.3f)*S.Radius;
            const FVector End=S.Origin+Span*(1.f-Fade*Fade)-FVector(0,0,490.f*S.Age*S.Age);
            Streak(End-Span*.35f*Fade,End,2.3f*Fade);
        }
    }
    else if (S.Kind==EStroke::Charge)
    {
        // Converging motes follow the Warden even while strafing.
        for (int32 I=0; I<15; ++I)
        {
            const float Phase=FMath::Frac(T*2.f+I*.236f);
            const float Angle=I*137.5f+T*445.f;
            const FVector Axis=FVector::ForwardVector.RotateAngleAxis(Angle,FVector::UpVector);
            const FVector Point=S.Origin+(Axis*S.Radius-FVector(0,0,125))*(1.f-Phase);
            const FVector Tail=Point-FVector::CrossProduct(FVector::UpVector,Axis)*16.f-FVector(0,0,10);
            Streak(Tail,Point,FMath::Sin(PI*Phase)*(1.f+T));
        }
    }
    else if (S.Kind==EStroke::Wake)
    {
        const FVector Side=FVector::CrossProduct(S.Direction,FVector::UpVector);
        const FVector End=GetOwner()->GetActorLocation();
        for (int32 I=-2; I<=2; ++I)
        {
            const FVector Offset=Side*I*15.f+FVector(0,0,I*I*10.f-35.f);
            Streak(S.Origin+Offset*1.4f,End+Offset,(I==0 ? 4.f : 2.f)*Fade);
        }
    }
    else
    {
        const float Head=FMath::Min(1.f,.28f+T*1.55f);
        Streak(S.Origin+S.Direction*T*T,S.Origin+S.Direction*Head,S.Radius*Fade);
    }
}

void UCrownCombatTrails::TickComponent(float Delta,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Delta,Type,Tick);
    const auto* Game=GetWorld()->GetAuthGameMode<ACrownGameMode>();
    if (!Game || !Game->Camera || !Ribbons) return;
    for (FBatch& Layer : Layers) Layer.Used=0;
    float Power=0.f;
    for (FStroke& S : Active)
    {
        S.Age+=Delta;
        if (S.Kind==EStroke::Charge)
        {
            const auto* Hero=CastChecked<ACrownHero>(GetOwner());
            if (!Hero->bCharging) S.Age=S.Duration;
            S.Origin=Hero->GetActorLocation()+FVector(0,0,85);
        }
        if (S.Age>=S.Duration) continue;
        Draw(S,Game->Camera->GetActorLocation());
        if (S.Kind==EStroke::Wave || S.Kind==EStroke::Sparks || S.Kind==EStroke::Charge)
        {
            const float Value=S.Kind==EStroke::Charge ? 12000.f*S.Age/S.Duration
                : FMath::Min(20000.f,S.Radius*65.f)*FMath::Square(1.f-S.Age/S.Duration);
            if (Value>Power)
            {
                Flash->SetWorldLocation(S.Origin+FVector(0,0,45));
                Flash->SetLightColor(Palettes[int32(S.Tone)]);
                Power=Value;
            }
        }
    }
    Flash->SetIntensity(Power);
    Active.RemoveAll([](const FStroke& S) { return S.Age>=S.Duration; });
    for (int32 I=0; I<int32(ETone::Count); ++I)
    {
        FBatch& Layer=Layers[I];
        if (Layer.bDrawn != (Layer.Used>0))
        {
            Layer.bDrawn=Layer.Used>0;
            Ribbons->SetMeshSectionVisible(I,Layer.bDrawn);
        }
        if (!Layer.Used) continue;
        const FVector Anchor=Layer.Points[0];
        for (int32 P=Layer.Used; P<Layer.Points.Num(); ++P) Layer.Points[P]=Anchor;
        Ribbons->UpdateMeshSection(I,Layer.Points,{},{},{},{});
    }
    if (!Active.Num()) SetComponentTickEnabled(false);
}
