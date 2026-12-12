#pragma once
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AscendSkillTransitionNotify.generated.h"

/** Branching-point handoff for short skill entries; survives frames spanning the clip end. */
UCLASS(meta=(DisplayName="Ascend Skill Transition"))
class PROJECTASCEND_API UAscendSkillTransitionNotify : public UAnimNotify
{
    GENERATED_BODY()
public:
    UAscendSkillTransitionNotify();
    virtual void BranchingPointNotify(FBranchingPointNotifyPayload& Payload) override;
};
