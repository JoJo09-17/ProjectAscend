#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendElementResourceProfile.generated.h"
class UStaticMesh;
class UMaterialInterface;
class UNiagaraSystem;
class UAscendWindMotorProfile;

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendElementManufactureRecipe
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EAscendElement Element = EAscendElement::Fire;
    /** 1 spin, 2 iaido, 3 ultimate. Physical skill playback is independent of manufacture. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1", ClampMax="3")) int32 SkillSlot = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="10")) float ManaCost = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1")) float Units = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="20")) float Radius = 160.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1")) float Lifetime = 12.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float ForwardDistance = 180.f;
};

/** Finite, single-major-element carrying and scene manufacture rules. Stock never is Mana. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendElementResourceProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UStaticMesh> SourceMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UMaterialInterface> SourceMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UNiagaraSystem> SourceNiagara;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UMaterialInterface> WaterMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UNiagaraSystem> GatherNiagara;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation", meta=(ClampMin="0.01")) float SourceVisualScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation", meta=(ClampMin="0.01")) float GatherVisualScale = .35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation", meta=(ClampMin="0.1",ClampMax="2")) float GatherFXLifetime = .55f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UStaticMesh> EnergyCrystalMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UMaterialInterface> EnergyCrystalMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Natural Wind") TSoftObjectPtr<UAscendWindMotorProfile> LocalWindMotorProfile;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Natural Wind", meta=(ClampMin="1",ClampMax="120")) float LocalWindLifetime=30.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Natural Wind", meta=(ClampMin="200",ClampMax="2000")) float LocalWindActivationRadius=1400.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gather", meta=(ClampMin="20", ClampMax="2000")) float GatherRadius = 700.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gather") bool bRequireLineOfSight = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gather", meta=(ClampMin="0.05", ClampMax="1")) float GatherInterval = .15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gather", meta=(ClampMin="0.1")) float GatherUnitsPerSecond = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gather", meta=(ClampMin="1", ClampMax="32")) int32 MaxGatherSourcesPerStep = 8;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Capacity") TMap<EAscendElement, float> Capacities = {
        {EAscendElement::Wind,12.f}, {EAscendElement::Thunder,12.f}, {EAscendElement::Water,12.f},
        {EAscendElement::Fire,12.f}, {EAscendElement::Earth,6.f}};
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Manufacture") TArray<FAscendElementManufactureRecipe> Recipes;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Budget", meta=(ClampMin="1", ClampMax="256")) int32 MaxSceneSources = 96;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Budget", meta=(ClampMin="1", ClampMax="32")) int32 MaxOwnedSources = 8;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment", meta=(ClampMin="0.05")) float EnvironmentContactInterval = .2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment", meta=(ClampMin="0.01")) float EnvironmentContactCost = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment", meta=(ClampMin="0.01")) float EnvironmentUnitsPerWindow = .25f;
    UFUNCTION(BlueprintPure, Category="Resources") float GetCapacity(EAscendElement Element) const
    {
        const float* Value = Capacities.Find(Element);
        return Value && FMath::IsFinite(*Value) ? FMath::Clamp(*Value,0.f,1000.f) : 0.f;
    }
    const FAscendElementManufactureRecipe* FindRecipe(EAscendElement Element, int32 SkillSlot) const
    {
        return Recipes.FindByPredicate([&](const auto& Recipe) { return Recipe.Element == Element && Recipe.SkillSlot == SkillSlot; });
    }
};
