#pragma once
#include "Animation/AnimInstance.h"
#include "Combat/Emissary/AscendEmissaryProfile.h"
#include "AscendEmissaryAnimInstance.generated.h"
UCLASS(Transient,Blueprintable)
class PROJECTASCEND_API UAscendEmissaryAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	virtual void NativeUpdateAnimation(float Dt) override;
	UPROPERTY(BlueprintReadOnly,Category="Emissary") float Speed = 0.f;
	UPROPERTY(BlueprintReadOnly,Category="Emissary") EAscendEmissaryState State = EAscendEmissaryState::Idle;
};
