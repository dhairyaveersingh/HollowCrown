#include "CrownGame.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

void ACrownGameMode::UpdateDungeonCamera(float DeltaSeconds)
{
    if (!Hero || !Camera) return;

    const FRotator Orbit(DungeonPitch, DungeonYaw, 0.f);
    const FVector Right = FRotationMatrix(Orbit).GetUnitAxis(EAxis::Y);
    const FVector Forward = FRotator(0.f, DungeonYaw, 0.f).Vector();
    const FVector Pivot = Hero->GetActorLocation() + FVector(0.f, 0.f, 56.f);
    const FVector Offset = -Orbit.Vector() * DungeonZoom + Right * 56.f;
    const FVector Direction = Offset.GetSafeNormal();

    FCollisionQueryParams Query;
    Query.AddIgnoredActor(Hero);
    const auto SweepCamera = [&](const FVector& From, const FVector& To)
    {
        FHitResult Hit;
        if (GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity,
            FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(18.f), Query))
            return FMath::Max(0.f, Hit.Distance - 6.f);
        return static_cast<float>(FVector::Dist(From, To));
    };

    // Retract immediately when blocked. Ease back out as the route opens up.
    const float ClearDistance = SweepCamera(Pivot, Pivot + Offset);
    DungeonArm = (DeltaSeconds <= 0.f || ClearDistance <= DungeonArm)
        ? ClearDistance : FMath::FInterpTo(DungeonArm, ClearDistance, DeltaSeconds, 9.f);

    FVector CameraPosition = Pivot + Direction * DungeonArm;
    const float Lift = Pivot.Z + Offset.Z - CameraPosition.Z;
    if (Lift > 1.f)
    {
        // Keep the wide view beside a wall by using the available clearance above the boom.
        const FVector Raised = CameraPosition +
            FVector::UpVector * SweepCamera(CameraPosition, CameraPosition + FVector::UpVector * Lift);
        if (SweepCamera(Pivot, Raised) + 1.f >= FVector::Dist(Pivot, Raised))
            CameraPosition = Raised;
    }

    const FVector LookAhead = Pivot + Forward * 155.f;
    const float TargetLens=Hero->bCharging?66.f:(Hero->DodgeTime>0.f?76.f:70.f);
    CameraLens=DeltaSeconds>0.f ? FMath::FInterpTo(CameraLens,TargetLens,DeltaSeconds,7.5f):TargetLens;
    Camera->GetCameraComponent()->SetFieldOfView(CameraLens);
    for (AActor* Arch:Archways)
    {
        const float Y=Arch->GetActorLocation().Y;
        // Keep the stone crown from concealing the party from either direction.
        const bool bUnder=FMath::Abs(Pivot.Y-Y)<250.f ||
            ((CameraPosition.Y-Y)*(Pivot.Y-Y)<0 && FMath::Abs(Pivot.Y-Y)<510.f);
        if(Arch->IsHidden()!=bUnder) Arch->SetActorHiddenInGame(bUnder);
    }
    Camera->SetActorLocationAndRotation(CameraPosition, (LookAhead - CameraPosition).Rotation());
    if (Hero->CharacterMesh)
        Hero->CharacterMesh->SetVisibility(FVector::DistSquared(Pivot, CameraPosition) > FMath::Square(65.f));
}

void ACrownController::SyncDungeonInput(bool bCapture)
{
    if (bDungeonInputCaptured == bCapture) return;
    bDungeonInputCaptured = bCapture;
    bShowMouseCursor = !bCapture;
    if (bCapture)
    {
        FInputModeGameOnly InputMode;
        InputMode.SetConsumeCaptureMouseDown(false);
        SetInputMode(InputMode);
    }
    else
    {
        FInputModeGameAndUI InputMode;
        InputMode.SetHideCursorDuringCapture(false);
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        SetInputMode(InputMode);
    }
}
