#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscendCompositionEditorLibrary.generated.h"
class AAscendCompositionActor;

UCLASS()
class ASCENDCOMPOSITIONEDITOR_API UAscendCompositionEditorLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Composition") static void OpenWorkbench();
    UFUNCTION(BlueprintCallable, Category="Composition") static AAscendCompositionActor* CreateComposition();
    UFUNCTION(BlueprintCallable, Category="Composition") static bool Generate(AAscendCompositionActor* Actor, FString& Message);
    UFUNCTION(BlueprintCallable, Category="Composition") static bool Randomize(AAscendCompositionActor* Actor, FString& Message);
    UFUNCTION(BlueprintCallable, Category="Composition") static bool SelectRecord(AAscendCompositionActor* Actor, int32 Index);
    UFUNCTION(BlueprintCallable, Category="Composition") static bool DeleteRecord(AAscendCompositionActor* Actor);
    UFUNCTION(BlueprintCallable, Category="Composition") static bool Bake(AAscendCompositionActor* Actor, FString& Message);
    // Explicitly refresh appearance snapshots without changing record placement or shared meshes.
    UFUNCTION(BlueprintCallable, Category="Composition") static bool RefreshMaterialOverrides(AAscendCompositionActor* Actor, FString& Message);
    UFUNCTION(BlueprintCallable, Category="Composition") static bool ExportJson(AAscendCompositionActor* Actor, const FString& FilePath, FString& Message);
    UFUNCTION(BlueprintCallable, Category="Composition") static bool ImportJson(AAscendCompositionActor* Actor, const FString& FilePath, FString& Message);
};
