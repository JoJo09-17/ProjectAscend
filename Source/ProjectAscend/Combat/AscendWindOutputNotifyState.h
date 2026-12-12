#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AscendWindOutputNotifyState.generated.h"

class UAscendWindMotorProfile;

/** Selects a response DA while continuous skeletal velocity sampling stays active. */
UCLASS(meta=(DisplayName="Ascend Wind Output"))
class PROJECTASCEND_API UAscendWindOutputNotifyState : public UAnimNotifyState
{
	GENERATED_BODY()
public:
	UAscendWindOutputNotifyState();
	/** Empty uses the character WindOutput DA's DefaultMotor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") TObjectPtr<UAscendWindMotorProfile> MotorProfile;
	virtual FString GetNotifyName_Implementation() const override;
	virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
	virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
};
