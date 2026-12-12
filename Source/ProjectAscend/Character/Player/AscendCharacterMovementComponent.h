#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AscendCharacterMovementComponent.generated.h"

/**
 * Extended character movement component for custom movement modes and GAS integration.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()
	friend class FAscendMeleeSweepTest;

public:
	UAscendCharacterMovementComponent(const FObjectInitializer& ObjectInitializer);

	virtual float GetMaxSpeed() const override;

protected:
	virtual void BeginPlay() override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual FVector CalcAnimRootMotionVelocity(const FVector& RootMotionDeltaMove, float DeltaSeconds, const FVector& CurrentVelocity) const override;
	virtual FVector ConstrainInputAcceleration(const FVector& InputAcceleration) const override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
};
