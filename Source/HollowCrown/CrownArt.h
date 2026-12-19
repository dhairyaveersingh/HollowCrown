#pragma once
#include "CoreMinimal.h"
class UStaticMeshComponent;
namespace Crown {
UStaticMeshComponent* Kit(AActor* Owner,const FString& Name,FVector Position,FVector Size=FVector::ZeroVector,FRotator Rotation=FRotator::ZeroRotator,bool Instanced=true);
UStaticMeshComponent* MedievalMesh(AActor* Owner, const TCHAR* Section, const TCHAR* Name,
    FVector Position, FVector Size, FRotator Rotation=FRotator::ZeroRotator);
void Emission(UStaticMeshComponent*,FLinearColor,float);
void WorldLight(AActor*,FVector,FLinearColor,float,float,bool=false);
void WorldEmitter(AActor* Owner, const TCHAR* Path, FVector Position, float Scale=1.f);
UStaticMeshComponent* GroundRing(AActor& Owner, float Radius, float Width,
    float GroundHeight, FLinearColor Color, float Glow);
}
