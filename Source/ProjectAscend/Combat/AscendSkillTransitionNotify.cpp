#include "Combat/AscendSkillTransitionNotify.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
UAscendSkillTransitionNotify::UAscendSkillTransitionNotify() { bIsNativeBranchingPoint=true; }
void UAscendSkillTransitionNotify::BranchingPointNotify(FBranchingPointNotifyPayload& Payload)
{
    auto* Owner=Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    if (auto* Combat=Owner ? Owner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr)
    { Combat->AdvancePrimarySkillFromNotify(Payload.SequenceAsset,Payload.MontageInstanceID); }
}
