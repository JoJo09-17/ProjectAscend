#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendCompositionTypes.h"
#include "AscendCompositionActor.generated.h"
class UBoxComponent;
class UStaticMeshComponent;

UCLASS(BlueprintType)
class ASCENDCOMPOSITION_API AAscendCompositionActor : public AActor
{
    GENERATED_BODY()
public:
    AAscendCompositionActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Composition") TObjectPtr<UBoxComponent> Range;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Composition") TObjectPtr<UAscendCompositionPreset> Preset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Composition") int32 Seed = 184206;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Composition") bool bLockSeed = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Composition") bool bOverrideNaturalness = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Composition", meta=(ClampMin="0",ClampMax="1")) float Naturalness = .85f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Composition") bool bUseRules = true;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Records") TArray<FAscendCompositionRecord> Records;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Records") int32 ActiveRecord = INDEX_NONE;
    UPROPERTY() int32 NextRecordNumber = 1;
    UPROPERTY() bool bShowWorldPreview = true;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PreviewComponents;
    FTransform GetPlacementTransform() const;
    FBox GetLocalRange() const;
    FAscendCompositionRecord* GetActiveRecord();
    const FAscendCompositionRecord* GetActiveRecord() const;
    void RebuildPreview();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostRegisterAllComponents() override;
    virtual bool IsEditorOnly() const override { return true; }
#if WITH_EDITOR
    virtual void PostEditUndo() override;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif
private:
    bool bRebuildingPreview = false;
};
