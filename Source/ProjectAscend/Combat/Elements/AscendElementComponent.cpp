#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "Combat/Elements/AscendElementTravelSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "NativeGameplayTags.h"
#include "Misc/PackageName.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"
#include "FluidNinjaWaterPreset.h"
#include "Combat/AscendMeleeProfile.h"
#include "Materials/MaterialInterface.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_ElementAttackSpeed, "SetByCaller.Element.AttackSpeed");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_ElementMaxEnergy, "SetByCaller.Element.MaxEnergy");

namespace
{
	float SafeBonus(float Value, float Maximum)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.f, Maximum) : 0.f;
	}
	bool IsValidElement(EAscendElement Element)
	{
		return static_cast<uint8>(Element) <= static_cast<uint8>(EAscendElement::Earth);
	}
}

UAscendElementStatEffect::UAscendElementStatEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	FGameplayModifierInfo Speed;
	Speed.Attribute = UAscendAttributeSet::GetAttackSpeedAttribute();
	Speed.ModifierOp = EGameplayModOp::Multiplicitive;
	FSetByCallerFloat SpeedValue;
	SpeedValue.DataTag = TAG_ElementAttackSpeed;
	Speed.ModifierMagnitude = FGameplayEffectModifierMagnitude(SpeedValue);
	Modifiers.Add(Speed);
	FGameplayModifierInfo Energy;
	Energy.Attribute = UAscendAttributeSet::GetMaxManaAttribute();
	Energy.ModifierOp = EGameplayModOp::Multiplicitive;
	FSetByCallerFloat EnergyValue;
	EnergyValue.DataTag = TAG_ElementMaxEnergy;
	Energy.ModifierMagnitude = FGameplayEffectModifierMagnitude(EnergyValue);
	Modifiers.Add(Energy);
}

UAscendElementComponent::UAscendElementComponent()
{
	PrimaryComponentTick.bCanEverTick = true; // Inherited elemental energy absorption.
}

const UAscendElementProfile* UAscendElementComponent::Settings() const
{
	if (Profile) { return Profile; }
	if (!bCheckedDefaultProfile)
	{
		bCheckedDefaultProfile = true;
		if (FPackageName::DoesPackageExist(TEXT("/Game/Combat/Elements/DA_Elements")))
		{
			DefaultProfile = LoadObject<UAscendElementProfile>(nullptr, TEXT("/Game/Combat/Elements/DA_Elements.DA_Elements"));
		}
	}
	return DefaultProfile ? DefaultProfile.Get() : GetDefault<UAscendElementProfile>();
}

float UAscendElementComponent::GetAttackMultiplier() const
{
	return 1.f + (CurrentElement == EAscendElement::Fire ? GetAffinity(CurrentElement) / 100.f : 0.f);
}
float UAscendElementComponent::GetDefenseReduction() const
{
	return 1.f - 1.f / GetDefenseMultiplier();
}
float UAscendElementComponent::GetDefenseMultiplier() const
{
	return 1.f + (CurrentElement == EAscendElement::Earth ? GetAffinity(CurrentElement) / 100.f : 0.f);
}
float UAscendElementComponent::GetMovementSpeedMultiplier() const
{
	return 1.f + (CurrentElement == EAscendElement::Thunder ? GetAffinity(CurrentElement) / 100.f : 0.f);
}
float UAscendElementComponent::GetAttackSpeedBonus() const
{
	return CurrentElement == EAscendElement::Wind && BoundASC.IsValid()
		? BoundASC->GetNumericAttributeBase(UAscendAttributeSet::GetAttackSpeedAttribute()) * GetAffinity(CurrentElement) / 100.f : 0.f;
}
float UAscendElementComponent::GetMaxEnergyBonus() const
{
	return CurrentElement == EAscendElement::Water && BoundASC.IsValid()
		? BoundASC->GetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute()) * GetAffinity(CurrentElement) / 100.f : 0.f;
}

float UAscendElementComponent::GetAffinity(EAscendElement Element) const
{
	const float* Value = Affinities.Find(Element);
	return Element != EAscendElement::None && IsValidElement(Element) && Value ? SafeBonus(*Value, 100.f) : 0.f;
}

bool UAscendElementComponent::SetAffinity(EAscendElement Element, float Value)
{
	if (Element == EAscendElement::None || !IsValidElement(Element) || !FMath::IsFinite(Value) || !CanChangeElement()) { return false; }
	Affinities.Add(Element, FMath::Clamp(Value, 0.f, 100.f));
	if (Element == CurrentElement) { RefreshModifiers(); }
	return true;
}

bool UAscendElementComponent::CanChangeElement() const
{
	const auto* Character = Cast<AAscendCharacterBase>(GetOwner());
	if (!Character || !Character->HasAuthority() || !bInitialized || !BoundASC.IsValid()) { return false; }
	if (Character->IsDead() || Character->IsStaggered() || Character->IsRangedAttacking()) { return false; }
	if (Character->MeleeCombat && Character->MeleeCombat->IsAttackMovementLocked()) { return false; }
	// Also covers GAS skills and dodge montages, whose timing must not change mid-action.
	return !Character->IsPlayingRootMotion() && !Character->GetCurrentMontage();
}

UNiagaraSystem* UAscendElementComponent::GetArrowFlightEffect() const
{
    return Settings()->ArrowFlightEffects.FindRef(CurrentElement);
}

UFluidNinjaWaterPreset* UAscendElementComponent::GetArcherWaterPreset() const
{
    const auto* Player = Cast<AAscendPlayerCharacter>(GetOwner());
    if (CurrentElement != EAscendElement::Water || !Player || !Player->MeleeCombat) return nullptr;
    const auto* CombatProfile = Player->MeleeCombat->Profile.Get();
    return CombatProfile && CombatProfile->CombatStyle == EAscendCombatProfileStyle::Archer
        ? Settings()->ArcherWaterPreset.Get() : nullptr;
}

bool UAscendElementComponent::SetElement(EAscendElement NewElement)
{
	if (!IsValidElement(NewElement) || !CanChangeElement()) { return false; }
	if (NewElement == CurrentElement) { return true; }
	const EAscendElement Previous = CurrentElement;
	if (NewElement != EAscendElement::None && !Affinities.Contains(NewElement))
	{
		Affinities.Add(NewElement, SafeBonus(Settings()->InitialAffinity, 100.f));
	}
	CurrentElement = NewElement;
	RefreshModifiers();
	RefreshCanvasStyle();
	OnElementChanged.Broadcast(Previous, CurrentElement);
	return true;
}

bool UAscendElementComponent::SetElementProfile(UAscendElementProfile* NewProfile)
{
	if (!CanChangeElement()) { return false; }
	Profile = NewProfile;
	RefreshModifiers();
	RefreshCanvasStyle();
	return true;
}

void UAscendElementComponent::InitializeAbilitySystem(UAbilitySystemComponent* ASC)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !ASC ||
		!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetAttackSpeedAttribute())) { return; }
	if (bInitialized && BoundASC.Get() == ASC) { return; }
	RemoveModifiers();
	BoundASC = ASC;
	bool bRestoredSelection = false;
	if (!bInitialized)
	{
		CurrentElement = Cast<AAscendPlayerCharacter>(GetOwner()) || !IsValidElement(InitialElement)
			? EAscendElement::None : InitialElement;
		if (CurrentElement != EAscendElement::None) { Affinities.Add(CurrentElement, SafeBonus(Settings()->InitialAffinity, 100.f)); }
		if (Cast<AAscendPlayerCharacter>(GetOwner()))
		{
			if (UGameInstance* Session = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
				if (const auto* Travel = Session->GetSubsystem<UAscendElementTravelSubsystem>())
					bRestoredSelection = Travel->GetState(CurrentElement, Affinities);
		}
		bInitialized = true;
	}
	RefreshModifiers();
	if (bRestoredSelection)
	{
		RefreshCanvasStyle(); // Also works before the player's Ninja component finishes delayed startup.
		OnElementChanged.Broadcast(EAscendElement::None, CurrentElement);
	}
}

bool UAscendElementComponent::SaveForLevelTravel()
{
	if (!bInitialized || !Cast<AAscendPlayerCharacter>(GetOwner()) || !GetOwner()->HasAuthority()) return false;
	UGameInstance* Session = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	auto* Travel = Session ? Session->GetSubsystem<UAscendElementTravelSubsystem>() : nullptr;
	if (!Travel) return false;
	Travel->SaveState(CurrentElement, Affinities);
	return true;
}

bool UAscendElementComponent::RefreshCanvasStyle()
{
    if (!Cast<AAscendPlayerCharacter>(GetOwner())) return false;
    auto* Canvas = GetOwner()->FindComponentByClass<UFluidNinjaCppComponent>();
    if (!Canvas) return false;
    if (StyledCanvas.Get() != Canvas)
    {
        StyledCanvas = Canvas;
        bArcherWaterApplied = false;
        // Both InitDone and LoadedPresetAsset can contain serialized editor-preview state.
        // Use the authored startup preset as the neutral baseline, regardless of that stale flag.
        InitialCanvasPreset = Canvas->DefaultPresetAsset
            ? Canvas->DefaultPresetAsset : Canvas->LoadedPresetAsset;
        const int32 Index = FMath::Clamp(Canvas->OutputMaterialSelected, 0, Canvas->OutputMaterials.Num() - 1);
        InitialCanvasMaterial = Canvas->OutputMaterials.IsValidIndex(Index) ? Canvas->OutputMaterials[Index] : nullptr;
        bCanvasStyleApplied = false;
    }
    if (auto* Water = GetArcherWaterPreset())
    {
        if (bArcherWaterApplied && Canvas->WaterPreset == Water && Canvas->InitDone) return true;
        if (!Water->CanvasPreset || !Water->CanvasMaterial) return false;
        if (!bArcherWaterApplied)
        {
            PreviousWaterPreset = Canvas->WaterPreset;
            bPreviousSolver1 = Canvas->UsePressureSolver1__DefaultIs2_;
            PreviousPressureIterations = Canvas->PressureSolver1_MaxIterations;
            bPreviousReduceSimQuality = Canvas->LOD1_ReduceSimQuality;
        }
        // FluidNinja runs two pressure passes per loop, with MaxIterations - 1 loops.
        const int32 Pairs = FMath::Clamp(Settings()->ArcherWaterJacobiPairs, 0, 24);
        Canvas->UsePressureSolver1__DefaultIs2_ = Pairs > 0;
        Canvas->PressureSolver1_MaxIterations = Pairs ? Pairs + 1 : PreviousPressureIterations;
        Canvas->LOD1_ReduceSimQuality = !Pairs && bPreviousReduceSimQuality;
        Canvas->WaterPreset = Water;
        Canvas->DefaultPresetAsset = Water->CanvasPreset;
        Canvas->OutputMaterialSelected = Canvas->OutputMaterials.AddUnique(Water->CanvasMaterial);
        Canvas->SimulationMode = EFluidNinjaSimulationMode::SmokeFire;
        Canvas->InitializeSimulation();
        bArcherWaterApplied = true;
        bCanvasStyleApplied = true;
        return Canvas->InitDone;
    }
    if (bArcherWaterApplied)
    {
        Canvas->DefaultPresetAsset = InitialCanvasPreset;
        Canvas->OutputMaterialSelected = Canvas->OutputMaterials.AddUnique(InitialCanvasMaterial);
        Canvas->WaterPreset = PreviousWaterPreset;
        Canvas->UsePressureSolver1__DefaultIs2_ = bPreviousSolver1;
        Canvas->PressureSolver1_MaxIterations = PreviousPressureIterations;
        Canvas->LOD1_ReduceSimQuality = bPreviousReduceSimQuality;
        Canvas->SimulationMode = EFluidNinjaSimulationMode::SmokeFire;
        Canvas->InitializeSimulation();
        bArcherWaterApplied = false;
    }
    const FAscendElementCanvasStyle* Style = Settings()->CanvasStyles.Find(CurrentElement);
    const bool bConfigured = Style && IsValid(Style->Preset) && IsValid(Style->OutputMaterial);
    if (!bConfigured && !bCanvasStyleApplied) return true;
    // Keep a complete fallback before applying an override, including before delayed startup.
    if (!InitialCanvasPreset || !InitialCanvasMaterial)
    {
        UE_LOG(LogTemp, Warning, TEXT("Element canvas requires a default Ninja DA and output material on %s"), *GetOwner()->GetName());
        StyledCanvas.Reset();
        return false;
    }
    const bool bApplied = Canvas->ApplyRuntimePreset(bConfigured ? Style->Preset.Get() : InitialCanvasPreset.Get(),
        bConfigured ? Style->OutputMaterial.Get() : InitialCanvasMaterial.Get(), bConfigured ? Style->bClearSimulation : true);
    if (bApplied) bCanvasStyleApplied = bConfigured;
    return bApplied;
}

void UAscendElementComponent::RemoveModifiers()
{
	if (auto* ASC = BoundASC.Get(); ASC && StatEffect.IsValid())
	{
		const float Energy = ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
		ASC->RemoveActiveGameplayEffect(StatEffect);
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),
			FMath::Clamp(Energy, 0.f, ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute())));
	}
	StatEffect.Invalidate();
}

void UAscendElementComponent::RefreshModifiers()
{
	auto* ASC = BoundASC.Get();
	if (!ASC) { return; }
	// MaxMana's existing callback rescales Mana. Preserve the absolute amount across the whole
	// transaction so switching/reapplying Water cannot refill or discard still-valid energy.
	const float Energy = ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
	RemoveModifiers();
	if (CurrentElement == EAscendElement::Wind || CurrentElement == EAscendElement::Water)
	{
		auto Context = ASC->MakeEffectContext();
		Context.AddSourceObject(this);
		auto Spec = ASC->MakeOutgoingSpec(UAscendElementStatEffect::StaticClass(), 1.f, Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(TAG_ElementAttackSpeed, 1.f + (CurrentElement == EAscendElement::Wind ? GetAffinity(CurrentElement) / 100.f : 0.f));
			Spec.Data->SetSetByCallerMagnitude(TAG_ElementMaxEnergy, 1.f + (CurrentElement == EAscendElement::Water ? GetAffinity(CurrentElement) / 100.f : 0.f));
			StatEffect = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
		}
	}
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),
		FMath::Clamp(Energy, 0.f, ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute())));
}

void UAscendElementComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	RemoveModifiers();
	BoundASC.Reset();
	Super::EndPlay(Reason);
}
