#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "EditorSubsystem.h"
#include "Materials/AscendMaterialController.h"
#include "UObject/WeakObjectPtr.h"
#include "AscendMaterialPreviewSubsystem.generated.h"

class UAscendMaterialControllerComponent;
class UMeshComponent;

/**
 * Snaps a MID overlay onto the model clicked in the level viewport and plays a
 * MaterialController asset on it, so an effect can be tuned against real level geometry
 * without entering PIE.
 *
 * The flow is deliberately three steps: PreviewOnSelectedActor-style arming puts the
 * subsystem in snap mode, the next viewport click binds that model and replaces its material
 * slots with private MIDs, and playing the effect writes the asset's parameters onto them.
 * The private MIDs live on an ownerless, transient component, so no actor joins the level,
 * nothing is saved, and the previewed map is never pinned by a reference.
 */
UCLASS()
class PROJECTASCEND_API UAscendMaterialPreviewSubsystem : public UEditorSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Which mesh the overlay is bound to, or null when nothing is bound. */
	UFUNCTION(BlueprintPure, Category = "Ascend|Material Preview")
	UMeshComponent* GetPreviewTarget() const;

	/** The asset bound to the preview, or null. */
	UFUNCTION(BlueprintPure, Category = "Ascend|Material Preview")
	UAscendMaterialController* GetPreviewAsset() const;

	/** Binds an asset and arms snap mode. Null also stops any playing effect. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Material Preview")
	void SetPreviewAsset(UAscendMaterialController* Controller);

	/** True after Preview was pressed and before a model has been clicked. */
	UFUNCTION(BlueprintPure, Category = "Ascend|Material Preview")
	bool IsWaitingForSelection() const { return bWaitingForSelection; }

	/**
	 * Snaps onto whatever the viewport has selected right now. Returns false when there is
	 * nothing usable selected, which keeps snap mode armed for the next click.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Material Preview")
	bool SnapPreviewToSelection();

	/** Explicitly binds a mesh: builds the overlay, but does not play the effect yet. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Material Preview")
	void BindPreviewMesh(UMeshComponent* Mesh);

	/** Starts the effect, once or looping per the asset. Requires a bound mesh. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Material Preview")
	bool PlayPreviewEffect(UAscendMaterialController* Controller);

	/** Chooses once or loop for the next Add Effect on the bound asset. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Material Preview")
	void SetPreviewPlayback(EAscendMaterialPlayback Playback);

	UFUNCTION(BlueprintPure, Category = "Ascend|Material Preview")
	EAscendMaterialPlayback GetPreviewPlayback() const;

	/** Stops playback but keeps the overlay bound, ready for another Add Effect. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Material Preview")
	void StopPreviewEffect();

	UFUNCTION(BlueprintPure, Category = "Ascend|Material Preview")
	bool IsEffectPlaying() const { return PreviewHandle != 0; }

	/** Puts the original materials back, destroys the private component and disarms. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Material Preview")
	void ClearPreview();

	/** Off stops following viewport clicks; the bound overlay stays as it is. */
	UFUNCTION(BlueprintCallable, Category = "Ascend|Material Preview")
	void SetPreviewFollowsSelection(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Ascend|Material Preview")
	bool DoesPreviewFollowSelection() const { return bPreviewFollowsSelection; }

	/** True when this exact asset is what the preview is bound to. */
	bool IsPreviewing(const UAscendMaterialController* Controller) const;

	/** Re-writes the bound layer after an editor-side parameter or curve change. */
	void RefreshPreview(const UAscendMaterialController* Controller);

#if WITH_EDITORONLY_DATA
	/** Diagnostics: ticks seen by the preview driver, and the last delta it received. */
	UPROPERTY(VisibleAnywhere, Category = "Ascend|Material Preview")
	int32 PreviewTickCount = 0;
	UPROPERTY(VisibleAnywhere, Category = "Ascend|Material Preview")
	float PreviewLastDelta = 0.0f;
#endif

private:
	void HandleSelectionChanged(UObject* NewSelection);
	void HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent);
	void HandlePrePIE(bool bIsSimulating);
	void HandleMapOpened(const FString& Filename, bool bAsTemplate);

	/**
	 * Rewrites the bound layer every frame. Curve keyframe drags never reach the asset's own
	 * edit hooks, and the ownerless preview component does not tick, so the subsystem drives
	 * the live refresh itself.
	 */
	bool TickPreview(float DeltaTime);

	/** Binds the component the viewport click landed on, preferring a skeletal mesh. */
	UMeshComponent* ResolveSelectedMesh() const;

	/** Puts the bound mesh's original materials back, keeping the private component alive. */
	void RestoreBoundMesh();

	/** Starts a fresh layer for the bound asset, which is the whole overlay while it plays. */
	void StartEffectLayer(UAscendMaterialControllerComponent& Preview);

	/** Creates or reuses the ownerless component that owns the private MIDs. */
	UAscendMaterialControllerComponent* EnsurePreviewComponent(UMeshComponent* Mesh);

	void DestroyPreviewComponent();

	/**
	 * Owns the private MIDs. Deliberately not an actor: it is created as a transient,
	 * ownerless component, so it never joins a level, never shows in the outliner, and
	 * never pins the map it is previewing.
	 */
	UPROPERTY(Transient) TObjectPtr<UAscendMaterialControllerComponent> PreviewComponent;

	UPROPERTY(Transient) TObjectPtr<UAscendMaterialController> PreviewAsset;

	TWeakObjectPtr<UMeshComponent> PreviewTarget;

	int32 PreviewHandle = 0;
	bool bPreviewFollowsSelection = true;
	/** Set by SetPreviewAsset, cleared when the snap finds a model. */
	bool bWaitingForSelection = false;
	/** Overrides the bound asset's Playback for the next Add Effect. */
	bool bPlaybackOverridden = false;
	EAscendMaterialPlayback OverriddenPlayback = EAscendMaterialPlayback::Once;
	FTSTicker::FDelegateHandle PreviewTickerHandle;
};