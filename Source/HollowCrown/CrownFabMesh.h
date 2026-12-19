#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "CrownFabMesh.generated.h"

class UAnimSequence;

// Optional Fab packs provide the mesh and clips. C++ continues to own gameplay.
UCLASS()
class UCrownFabMesh : public USkeletalMeshComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<UAnimSequence>> Clips;

    void PlayClip(FName Clip);
};
