#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendElementTypes.h"
#include "AscendElementProfile.generated.h"

class UFluidNinjaPresetAsset;
class UMaterialInterface;
class UNiagaraSystem;

USTRUCT(BlueprintType)
struct FAscendElementCanvasStyle
{
    GENERATED_BODY()
    /** Both assets must be assigned. Incomplete entries fall back to the character default. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ninja")
    TObjectPtr<UFluidNinjaPresetAsset> Preset;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ninja")
    TObjectPtr<UMaterialInterface> OutputMaterial;
    /** Clear old density/velocity when switching. Disable to retain the simulation with the new look. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ninja")
    bool bClearSimulation = true;
};

/** Affinity uses percentage points: 10 means +10% of the corresponding base stat. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendElementProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elements", meta=(ClampMin="0", ClampMax="100"))
	float InitialAffinity = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elements|Archery")
    TObjectPtr<class UFluidNinjaWaterPreset> ArcherWaterPreset;
    /** Zero selects SMD. Each Jacobi pair runs two pressure passes on the shared arrow canvas. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elements|Archery", meta=(ClampMin="0",ClampMax="24"))
    int32 ArcherWaterJacobiPairs = 9;
    /** Flight effect selected when an arrow is released. Unassigned elements use the projectile profile. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elements|Archery")
    TMap<EAscendElement, TObjectPtr<UNiagaraSystem>> ArrowFlightEffects;
    /** Player canvas appearance per element. Missing entries restore the initial character appearance. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elements|Ninja")
    TMap<EAscendElement, FAscendElementCanvasStyle> CanvasStyles;
};
