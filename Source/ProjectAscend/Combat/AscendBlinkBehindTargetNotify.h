#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AscendBlinkBehindTargetNotify.generated.h"

/** Timing marker for a DA-configured melee reposition. It owns no distance or target policy. */
UCLASS(meta=(DisplayName="Ascend Blink Behind Locked Target"))
class PROJECTASCEND_API UAscendBlinkBehindTargetNotify : public UAnimNotify
{
	GENERATED_BODY()
public:
	virtual void Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& Reference) override;
	virtual void BranchingPointNotify(FBranchingPointNotifyPayload& Payload) override;
};
