#pragma once

#include "GameFramework/ProjectileMovementComponent.h"
#include "AscendArrowMovement.generated.h"

UCLASS()
class UAscendArrowMovement : public UProjectileMovementComponent
{
    GENERATED_BODY()
protected:
    virtual bool MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& Rotation, bool bSweep,
        FHitResult* OutHit, ETeleportType Teleport) override;
    virtual FVector ComputeMoveDelta(const FVector& InVelocity, float DeltaTime) const override;
    virtual FVector ComputeVelocity(FVector InitialVelocity, float DeltaTime) const override;
};
