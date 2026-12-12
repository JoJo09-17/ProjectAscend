#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscendWindNiagaraEditorLibrary.generated.h"

class UNiagaraScript;
class UNiagaraSystem;

/** Editor authoring tools for the reusable GPU wind-field Niagara module. */
UCLASS()
class ASCENDWINDEDITOR_API UAscendWindNiagaraEditorLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Ascend|Fin Prototype")
    static UNiagaraScript* BuildMeshLaunchModule(UNiagaraSystem* System, UTextureRenderTarget2D* Target);
    UFUNCTION(BlueprintCallable, Category="Ascend|Fin Prototype")
    static bool ConfigureFinPreview(UNiagaraSystem* System, UTextureRenderTarget2D* Target);

    UFUNCTION(BlueprintCallable, Category="Ascend|Wind|Editor")
    static UNiagaraScript* BuildWindForceModule();

    UFUNCTION(BlueprintCallable, Category="Ascend|Wind|Editor")
    static int32 AddWindForceModule(UNiagaraSystem* System);

    UFUNCTION(BlueprintCallable, Category="Ascend|Wind|Editor")
    static TArray<FString> CompileWindSystem(UNiagaraSystem* System);
};


