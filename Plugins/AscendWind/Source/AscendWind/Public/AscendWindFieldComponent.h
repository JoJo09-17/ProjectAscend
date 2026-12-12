#pragma once

#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "UObject/StrongObjectPtr.h"
#include "AscendWindFieldComponent.generated.h"

class UMeshComponent;
class UMaterialInterface;
class FObjectPreSaveContext;
class UTextureRenderTargetVolume;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UNiagaraComponent;
class UAscendWindNiagaraDataInterface;

/** Signed velocity volume in cm/s. One instance per local view is recommended. */
UCLASS(ClassGroup=(Wind), meta=(BlueprintSpawnableComponent))
class ASCENDWIND_API UAscendWindFieldComponent : public UPrimitiveComponent
{
    GENERATED_BODY()
public:
    UAscendWindFieldComponent();

    /** Each dimension is rounded up to a multiple of eight. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Grid") FIntVector GridResolution = FIntVector(32, 32, 16);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Grid") FVector WorldSize = FVector(3200, 3200, 3200);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Grid") FVector EnvironmentWind = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Simulation", meta=(ClampMin="0")) float Diffusivity = 30000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Follow") TObjectPtr<AActor> FollowActor;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Follow") bool bUseManualCenter = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Follow") FVector ManualCenter = FVector::ZeroVector;
    /** Preview placed wind fields in realtime editor viewports. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Preview") bool bPreviewInEditor = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Preview") bool bUpdatePreview = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Preview", meta=(ClampMin="1")) float PreviewVelocityScale = 1000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Preview") bool bPreviewMagnitude = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Consumers") TObjectPtr<UMaterialParameterCollection> CoordinateCollection;

    /** Stable export: never changes when RDG pass count changes. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Wind|Output") TObjectPtr<UTextureRenderTargetVolume> WindVolume;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Wind|Output") TObjectPtr<UTextureRenderTarget2D> SlicePreview;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Wind|Output") int32 LastMotorCount = 0;

    UFUNCTION(BlueprintCallable, Category="Wind") void SetFieldCenter(FVector Center);
    UFUNCTION(BlueprintCallable, Category="Wind") void SetFollowActor(AActor* Actor);
    UFUNCTION(BlueprintPure, Category="Wind") FVector GetGridMin() const { return GridMin; }
    UFUNCTION(BlueprintPure, Category="Wind") FVector GetGridSize() const { return WorldSize; }
    UFUNCTION(BlueprintPure, Category="Wind") UTextureRenderTargetVolume* GetWindVolume() const { return WindVolume; }
    UFUNCTION(BlueprintPure, Category="Wind") UTextureRenderTarget2D* GetSlicePreview() const { return SlicePreview; }
    UFUNCTION(BlueprintPure, Category="Wind") int32 GetLastMotorCount() const { return LastMotorCount; }
    /** Explicit editor/automation update; runtime calls this from TickComponent. */
    UFUNCTION(BlueprintCallable, Category="Wind") void UpdateFieldOnce(float DeltaTime);
    /** MID must expose a VolumeTexture parameter named WindVolume. */
    UFUNCTION(BlueprintCallable, Category="Wind|Consumers") void BindMaterial(UMaterialInstanceDynamic* Material, FName TextureParameter = TEXT("WindVolume"));
    /** Niagara user parameter User.WindField should be typed Ascend Wind Vector Field. */
    UFUNCTION(BlueprintCallable, Category="Wind|Consumers") void BindNiagara(UNiagaraComponent* Niagara);
    /** Find Niagara components that expose User.WindField, including components on ordinary actors. */
    void DiscoverNiagaraConsumers();
    /** Opt-in mesh materials exposing WindVolume; creates runtime-only MIDs. */
    UFUNCTION(BlueprintCallable, Category="Wind|Consumers") void DiscoverMaterialConsumers();
    UFUNCTION(BlueprintPure, Category="Wind|Consumers") bool IsNiagaraBound(const UNiagaraComponent* Niagara) const;
    /** MPC stores coordinates; MID or Niagara user parameter stores the texture. */
    UFUNCTION(BlueprintCallable, Category="Wind|Consumers") void UpdateMaterialCoordinates(UMaterialParameterCollection* Collection) const;

    virtual void OnRegister() override;
    virtual void OnUnregister() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual bool RequiresGameThreadEndOfFrameUpdates() const override { return true; }
    virtual FPrimitiveSceneProxy* CreateSceneProxy() override { return nullptr; }
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif
private:
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTargetVolume> ScratchVolume;
    UPROPERTY(Transient) TObjectPtr<UAscendWindNiagaraDataInterface> NiagaraInterface;
    struct FMaterialConsumer { TWeakObjectPtr<UMaterialInstanceDynamic> Material; FName TextureParameter; };
    TArray<FMaterialConsumer> MaterialConsumers;
    // Share only identical source interfaces within this field. Unique source MIDs
    // remain separate, preserving their per-component parameter overrides.
    UPROPERTY(Transient) TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInstanceDynamic>> SharedMaterialInstances;
    UMaterialInstanceDynamic* GetSharedMaterialInstance(UMaterialInterface* Source);

    TArray<TWeakObjectPtr<UNiagaraComponent>> NiagaraConsumers;
    float NiagaraDiscoveryElapsed = 0.f;
    FVector GridMin = FVector::ZeroVector;
    FVector PreviousCellSize = FVector::ZeroVector;
    bool bInitialized = false;
#if WITH_EDITOR
    struct FEditorPreviewMaterial
    {
        TWeakObjectPtr<UMeshComponent> Mesh;
        int32 Slot;
        TWeakObjectPtr<UMaterialInstanceDynamic> Preview;
        TStrongObjectPtr<UMaterialInterface> Original;
    };
    TArray<FEditorPreviewMaterial> EditorPreviewMaterials;
    void RestoreEditorPreviewMaterials();
    void OnEditorObjectPreSave(UObject* Object, FObjectPreSaveContext Context);
#endif
    void EnsureTargets();
    void SyncNiagaraInterface(UNiagaraComponent* Niagara) const;
    FVector ResolveCenter() const;
};
