#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AscendMaterialControllerComponent.generated.h"

class UAscendMaterialController;
class UMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

USTRUCT()
struct FAscendActiveMaterialController
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<UAscendMaterialController> Controller;
	int32 Handle = 0;
	float RemainingTime = 0.0f;
	/** Seconds spent playing, used to sample the asset's curves. */
	float ElapsedTime = 0.0f;
	/** Lifetime this layer actually runs for, which a preview may override. */
	float Duration = 0.0f;
	bool bTimed = false;
	/** Restart at the end of Duration instead of being removed. */
	bool bLoop = false;
	/**
	 * Resample every frame instead of only while a timed effect plays. Needed by any layer
	 * whose parameters sample a curve.
	 */
	bool bResample = false;
};

/** Owns private MIDs and composes DA effects. Runtime state never lives in the DA. */
UCLASS(ClassGroup = (Ascend), meta = (BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendMaterialControllerComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UAscendMaterialControllerComponent();

	/** Rebind after replacing a mesh/material loadout. Restores the old mesh first. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	bool InitializeMaterials(UMeshComponent* Mesh);

	/**
	 * Returns a removal handle, or zero on failure. Reapplying creates a new layer.
	 * DurationOverride below zero uses the asset Duration; zero makes this layer persist,
	 * which is what the editor preview wants so a validation effect cannot fade away.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	int32 ApplyController(UAscendMaterialController* Controller, float DurationOverride = -1.0f, bool bLoop = false);

	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	bool RemoveController(int32 Handle);

	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	void RemoveControllersByAsset(UAscendMaterialController* Controller);

	/** Removes effects but retains the reusable private MIDs. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	void ClearControllers();

	/** Removes effects and puts the original materials back. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	void RestoreOriginalMaterials();

	/**
	 * Advances every playing layer's playhead and drops the ones that finished. The owner's
	 * own tick calls this; a tool that wants to drive playback itself (the editor preview's
	 * ticker) calls it instead of relying on component tick.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	void AdvanceControllers(float DeltaTime);

	/**
	 * Writes every active effect onto the private MIDs right now. Timed and curved effects
	 * also do this from their tick; call it to refresh immediately after changing an asset.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	void RefreshActiveParameters();

	/**
	 * Hands the playhead over to an external driver: layers stop being advanced by the
	 * component's own tick, and the driver calls AdvanceControllers each frame instead.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Materials")
	void SetExternallyDrivenPlayback(bool bEnabled) { bExternallyDriven = bEnabled; UpdateTickEnabled(); }

	UFUNCTION(BlueprintPure, Category = "Ascend|Materials")
	int32 GetActiveControllerCount() const { return ActiveControllers.Num(); }

	UFUNCTION(BlueprintPure, Category = "Ascend|Materials")
	UMaterialInstanceDynamic* GetDynamicMaterial(int32 Slot) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	void RebuildParameters();
	void UpdateTickEnabled();
	UPROPERTY(Transient) TObjectPtr<UMeshComponent> TargetMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> OriginalMaterials;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;
	UPROPERTY(Transient) TArray<FAscendActiveMaterialController> ActiveControllers;
	/** True when a tool drives playback instead of this component's own tick. */
	bool bExternallyDriven = false;
	int32 NextHandle = 1;
};
