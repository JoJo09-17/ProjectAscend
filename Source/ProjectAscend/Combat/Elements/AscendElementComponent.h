#pragma once

#include "CoreMinimal.h"
#include "Energy/AscendEnergyComponent.h"
#include "GameplayEffect.h"
#include "AscendElementTypes.h"
#include "AscendElementComponent.generated.h"

class UAbilitySystemComponent;
class UAscendElementProfile;
class UFluidNinjaCppComponent;
class UFluidNinjaPresetAsset;
class UMaterialInterface;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAscendElementChanged, EAscendElement, PreviousElement, EAscendElement, NewElement);

/** Class-backed effect keeps the modifier removable without changing authored attribute bases. */
UCLASS()
class PROJECTASCEND_API UAscendElementStatEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UAscendElementStatEffect();
};

/** Shared affinity foundation. Selection eligibility (town, quest, save game) belongs to future flow code. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendElementComponent : public UAscendEnergyComponent
{
	GENERATED_BODY()
public:
	UAscendElementComponent();
    class UNiagaraSystem* GetArrowFlightEffect() const;
    class UFluidNinjaWaterPreset* GetArcherWaterPreset() const;
	/** Enemy defaults may be authored here; players start neutral unless a travel selection exists. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elements")
	EAscendElement InitialElement = EAscendElement::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elements")
	TObjectPtr<UAscendElementProfile> Profile;
	UPROPERTY(BlueprintAssignable, Category="Elements") FAscendElementChanged OnElementChanged;

	UFUNCTION(BlueprintPure, Category="Elements") EAscendElement GetElement() const { return CurrentElement; }
	/** Percentage points, retained when changing the active element. */
	UFUNCTION(BlueprintPure, Category="Elements") float GetAffinity(EAscendElement Element) const;
	UFUNCTION(BlueprintCallable, Category="Elements") bool SetAffinity(EAscendElement Element, float Value);
	UFUNCTION(BlueprintPure, Category="Elements") float GetDefenseMultiplier() const;
	/** Authority only. Rejects death, stagger and active combat rather than retiming an in-flight attack. */
	UFUNCTION(BlueprintCallable, Category="Elements") bool SetElement(EAscendElement NewElement);
	/** Applies new tuning without stacking old modifiers. Has the same combat restrictions as selection. */
	UFUNCTION(BlueprintCallable, Category="Elements") bool SetElementProfile(UAscendElementProfile* NewProfile);
	/** Capture the player's selection and affinities before OpenLevel; no combat state is retained. */
	UFUNCTION(BlueprintCallable, Category="Elements|Travel") bool SaveForLevelTravel();
	UFUNCTION(BlueprintPure, Category="Elements") float GetAttackMultiplier() const;
	UFUNCTION(BlueprintPure, Category="Elements") float GetDefenseReduction() const;
	UFUNCTION(BlueprintPure, Category="Elements") float GetMovementSpeedMultiplier() const;
	UFUNCTION(BlueprintPure, Category="Elements") float GetAttackSpeedBonus() const;
	UFUNCTION(BlueprintPure, Category="Elements") float GetMaxEnergyBonus() const;
	/** Called after startup GAS attributes are ready and again if the avatar's ASC changes. */
	void InitializeAbilitySystem(UAbilitySystemComponent* ASC);
    /** Reapply the active style after changing profile data at runtime. Player-owned canvas only. */
    UFUNCTION(BlueprintCallable, Category="Elements|Ninja") bool RefreshCanvasStyle();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Elements", meta=(AllowPrivateAccess="true"))
	EAscendElement CurrentElement = EAscendElement::None;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Elements", meta=(AllowPrivateAccess="true"))
	TMap<EAscendElement, float> Affinities;
	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	FActiveGameplayEffectHandle StatEffect;
	bool bInitialized = false;
	UPROPERTY(Transient) mutable TObjectPtr<UAscendElementProfile> DefaultProfile;
	mutable bool bCheckedDefaultProfile = false;
    TWeakObjectPtr<UFluidNinjaCppComponent> StyledCanvas;
    UPROPERTY(Transient) TObjectPtr<UFluidNinjaPresetAsset> InitialCanvasPreset;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> InitialCanvasMaterial;
    UPROPERTY(Transient) TObjectPtr<class UFluidNinjaWaterPreset> PreviousWaterPreset;
    bool bArcherWaterApplied = false;
    bool bPreviousSolver1 = false;
    bool bPreviousReduceSimQuality = false;
    int32 PreviousPressureIterations = 0;
    bool bCanvasStyleApplied = false;
	bool CanChangeElement() const;
	void RefreshModifiers();
	void RemoveModifiers();
	const UAscendElementProfile* Settings() const;
};
