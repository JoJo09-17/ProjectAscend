#pragma once
#include "Combat/AscendMeleeWindow.h"
#include "AscendFighterSkillWindow.generated.h"

/** Branching hit window for rapid skill punches, guarded against retired montage instances. */
UCLASS(meta=(DisplayName="Ascend Fighter Skill Hit Window"))
class PROJECTASCEND_API UAscendFighterSkillWindow : public UAscendMeleeWindow
{
    GENERATED_BODY()
public:
    UAscendFighterSkillWindow();
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
    virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
};
