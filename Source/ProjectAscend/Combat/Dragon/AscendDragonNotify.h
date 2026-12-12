#pragma once
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AscendDragonNotify.generated.h"

UENUM(BlueprintType)
enum class EAscendDragonEvent : uint8 { DamageOpen, DamageClose, Release, Roar, TakeOffSkill };

/** Branching points are checked against both the montage and its active instance. */
UCLASS(meta=(DisplayName="Dragon Combat Event"))
class PROJECTASCEND_API UAscendDragonNotify : public UAnimNotify
{
	GENERATED_BODY()
public:
	UAscendDragonNotify();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dragon") EAscendDragonEvent Event = EAscendDragonEvent::Release;
	virtual void BranchingPointNotify(FBranchingPointNotifyPayload& Payload) override;
};
