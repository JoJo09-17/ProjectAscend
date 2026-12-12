#include "Combat/Elements/AscendElementTravelSubsystem.h"

void UAscendElementTravelSubsystem::SaveState(EAscendElement Element, const TMap<EAscendElement, float>& Affinities)
{
	if (static_cast<uint8>(Element) > static_cast<uint8>(EAscendElement::Earth)) return;
	SelectedElement = Element;
	SavedAffinities.Reset();
	for (const auto& Pair : Affinities)
	{
		if (Pair.Key != EAscendElement::None && static_cast<uint8>(Pair.Key) <= static_cast<uint8>(EAscendElement::Earth) && FMath::IsFinite(Pair.Value))
			SavedAffinities.Add(Pair.Key, FMath::Clamp(Pair.Value, 0.f, 100.f));
	}
	bHasState = true; // None is an explicit selection too; it must replace an earlier element.
}

bool UAscendElementTravelSubsystem::GetState(EAscendElement& OutElement, TMap<EAscendElement, float>& OutAffinities) const
{
	if (!bHasState) return false;
	OutElement = SelectedElement;
	OutAffinities = SavedAffinities;
	return true;
}
