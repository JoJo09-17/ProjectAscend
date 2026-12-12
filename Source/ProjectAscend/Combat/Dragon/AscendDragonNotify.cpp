#include "Combat/Dragon/AscendDragonNotify.h"
#include "Combat/Dragon/AscendElementalDragon.h"
#include "Components/SkeletalMeshComponent.h"

UAscendDragonNotify::UAscendDragonNotify() { bIsNativeBranchingPoint = true; }
void UAscendDragonNotify::BranchingPointNotify(FBranchingPointNotifyPayload& Payload)
{
	if (auto* Dragon = Payload.SkelMeshComponent ? Cast<AAscendElementalDragon>(Payload.SkelMeshComponent->GetOwner()) : nullptr)
	{
		Dragon->HandleCombatNotify(Payload.SequenceAsset, Payload.MontageInstanceID, Event);
	}
}
