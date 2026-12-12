#include "Combat/Emissary/AscendEmissaryNotify.h"
#include "Combat/Emissary/AscendElementalEmissary.h"
#include "Components/SkeletalMeshComponent.h"
UAscendEmissaryNotify::UAscendEmissaryNotify() { bIsNativeBranchingPoint=true; }
void UAscendEmissaryNotify::BranchingPointNotify(FBranchingPointNotifyPayload& Payload)
{
	if (auto* Enemy=Payload.SkelMeshComponent ? Cast<AAscendElementalEmissary>(Payload.SkelMeshComponent->GetOwner()) : nullptr)
	{ Enemy->HandleCombatNotify(Payload.SequenceAsset,Payload.MontageInstanceID,Event,ReleaseIndex); }
}
