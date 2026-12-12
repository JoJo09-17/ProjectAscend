#pragma once
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AscendEmissaryNotify.generated.h"
UENUM(BlueprintType)
enum class EAscendEmissaryEvent : uint8 { DamageOpen, DamageClose, CastStart, Release };
UCLASS(meta=(DisplayName="Emissary Combat Event"))
class PROJECTASCEND_API UAscendEmissaryNotify : public UAnimNotify
{
	GENERATED_BODY()
public:
	UAscendEmissaryNotify();
	UPROPERTY(EditAnywhere,BlueprintReadOnly) EAscendEmissaryEvent Event = EAscendEmissaryEvent::Release;
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(ClampMin="0")) int32 ReleaseIndex = 0;
	virtual void BranchingPointNotify(FBranchingPointNotifyPayload& Payload) override;
};
