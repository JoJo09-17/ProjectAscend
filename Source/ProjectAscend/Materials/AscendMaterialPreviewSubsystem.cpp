#include "Materials/AscendMaterialPreviewSubsystem.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Editor.h"
#include "Selection.h"

namespace
{
	/** Component the snap prefers when a click lands on an actor that owns several meshes. */
	UMeshComponent* PickPreviewMesh(AActor* Actor)
	{
		if (!IsValid(Actor)) { return nullptr; }
		if (USkeletalMeshComponent* Skeletal = Actor->FindComponentByClass<USkeletalMeshComponent>())
		{
			if (Skeletal->GetNumMaterials() > 0) { return Skeletal; }
		}
		TInlineComponentArray<UMeshComponent*> Meshes(Actor);
		for (UMeshComponent* Mesh : Meshes)
		{
			if (IsValid(Mesh) && Mesh->GetNumMaterials() > 0) { return Mesh; }
		}
		return nullptr;
	}
}

void UAscendMaterialPreviewSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	USelection::SelectionChangedEvent.AddUObject(this, &UAscendMaterialPreviewSubsystem::HandleSelectionChanged);
	// UObject::PostEditChangeProperty feeds this global hook, so Data Asset edits reach us.
	FCoreUObjectDelegates::OnObjectPropertyChanged.AddUObject(this, &UAscendMaterialPreviewSubsystem::HandleObjectPropertyChanged);
	FEditorDelegates::PrePIEEnded.AddUObject(this, &UAscendMaterialPreviewSubsystem::HandlePrePIE);
	FEditorDelegates::OnMapOpened.AddUObject(this, &UAscendMaterialPreviewSubsystem::HandleMapOpened);
	PreviewTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UAscendMaterialPreviewSubsystem::TickPreview));
}

void UAscendMaterialPreviewSubsystem::Deinitialize()
{
	// Restore the mesh while the editor world still exists; a dropped MID overlay would
	// otherwise leave the level viewport showing preview materials.
	ClearPreview();
	FTSTicker::GetCoreTicker().RemoveTicker(PreviewTickerHandle);
	USelection::SelectionChangedEvent.RemoveAll(this);
	FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
	FEditorDelegates::PrePIEEnded.RemoveAll(this);
	FEditorDelegates::OnMapOpened.RemoveAll(this);
	Super::Deinitialize();
}

UMeshComponent* UAscendMaterialPreviewSubsystem::GetPreviewTarget() const
{
	return PreviewTarget.Get();
}

UAscendMaterialController* UAscendMaterialPreviewSubsystem::GetPreviewAsset() const
{
	return PreviewAsset;
}

bool UAscendMaterialPreviewSubsystem::IsPreviewing(const UAscendMaterialController* Controller) const
{
	return Controller != nullptr && PreviewAsset == Controller;
}

void UAscendMaterialPreviewSubsystem::SetPreviewFollowsSelection(bool bEnabled)
{
	bPreviewFollowsSelection = bEnabled;
}

void UAscendMaterialPreviewSubsystem::SetPreviewAsset(UAscendMaterialController* Controller)
{
	if (!IsValid(Controller))
	{
		ClearPreview();
		PreviewAsset = nullptr;
		return;
	}
	PreviewAsset = Controller;
	// Snap mode: the next viewport click binds the model and overlays its materials.
	bWaitingForSelection = true;
}

bool UAscendMaterialPreviewSubsystem::SnapPreviewToSelection()
{
	if (!PreviewAsset)
	{
		UE_LOG(LogTemp, Warning, TEXT("Material preview: press Preview on a MaterialController asset first."));
		return false;
	}
	UMeshComponent* Mesh = ResolveSelectedMesh();
	if (!Mesh) { return false; }
	BindPreviewMesh(Mesh);
	return PreviewTarget.IsValid();
}

void UAscendMaterialPreviewSubsystem::BindPreviewMesh(UMeshComponent* Mesh)
{
	if (!IsValid(Mesh)) { return; }
	// Rebinding the same mesh keeps its existing private MIDs; reinitializing would throw
	// away parameters every time the overlay is refreshed.
	if (PreviewTarget.Get() != Mesh)
	{
		RestoreBoundMesh();
		PreviewTarget = Mesh;
	}
	bWaitingForSelection = false;
	// The overlay alone does not animate anything: the effect starts with Add Effect.
	UAscendMaterialControllerComponent* Preview = EnsurePreviewComponent(Mesh);
	if (!Preview)
	{
		UE_LOG(LogTemp, Warning, TEXT("Material preview: %s exposes no material that can be instanced."), *Mesh->GetName());
		return;
	}
	Preview->RefreshActiveParameters();
	UE_LOG(LogTemp, Log, TEXT("Material preview: %s bound to %s. Add Effect starts it."), *PreviewAsset->GetName(), *Mesh->GetName());
}

bool UAscendMaterialPreviewSubsystem::PlayPreviewEffect(UAscendMaterialController* Controller)
{
	if (IsValid(Controller)) { PreviewAsset = Controller; }
	if (!PreviewAsset)
	{
		UE_LOG(LogTemp, Warning, TEXT("Material preview: press Preview on a MaterialController asset first."));
		return false;
	}
	if (!PreviewTarget.IsValid())
	{
		// Convenience: Add Effect with a model already selected binds it on the spot.
		if (!SnapPreviewToSelection())
		{
			UE_LOG(LogTemp, Warning, TEXT("Material preview: click a model in the level viewport first, then Add Effect."));
			return false;
		}
	}
	UAscendMaterialControllerComponent* Preview = EnsurePreviewComponent(nullptr);
	if (!Preview) { return false; }
	bWaitingForSelection = false;
	StartEffectLayer(*Preview);
	return PreviewHandle != 0;
}

void UAscendMaterialPreviewSubsystem::SetPreviewPlayback(EAscendMaterialPlayback Playback)
{
	bPlaybackOverridden = true;
	OverriddenPlayback = Playback;
}

EAscendMaterialPlayback UAscendMaterialPreviewSubsystem::GetPreviewPlayback() const
{
	if (bPlaybackOverridden) { return OverriddenPlayback; }
	return PreviewAsset ? PreviewAsset->Playback : EAscendMaterialPlayback::Once;
}

void UAscendMaterialPreviewSubsystem::StartEffectLayer(UAscendMaterialControllerComponent& Preview)
{
	// Drop the previous layer, so a second Add Effect restarts the same effect rather than
	// stacking a copy of it.
	if (PreviewHandle != 0) { Preview.RemoveController(PreviewHandle); }
	PreviewHandle = 0;
	if (!PreviewAsset) { return; }
	const bool bLoop = GetPreviewPlayback() == EAscendMaterialPlayback::Loop;
	PreviewHandle = Preview.ApplyController(PreviewAsset, /*DurationOverride=*/-1.0f, bLoop);
	if (PreviewHandle == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Material preview: %s has no material slot the controller can drive."), *Preview.GetName());
		return;
	}
	Preview.RefreshActiveParameters();
	UE_LOG(LogTemp, Log, TEXT("Material preview: playing %s (%s)."), *PreviewAsset->GetName(),
		bLoop ? TEXT("loop") : TEXT("once"));
}

void UAscendMaterialPreviewSubsystem::StopPreviewEffect()
{
	if (!PreviewComponent || PreviewHandle == 0) { return; }
	PreviewComponent->RemoveController(PreviewHandle);
	PreviewHandle = 0;
	// The overlay returns to the asset's values at time zero, ready for another Add Effect.
	PreviewComponent->RefreshActiveParameters();
}

void UAscendMaterialPreviewSubsystem::HandleSelectionChanged(UObject* NewSelection)
{
	if (!bPreviewFollowsSelection || !GEditor) { return; }
	// Nothing happens until Preview arms the snap, so selecting models to edit the level
	// never touches their materials.
	if (!bWaitingForSelection) { return; }
	SnapPreviewToSelection();
}

void UAscendMaterialPreviewSubsystem::HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent)
{
	// Only the bound asset can change what is currently on screen.
	if (const UAscendMaterialController* Controller = Cast<UAscendMaterialController>(Object))
	{
		RefreshPreview(Controller);
	}
}

void UAscendMaterialPreviewSubsystem::HandlePrePIE(bool bIsSimulating)
{
	// The private MIDs belong to an editor-only component; clear them first so the level
	// mesh already shows its own materials when the session starts.
	ClearPreview();
}

void UAscendMaterialPreviewSubsystem::HandleMapOpened(const FString& Filename, bool bAsTemplate)
{
	ClearPreview();
}

UMeshComponent* UAscendMaterialPreviewSubsystem::ResolveSelectedMesh() const
{
	if (!GEditor) { return nullptr; }
	// A viewport click selects the component under the cursor; take the first mesh one.
	if (USelection* Components = GEditor->GetSelectedComponents())
	{
		for (FSelectionIterator It(*Components); It; ++It)
		{
			UMeshComponent* Mesh = Cast<UMeshComponent>(*It);
			if (Mesh && Mesh != PreviewTarget.Get() && Mesh->GetNumMaterials() > 0) { return Mesh; }
		}
	}
	// Component selection is optional, so fall back to the actor level selection.
	if (USelection* Actors = GEditor->GetSelectedActors())
	{
		for (FSelectionIterator It(*Actors); It; ++It)
		{
			UMeshComponent* Mesh = PickPreviewMesh(Cast<AActor>(*It));
			if (Mesh && Mesh != PreviewTarget.Get()) { return Mesh; }
		}
	}
	return nullptr;
}

void UAscendMaterialPreviewSubsystem::RefreshPreview(const UAscendMaterialController* Controller)
{
	if (!IsPreviewing(Controller) || !PreviewTarget.IsValid()) { return; }
	// Only resample; the layer and its private MIDs stay as they are. Re-applying here would
	// restart a once-effect on every keystroke.
	if (PreviewComponent) { PreviewComponent->RefreshActiveParameters(); }
}

void UAscendMaterialPreviewSubsystem::RestoreBoundMesh()
{
	// Safe without a mesh: this only reaches for an already created component.
	if (PreviewComponent)
	{
		PreviewComponent->RestoreOriginalMaterials();
	}
	PreviewHandle = 0;
	PreviewTarget.Reset();
}

UAscendMaterialControllerComponent* UAscendMaterialPreviewSubsystem::EnsurePreviewComponent(UMeshComponent* Mesh)
{
	if (!PreviewComponent)
	{
		if (!Mesh) { return nullptr; }
		UWorld* World = Mesh->GetWorld();
		if (!World) { return nullptr; }
		// Ownerless on purpose: with no actor and no level membership there is nothing to
		// save, nothing to show in the outliner, and nothing pinning the map it previews.
		// It borrows the mesh's world only to resolve materials and parameters, and its
		// playback is driven by this subsystem's ticker rather than by component tick.
		PreviewComponent = NewObject<UAscendMaterialControllerComponent>(GetTransientPackage(), NAME_None, RF_Transient);
		PreviewComponent->RegisterComponentWithWorld(World);
		PreviewComponent->SetExternallyDrivenPlayback(true);
	}
	if (Mesh && !PreviewComponent->InitializeMaterials(Mesh))
	{
		UE_LOG(LogTemp, Warning, TEXT("Material preview: %s exposes no material that can be instanced."), *Mesh->GetName());
		return nullptr;
	}
	return PreviewComponent;
}

void UAscendMaterialPreviewSubsystem::DestroyPreviewComponent()
{
	RestoreBoundMesh();
	if (PreviewComponent)
	{
		PreviewComponent->UnregisterComponent();
		// Drop our reference and let GC reclaim it. Marking it garbage here would leave a
		// zombie in the member: a later preview would reuse the stale component and skip
		// building fresh MIDs, so the mesh would never get its own materials back.
		PreviewComponent = nullptr;
	}
	PreviewTarget.Reset();
	PreviewHandle = 0;
}

void UAscendMaterialPreviewSubsystem::ClearPreview()
{
	DestroyPreviewComponent();
	bWaitingForSelection = false;
	// PreviewAsset deliberately survives: pressing Preview again reuses the same asset.
}

bool UAscendMaterialPreviewSubsystem::TickPreview(float DeltaTime)
{
#if WITH_EDITORONLY_DATA
	++PreviewTickCount;
	PreviewLastDelta = DeltaTime;
#endif
	// The overlay exists only between a bind and a clear, so this costs nothing otherwise.
	if (!PreviewTarget.IsValid() || !PreviewComponent) { return true; }
	// The subsystem drives playback: an ownerless editor component is not reliably ticked,
	// and this also keeps a playing layer resampling after a curve edit that never notified.
	PreviewComponent->AdvanceControllers(DeltaTime);
	PreviewComponent->RefreshActiveParameters();
	return true;
}
