#include "Combat/Dragon/AscendDragonAnimInstance.h"
#include "GameFramework/Pawn.h"
#include "Combat/Dragon/AscendElementalDragon.h"

void UAscendDragonAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (const APawn* Pawn = TryGetPawnOwner())
	{
		ForwardSpeed = FVector::DotProduct(Pawn->GetVelocity(), Pawn->GetActorForwardVector());
		if (const auto* Dragon = Cast<AAscendElementalDragon>(Pawn)) { bFlying = Dragon->bAirborne; }
	}
}
