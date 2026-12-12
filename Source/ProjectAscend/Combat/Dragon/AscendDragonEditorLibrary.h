#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Combat/Dragon/AscendDragonNotify.h"
#include "AscendDragonEditorLibrary.generated.h"
class UAnimBlueprint;
class UBlendSpace1D;
class UAnimSequence;
class UAnimMontage;

UCLASS()
class PROJECTASCEND_API UAscendDragonEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="Dragon|Editor") static bool SetActionTiming(UAnimMontage* Montage, float Time, EAscendDragonEvent Event);
	/** Creates the dragon's signed-speed locomotion -> full body montage slot graph. */
	UFUNCTION(BlueprintCallable, Category="Dragon|Editor") static bool BuildAnimation(UAnimBlueprint* Blueprint, UBlendSpace1D* Blend, const TArray<UAnimSequence*>& Sequences, const TArray<float>& Speeds);
	UFUNCTION(BlueprintCallable, Category="Dragon|Editor") static bool SetAttackTiming(UAnimMontage* Montage, float Open, float Close, bool bProjectile);
	/** Extends a freshly built ground graph with flight and a neck-only aerial attack slot. */
	UFUNCTION(BlueprintCallable, Category="Dragon|Editor") static bool AddFlightAnimation(UAnimBlueprint* Blueprint, UBlendSpace1D* FlightBlend, const TArray<UAnimSequence*>& Sequences);
};
