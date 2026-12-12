#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscendFoliageNiagaraEditorLibrary.generated.h"

class UNiagaraSystem;

/** Builds isolated SkyCity foliage effects from the authored DevelopmentMap leaf effect. */
UCLASS()
class PROJECTASCEND_API UAscendFoliageNiagaraEditorLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** Idempotent authoring pass. Source NS_Leaf is never changed; returns build/compile diagnostics. */
    UFUNCTION(BlueprintCallable, Category="Ascend|Foliage|Editor")
    static TArray<FString> BuildFoliageSystems();

    /** Read-only diagnostics: exposed parameters, renderers and compile results of each script. */
    UFUNCTION(BlueprintCallable, Category="Ascend|Foliage|Editor")
    static TArray<FString> DescribeFoliageSystem(UNiagaraSystem* System);
};
