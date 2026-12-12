#pragma once
#include "Animation/AnimInstance.h"
#include "AscendDragonAnimInstance.generated.h"

UCLASS(Blueprintable)
class PROJECTASCEND_API UAscendDragonAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	UPROPERTY(BlueprintReadOnly, Category="Dragon") float ForwardSpeed = 0.f;
	UPROPERTY(BlueprintReadOnly, Category="Dragon") bool bFlying = false;
};
