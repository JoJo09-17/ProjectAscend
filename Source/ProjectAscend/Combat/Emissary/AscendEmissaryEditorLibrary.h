#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscendEmissaryEditorLibrary.generated.h"
class UAnimBlueprint;
class UBlendSpace1D;
class UAnimSequence;
class UAnimMontage;
UCLASS()
class PROJECTASCEND_API UAscendEmissaryEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable,Category="Emissary|Editor") static bool BuildAnimation(UAnimBlueprint* Blueprint,UBlendSpace1D* Blend,const TArray<UAnimSequence*>& Sequences,const TArray<float>& Speeds);
	/** A single montage keeps transitions contiguous and shares one notify identity. */
	UFUNCTION(BlueprintCallable,Category="Emissary|Editor") static bool BuildSpell(UAnimMontage* Montage,UAnimSequence* Ready,UAnimSequence* Cast,UAnimSequence* Channel,float ReadySeconds=.4f,float CastRate=1.4f,float ChannelRate=1.2f);
	UFUNCTION(BlueprintCallable,Category="Emissary|Editor") static bool SetTiming(UAnimMontage* Montage,bool bSpell,float Open,float Close,const TArray<float>& ReleaseTimes);
};
