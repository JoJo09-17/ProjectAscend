#include "Materials/AscendMaterialControllerComponent.h"
#include "Materials/AscendMaterialController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Texture.h"
#include "GameFramework/Character.h"

namespace
{
	/** Only bind parameters the parent material actually exposes, to avoid log spam. */
	bool SetTextureParameterIfPresent(UMaterialInterface* Material, UMaterialInstanceDynamic& Dynamic, FName Name, UTexture* Value)
	{
		if (!Material || Name.IsNone()) { return false; }
		UTexture* Existing = nullptr;
		if (!Material->GetTextureParameterValue(FMaterialParameterInfo(Name), Existing)) { return false; }
		Dynamic.SetTextureParameterValue(Name, Value);
		return true;
	}
}

UAscendMaterialControllerComponent::UAscendMaterialControllerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

bool UAscendMaterialControllerComponent::InitializeMaterials(UMeshComponent* Mesh)
{
	RestoreOriginalMaterials();
	if (!IsValid(Mesh)) { return false; }
	TargetMesh = Mesh;
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Original = Mesh->GetMaterial(Slot);
		OriginalMaterials.Add(Original);
		// UE does not support dynamic instances as parents. Keep the original
		// instance for restoration, but use its non-dynamic parent for our MID.
		UMaterialInterface* Parent = Original;
		while (UMaterialInstanceDynamic* Existing = Cast<UMaterialInstanceDynamic>(Parent)) { Parent = Existing->Parent; }
		UMaterialInstanceDynamic* Dynamic = Parent ? UMaterialInstanceDynamic::Create(Parent, this) : nullptr;
		DynamicMaterials.Add(Dynamic);
		if (Dynamic) { Mesh->SetMaterial(Slot, Dynamic); }
	}
	RebuildParameters();
	return DynamicMaterials.ContainsByPredicate([](const auto& Material) { return Material != nullptr; });
}

int32 UAscendMaterialControllerComponent::ApplyController(UAscendMaterialController* Controller, float DurationOverride, bool bLoop)
{
	if (!IsValid(Controller)) { return 0; }
	if (!IsValid(TargetMesh) || !DynamicMaterials.ContainsByPredicate([](const auto& Material) { return Material != nullptr; }))
	{
		AActor* Owner = GetOwner();
		UMeshComponent* Mesh = nullptr;
		if (ACharacter* Avatar = Cast<ACharacter>(Owner)) { Mesh = Avatar->GetMesh(); }
		else if (Owner) { Mesh = Owner->FindComponentByClass<UMeshComponent>(); }
		if (!InitializeMaterials(Mesh)) { return 0; }
	}
	FAscendActiveMaterialController& Active = ActiveControllers.AddDefaulted_GetRef();
	Active.Controller = Controller;
	Active.Handle = NextHandle++;
	// Negative means "use the asset Duration"; zero means persist; positive overrides it.
	Active.Duration = DurationOverride < 0.0f ? FMath::Max(Controller->Duration, 0.0f) : FMath::Max(DurationOverride, 0.0f);
	Active.RemainingTime = Active.Duration;
	Active.ElapsedTime = 0.0f;
	Active.bTimed = Active.RemainingTime > 0.0f;
	// Looping only means anything for a layer that actually has a duration to repeat.
	Active.bLoop = bLoop && Active.bTimed;
	// Any parameter curve has to be resampled while the layer plays.
	Active.bResample = Active.bTimed && Controller->UsesCurves();
	const int32 Handle = Active.Handle;
	RebuildParameters();
	UpdateTickEnabled();
	return Handle;
}

bool UAscendMaterialControllerComponent::RemoveController(int32 Handle)
{
	const int32 Removed = ActiveControllers.RemoveAll([Handle](const auto& Active) { return Active.Handle == Handle; });
	if (Removed) { RebuildParameters(); UpdateTickEnabled(); }
	return Removed > 0;
}

void UAscendMaterialControllerComponent::RemoveControllersByAsset(UAscendMaterialController* Controller)
{
	ActiveControllers.RemoveAll([Controller](const auto& Active) { return Active.Controller == Controller; });
	RebuildParameters();
	UpdateTickEnabled();
}

void UAscendMaterialControllerComponent::ClearControllers()
{
	ActiveControllers.Reset();
	RebuildParameters();
	UpdateTickEnabled();
}

void UAscendMaterialControllerComponent::RefreshActiveParameters()
{
	RebuildParameters();
}

void UAscendMaterialControllerComponent::RebuildParameters()
{
	// Restore the original baseline before recomposing active effects.
	for (int32 Slot = 0; Slot < DynamicMaterials.Num(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Dynamic = DynamicMaterials[Slot])
		{
			Dynamic->ClearParameterValues();
			UMaterialInterface* Original = OriginalMaterials.IsValidIndex(Slot) ? OriginalMaterials[Slot].Get() : nullptr;
			if (Cast<UMaterialInstanceDynamic>(Original))
			{
				Dynamic->CopyMaterialUniformParameters(Original);
			}
		}
	}
	ActiveControllers.Sort([](const auto& A, const auto& B)
	{
		const int32 APriority = A.Controller ? A.Controller->Priority : 0;
		const int32 BPriority = B.Controller ? B.Controller->Priority : 0;
		return APriority == BPriority ? A.Handle < B.Handle : APriority < BPriority;
	});
	TMap<FName, float> EvaluatedScalars;
	TMap<FName, FLinearColor> EvaluatedVectors;
	for (const auto& Active : ActiveControllers)
	{
		const UAscendMaterialController* Controller = Active.Controller;
		if (!Controller) { continue; }
		// Sample every curve at the playhead, in seconds since this layer started. That keeps
		// the DA's Duration as the single time unit: author keys over 0..Duration and the
		// layer sweeps the whole curve once, or once per cycle when it loops. A curve whose
		// keys are spread further than the duration simply does not finish before the layer
		// ends. The playhead is capped at the authored duration so an overridden layer cannot
		// run past the curve.
		const float Playhead = Controller->Duration > 0.0f
			? FMath::Min(Active.ElapsedTime, Controller->Duration)
			: Active.ElapsedTime;
		// The asset owns the naming and the curve maths; this only writes the result.
		Controller->BuildParameters(Playhead, EvaluatedScalars, EvaluatedVectors);
		for (int32 Slot = 0; Slot < DynamicMaterials.Num(); ++Slot)
		{
			UMaterialInstanceDynamic* Dynamic = DynamicMaterials[Slot];
			if (!Dynamic || (!Controller->MaterialSlots.IsEmpty() && !Controller->MaterialSlots.Contains(Slot))) { continue; }
			for (const TPair<FName, float>& Scalar : EvaluatedScalars)
			{
				Dynamic->SetScalarParameterValue(Scalar.Key, Scalar.Value);
			}
			for (const TPair<FName, FLinearColor>& Vector : EvaluatedVectors)
			{
				Dynamic->SetVectorParameterValue(Vector.Key, Vector.Value);
			}
			for (const auto& Parameter : Controller->TextureParameters)
			{
				SetTextureParameterIfPresent(Dynamic->Parent, *Dynamic, Parameter.Key, Parameter.Value);
			}
		}
	}
}

void UAscendMaterialControllerComponent::UpdateTickEnabled()
{
	// An external driver owns the playhead, so this component must not also advance it.
	if (bExternallyDriven) { SetComponentTickEnabled(false); return; }
	// Ticking keeps a curved effect refreshing until its curve has played out.
	SetComponentTickEnabled(ActiveControllers.ContainsByPredicate([](const auto& Active) { return Active.bTimed || Active.bResample; }));
}

void UAscendMaterialControllerComponent::AdvanceControllers(float DeltaTime)
{
	for (FAscendActiveMaterialController& Active : ActiveControllers)
	{
		if (!Active.bTimed) { continue; }
		Active.RemainingTime -= DeltaTime;
		// Elapsed measures how far into the effect lifetime the curve sampling is.
		Active.ElapsedTime += DeltaTime;
		if (Active.bLoop && Active.RemainingTime <= 0.0f)
		{
			// Restart instead of expiring, and keep wrapping until the cycle is current: a
			// single subtraction is not enough when the tick delta is longer than the loop
			// period (the editor ticker can deliver that), and the layer would then sample a
			// playhead past the end of its curve forever.
			while (Active.RemainingTime <= 0.0f) { Active.RemainingTime += Active.Duration; }
			// The playhead is the same offset into the same cycle, so it wraps identically.
			Active.ElapsedTime = Active.Duration - Active.RemainingTime;
		}
	}
	if (ActiveControllers.RemoveAll([](const auto& Active) { return Active.bTimed && !Active.bLoop && Active.RemainingTime <= 0.0f; }))
	{
		RebuildParameters();
		UpdateTickEnabled();
	}
}

void UAscendMaterialControllerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const int32 CountBefore = ActiveControllers.Num();
	AdvanceControllers(DeltaTime);
	// AdvanceControllers rebuilds when a layer expired; only resample the survivors otherwise.
	if (ActiveControllers.Num() == CountBefore
		&& ActiveControllers.ContainsByPredicate([](const auto& Active) { return Active.bResample; }))
	{
		RebuildParameters();
	}
}

void UAscendMaterialControllerComponent::RestoreOriginalMaterials()
{
	if (IsValid(TargetMesh))
	{
		for (int32 Slot = 0; Slot < OriginalMaterials.Num(); ++Slot)
		{
			// Don't overwrite materials replaced by another system after initialization.
			if (TargetMesh->GetMaterial(Slot) == DynamicMaterials[Slot]) { TargetMesh->SetMaterial(Slot, OriginalMaterials[Slot]); }
		}
	}
	ActiveControllers.Reset();
	DynamicMaterials.Reset();
	OriginalMaterials.Reset();
	TargetMesh = nullptr;
	SetComponentTickEnabled(false);
}

UMaterialInstanceDynamic* UAscendMaterialControllerComponent::GetDynamicMaterial(int32 Slot) const
{
	return DynamicMaterials.IsValidIndex(Slot) ? DynamicMaterials[Slot].Get() : nullptr;
}

void UAscendMaterialControllerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreOriginalMaterials();
	Super::EndPlay(EndPlayReason);
}
