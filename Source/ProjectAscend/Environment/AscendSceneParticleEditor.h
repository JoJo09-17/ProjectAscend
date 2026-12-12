#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscendSceneParticleEditor.generated.h"
class UNiagaraSystem;
UCLASS()
class PROJECTASCEND_API UAscendSceneParticleEditor : public UBlueprintFunctionLibrary
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable, Category="Scene FX|Editor") static UNiagaraSystem* BuildSourceSystem();
};
