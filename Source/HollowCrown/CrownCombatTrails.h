#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CrownCombatTrails.generated.h"

namespace Crown
{
enum class ETone : uint8 { Tide, Gold, Blood, Count };
enum class EStroke : uint8 { Slash, Wave, Sparks, Bolt, Wake, Charge };
struct FStroke
{
    EStroke Kind;
    ETone Tone;
    FVector Origin;
    FVector Direction;
    float Radius;
    float Duration;
    float Age = 0.f;
};
void TraceFX(UWorld* World, FStroke Stroke);
}

// One transient renderer per expedition. Strokes never spawn actors or collision.
UCLASS(Transient)
class UCrownCombatTrails : public UActorComponent
{
    GENERATED_BODY()
public:
    UCrownCombatTrails();
    static UCrownCombatTrails* ForHero(class ACrownHero* Hero);
    void Push(const Crown::FStroke& Stroke);
    virtual void TickComponent(float Delta, ELevelTick Type, FActorComponentTickFunction* Tick) override;
private:
    static constexpr int32 Budget = 192;
    struct FBatch
    {
        TArray<FVector> Points;
        int32 Used = 0;
        bool bDrawn = false;
        void Quad(FVector A, FVector B, FVector C, FVector D);
    };
    FBatch Layers[int32(Crown::ETone::Count)];
    TArray<Crown::FStroke> Active;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Ribbons;
    UPROPERTY() TObjectPtr<class UPointLightComponent> Flash;
    void Prepare();
    void Draw(const Crown::FStroke& Stroke, const FVector& Eye);
};
