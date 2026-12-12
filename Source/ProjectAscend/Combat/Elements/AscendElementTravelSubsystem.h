#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendElementTravelSubsystem.generated.h"

/** Single-player session selection. Survives OpenLevel, but not a new game/PIE session. */
UCLASS()
class PROJECTASCEND_API UAscendElementTravelSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	void SaveState(EAscendElement Element, const TMap<EAscendElement, float>& Affinities);
	bool GetState(EAscendElement& OutElement, TMap<EAscendElement, float>& OutAffinities) const;
private:
	UPROPERTY(Transient) bool bHasState = false;
	UPROPERTY(Transient) EAscendElement SelectedElement = EAscendElement::None;
	UPROPERTY(Transient) TMap<EAscendElement, float> SavedAffinities;
};
