#include "Player/AscendPlayerController.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Combat/Elements/AscendElementCrystal.h"

bool AAscendPlayerController::TryInteractWithElementCrystal()
{
	if (IsPaused()) { return false; }
	auto* Hero = Cast<AAscendPlayerCharacter>(GetPawn());
	auto* Crystal = AAscendElementCrystal::FindNearest(Hero);
	if (!Crystal) { return false; }
	if (HasAuthority()) { Crystal->TryInteract(Hero); }
	else { ServerInteractWithElementCrystal(Crystal); }
	// Consume A even when combat state rejects selection; never turn failed interaction into jump.
	return true;
}

void AAscendPlayerController::ServerInteractWithElementCrystal_Implementation(AAscendElementCrystal* Crystal)
{
	auto* Hero = Cast<AAscendPlayerCharacter>(GetPawn());
	if (!IsPaused() && IsValid(Crystal) && Crystal==AAscendElementCrystal::FindNearest(Hero))
	{
		Crystal->TryInteract(Hero);
	}
}
