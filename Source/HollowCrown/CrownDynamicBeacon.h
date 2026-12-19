#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrownDynamicBeacon.generated.h"
class UStaticMeshComponent;
class UPointLightComponent;

/** Fortress crystal ward demonstrating dynamic C++ actor control. */
UCLASS()
class HOLLOWCROWN_API ACrownDynamicBeacon : public AActor
{
    GENERATED_BODY()
public:
    ACrownDynamicBeacon();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> CrystalMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UPointLightComponent> BeaconLight;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> SatelliteMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Beacon") FVector InitialLocation = FVector(5700,-550,170);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Beacon") FRotator InitialRotation = FRotator(0,25,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Beacon") float RotationSpeed = 60.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float RotationInput = 0.f;
    UFUNCTION(BlueprintCallable) void SetRotationInput(float Axis);
    UFUNCTION(BlueprintCallable) void ToggleLight();
    UFUNCTION(BlueprintCallable) void ToggleSatellite();
};
