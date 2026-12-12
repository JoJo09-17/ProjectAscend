#include "Combat/Emissary/AscendEmissaryAnimInstance.h"
#include "Combat/Emissary/AscendElementalEmissary.h"
void UAscendEmissaryAnimInstance::NativeUpdateAnimation(float Dt)
{
	Super::NativeUpdateAnimation(Dt);
	if (const auto* Enemy=Cast<AAscendElementalEmissary>(TryGetPawnOwner())) { Speed=Enemy->GetVelocity().Size2D(); State=Enemy->State; }
}
