#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "AscendLevelVisuals.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;

/** Complete editable component settings, stored independently for each time of day. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendLightingPreset : public UDataAsset
{
    GENERATED_BODY()
public:
    UAscendLightingPreset();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
    FText DisplayName;

    UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category="Lighting", meta=(ShowOnlyInnerProperties))
    TObjectPtr<UDirectionalLightComponent> DirectionalLight;

    UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category="Lighting", meta=(ShowOnlyInnerProperties))
    TObjectPtr<USkyLightComponent> SkyLight;

    UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category="Lighting", meta=(ShowOnlyInnerProperties))
    TObjectPtr<UExponentialHeightFogComponent> HeightFog;

    UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category="Lighting", meta=(ShowOnlyInnerProperties))
    TObjectPtr<UPostProcessComponent> PostProcess;

#if WITH_EDITOR
    virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& Event) override;
#endif
};

/** Native parent of LevelVisuals. Reuses its existing Blueprint lighting components. */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendLevelVisuals : public AActor
{
    GENERATED_BODY()
public:
    /** List order defines the time index: 0 = Night, 1 = Day. Extend with more DAs. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time of Day")
    TArray<TObjectPtr<UAscendLightingPreset>> DAList;

    /** Changing this in Details immediately previews the selected preset. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time of Day", meta=(ClampMin="0"))
    int32 TimeIndex = 0;

    /** Invalid or empty slots leave the active lighting and index unchanged. */
    UFUNCTION(BlueprintCallable, Category="Time of Day")
    bool SetTimeIndex(int32 Index);

    UFUNCTION(BlueprintCallable, CallInEditor, Category="Time of Day")
    bool ApplyLighting();

    /** Save the current component values into the selected DA (editor only). */
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Time of Day")
    void CaptureCurrentLighting();

    virtual void OnConstruction(const FTransform& Transform) override;
protected:
    virtual void BeginPlay() override;
};
