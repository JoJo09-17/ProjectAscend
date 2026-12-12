#include "Combat/AscendFighterSkillWindow.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

UAscendFighterSkillWindow::UAscendFighterSkillWindow() { bIsNativeBranchingPoint=true; }
void UAscendFighterSkillWindow::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
    auto* Owner=Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    auto* Combat=Owner ? Owner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
    if (Combat && Combat->AcceptsMeleeMontageInstance(Payload.SequenceAsset,Payload.MontageInstanceID)) { Combat->BeginDamageWindow(this); }
}
void UAscendFighterSkillWindow::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload)
{
    auto* Owner=Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    auto* Combat=Owner ? Owner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
    if (Combat && Combat->AcceptsMeleeMontageInstance(Payload.SequenceAsset,Payload.MontageInstanceID)) { Combat->EndDamageWindow(this); }
}
