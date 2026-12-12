#include "Combat/AscendBlinkBehindTargetNotify.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UAscendBlinkBehindTargetNotify::Notify(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& Reference)
{
	Super::Notify(Mesh,Animation,Reference);
	if (auto* Combat=Mesh && Mesh->GetOwner() ? Mesh->GetOwner()->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr)
	{ Combat->BlinkBehindLockedTarget(Animation); }
}

void UAscendBlinkBehindTargetNotify::BranchingPointNotify(FBranchingPointNotifyPayload& Payload)
{
	const auto* Owner=Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
	if (auto* Combat=Owner ? Owner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr)
	{
		if (Combat->AcceptsMeleeMontageInstance(Payload.SequenceAsset,Payload.MontageInstanceID))
		{ Combat->BlinkBehindLockedTarget(Payload.SequenceAsset); }
	}
}
