#include "UI/AscendCombatHUDData.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"

#include "AscendGameplayTags.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystem/Definition/AscendAbilityDefinition.h"
#include "AbilitySystem/Fragments/AscendAbilityFragment_UIData.h"
#include "Abilities/GameplayAbility.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Player/AscendPlayerController.h"

namespace
{
	float NonnegativeFinite(float Value) { return FMath::IsFinite(Value) ? FMath::Max(Value, 0.f) : 0.f; }

	FString KeyLabel(const FKey& Key)
	{
		// Compact names are chosen only after the live mapping identified the physical key.
		if (Key == EKeys::Gamepad_LeftShoulder) { return TEXT("LB"); }
		if (Key == EKeys::Gamepad_RightShoulder) { return TEXT("RB"); }
		if (Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Gamepad_LeftTriggerAxis) { return TEXT("LT"); }
		if (Key == EKeys::Gamepad_RightTrigger || Key == EKeys::Gamepad_RightTriggerAxis) { return TEXT("RT"); }
		if (Key == EKeys::Gamepad_FaceButton_Bottom) { return TEXT("A"); }
		if (Key == EKeys::Gamepad_FaceButton_Right) { return TEXT("B"); }
		if (Key == EKeys::Gamepad_FaceButton_Left) { return TEXT("X"); }
		if (Key == EKeys::Gamepad_FaceButton_Top) { return TEXT("Y"); }
		return Key.GetDisplayName().ToString();
	}

	void ReadInputLabels(APawn* Pawn, FAscendHUDSkillState& State)
	{
		State.KeyboardLabel = FString::FromInt(State.InputSlot);
		State.GamepadLabel.Empty();
		const auto* PC = Pawn ? Cast<AAscendPlayerController>(Pawn->GetController()) : nullptr;
		const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
		const auto* Input = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		if (!Input) { return; }
		const UInputAction* TagAction = PC->InputConfig.FindRef(State.InputTag);
		// This separate action is the controller's HandleMappedButton route, not a key binding.
		const FString GamepadActionPath = FString::Printf(TEXT("/Game/Input/Actions/IA_GamepadSkill%d.IA_GamepadSkill%d"), State.InputSlot, State.InputSlot);
		// Bound actions are already retained by the controller's mapping context. A HUD
		// query never loads an unbound action or changes the player's active contexts.
		const UInputAction* GamepadAction = FindObject<UInputAction>(nullptr, *GamepadActionPath);
		bool bKeyboardFound = false, bGamepadFound = false;
		for (const UInputAction* Action : { TagAction, GamepadAction })
		{
			if (!Action) { continue; }
			for (const FKey& Key : Input->QueryKeysMappedToAction(Action))
			{
				if (Key.IsGamepadKey())
				{
					if (!bGamepadFound) { State.GamepadLabel = KeyLabel(Key); bGamepadFound = true; }
				}
				else if (!bKeyboardFound && Key.IsValid())
				{
					State.KeyboardLabel = KeyLabel(Key); bKeyboardFound = true;
				}
			}
		}
	}
}

FAscendHUDSkillState UAscendCombatHUDData::QuerySkill(APawn* Pawn, int32 InputSlot)
{
	FAscendHUDSkillState State;
	State.InputSlot = InputSlot;
	if (InputSlot < 1 || InputSlot > 3) { State.StatusReason = TEXT("InvalidSlot"); return State; }
	const FGameplayTag Tags[] = { AscendGameplayTags::InputTag_Ability_Slot1, AscendGameplayTags::InputTag_Ability_Slot2, AscendGameplayTags::InputTag_Ability_Slot3 };
	State.InputTag = Tags[InputSlot - 1];
	ReadInputLabels(Pawn, State);
	if (!IsValid(Pawn)) { State.StatusReason = TEXT("NoPawn"); return State; }
	const auto* Interface = Cast<IAbilitySystemInterface>(Pawn);
	UAbilitySystemComponent* ASC = Interface ? Interface->GetAbilitySystemComponent() : Pawn->FindComponentByClass<UAbilitySystemComponent>();
	if (const auto* Magic = Pawn->FindComponentByClass<UAscendMagicScrollComponent>(); Magic && Magic->IsEnabled())
	{
		const auto* Spell = Magic->GetEquippedSpell(InputSlot);
		const auto* Book = Magic->GetSpellbook();
		State.bOccupied = Spell != nullptr;
		State.SourceAsset = const_cast<UAscendMagicScrollDefinition*>(Spell);
		if (Spell)
		{
			State.DisplayName = Spell->DisplayName;
			State.Icon = Spell->Icon;
			State.EnergyCost = NonnegativeFinite(Magic->GetEffectiveEnergyCost(Spell));
			State.CooldownRemaining = Book ? NonnegativeFinite(Book->GetCooldownRemaining(Spell->SpellId)) : 0.f;
			State.CooldownDuration = NonnegativeFinite(Magic->GetEffectiveCooldown(Spell));
			if (Book && State.CooldownRemaining <= 0.f && Book->GetGlobalCooldownRemaining() > 0.f)
			{
				State.CooldownRemaining = Book->GetGlobalCooldownRemaining();
				State.CooldownDuration = Spell->GlobalCooldownSeconds;
			}
			const float Energy = ASC ? ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()) : 0.f;
			State.bResourceBlocked = !FMath::IsFinite(Energy) || Energy < State.EnergyCost;
            if (Magic->CanVolley(Spell))
            {
                State.DisplayName = NSLOCTEXT("AscendMagic","BlastVolley","空中追射");
                State.EnergyCost = State.CooldownRemaining = 0.f;
                State.bResourceBlocked = false;
            }
            else if (Spell->Execution == EAscendScrollExecution::BlastStep && Magic->HasBlastCharge())
                State.DisplayName = NSLOCTEXT("AscendMagic","BlastReady","满蓄力就绪");
            else if (Magic->IsCurtainPushReady(Spell))
            {
                State.DisplayName = NSLOCTEXT("AscendMagic", "PushWaterCurtain", "推帘成浪");
                State.EnergyCost = 0.f;
                State.CooldownRemaining = 0.f;
                State.bResourceBlocked = false;
            }
		}
		FText Reason;
		State.bAvailable = Magic->CanCastSlot(InputSlot, Reason);
		State.StatusReason = State.bAvailable ? TEXT("Ready") : Reason.ToString();
		return State;
	}
	auto* Combat = Pawn->FindComponentByClass<UAscendMeleeCombatComponent>();
	const int32 MeleeSlot = Combat ? Combat->GetMeleeSkillSlotForInputTag(State.InputTag) : 0;
	if (MeleeSlot > 0)
	{
		// Same precedence as Input_AbilityInputTagPressed, including unavailable melee skills.
		const UAscendFighterSkillProfile* Skill = Combat->GetMeleeSkillProfile(MeleeSlot);
		State.bOccupied = Skill != nullptr;
		State.SourceAsset = const_cast<UAscendFighterSkillProfile*>(Skill);
		if (!Skill) { State.StatusReason = TEXT("Empty"); return State; }
		State.DisplayName = FText::FromString(Skill->GetName());
		State.CooldownRemaining = NonnegativeFinite(Combat->GetMeleeSkillCooldownRemaining(MeleeSlot));
		State.CooldownDuration = NonnegativeFinite(Skill->CooldownSeconds);
		State.EnergyCost = NonnegativeFinite(Skill->ActivationEnergyCost);
        const auto* SceneResources = Pawn ? Pawn->FindComponentByClass<UAscendElementResourceComponent>() : nullptr;
        if (SceneResources && SceneResources->IsEnabled()) { State.EnergyCost = SceneResources->GetManufactureManaCost(MeleeSlot); }
		State.bActive = Combat->GetActiveMeleeSkillSlot() == MeleeSlot && Combat->IsPrimaryMeleeSkillActive();
		const AAscendCharacterBase* Hero = Combat->Character.Get();
		const bool bValidCost = FMath::IsFinite(Skill->ActivationEnergyCost) && Skill->ActivationEnergyCost >= 0.f;
		const bool bValidCooldown = FMath::IsFinite(Skill->CooldownSeconds) && Skill->CooldownSeconds >= 0.f;
		State.bResourceBlocked = bValidCost && bValidCooldown && Hero && !Combat->CanAffordMeleeSkill(Skill);
		if (!Hero || Hero != Pawn) { State.StatusReason = TEXT("Uninitialized"); return State; }
		if (Hero->IsDead()) { State.StatusReason = TEXT("Dead"); return State; }
		if (Hero->IsStaggered()) { State.StatusReason = TEXT("Staggered"); return State; }
		if (const auto* Enemy = Cast<AAscendEnemyCharacter>(Hero); Enemy && Enemy->IsHitReacting()) { State.StatusReason = TEXT("HitReacting"); return State; }
		if (Combat->IsPrimaryMeleeSkillActive()) { State.StatusReason = TEXT("ActiveSkill"); return State; }
		if (!Hero->GetCharacterMovement() || !Hero->GetCharacterMovement()->IsMovingOnGround()) { State.StatusReason = TEXT("Airborne"); return State; }
		if (State.CooldownRemaining > 0.f) { State.StatusReason = TEXT("Cooldown"); return State; }
		if (!bValidCost || !bValidCooldown) { State.StatusReason = TEXT("InvalidCost"); return State; }
		if (State.bResourceBlocked) { State.StatusReason = TEXT("Energy"); return State; }
		const auto* Mesh = Hero->GetMesh() ? Hero->GetMesh()->GetSkeletalMeshAsset() : nullptr;
		const bool bSingle = Skill->Execution == EAscendMeleeSkillExecution::SingleAttack;
		if (!Mesh || !Hero->GetMesh()->GetAnimInstance() || Skill->Stages.Num() != (bSingle ? 1 : 4)) { State.StatusReason = TEXT("MissingAnimation"); return State; }
		for (const FAscendMeleeAttack& Stage : Skill->Stages)
		{
			if (!Stage.Montage || !FMath::IsFinite(Stage.PlayRate) || Stage.PlayRate <= 0.f || Stage.Montage->GetSkeleton() != Mesh->GetSkeleton())
			{ State.StatusReason = TEXT("InvalidAnimation"); return State; }
		}
		if (!bSingle && Skill->Stages[2].Montage->GetSectionIndex(Skill->RushLoopSection) == INDEX_NONE)
		{ State.StatusReason = TEXT("MissingLoop"); return State; }
		if (Skill->bRequireTarget && !Combat->FindMeleeSkillTarget(Skill) && !(SceneResources && SceneResources->HasManufactureRecipe(MeleeSlot))) { State.StatusReason = TEXT("Target"); return State; }
		if (Combat->IsAttacking() && (Combat->IsHeavyAttacking() || !Skill->bCanInterruptLightAttack))
		{ State.StatusReason = TEXT("AttackLocked"); return State; }
		if (!ASC || !ASC->AbilityActorInfo.IsValid() || !ASC->AbilityActorInfo->AvatarActor.IsValid())
		{ State.StatusReason = TEXT("NoAbilitySystem"); return State; }
		// An allowed light attack is cancelled by the real request before GAS checks. Asking
		// GAS while that exclusive ability is still active would incorrectly gray this slot.
		if (!Combat->IsAttacking())
		{
			if (const auto* Spec = ASC->FindAbilitySpecFromHandle(Combat->AbilityHandle))
			{
				const UGameplayAbility* Ability = Spec->GetPrimaryInstance() ? Spec->GetPrimaryInstance() : Spec->Ability.Get();
				if (Ability && !Ability->CanActivateAbility(Spec->Handle, ASC->AbilityActorInfo.Get()))
				{ State.StatusReason = TEXT("AbilityBlocked"); return State; }
			}
		}
		State.bAvailable = true;
		State.StatusReason = TEXT("Ready");
		return State;
	}

	const auto* AscendASC = Cast<UAscendAbilitySystemComponent>(ASC);
	FGameplayAbilitySpecHandle Handle;
	FGameplayAbilitySpec Spec;
	if (!AscendASC || !AscendASC->GetAbilityHandleForSlot(State.InputTag, Handle) || !AscendASC->GetAbilitySpecCopy(Handle, Spec))
	{ State.StatusReason = TEXT("Empty"); return State; }
	State.bOccupied = true;
	State.bActive = Spec.IsActive();
	const auto* Definition = AscendASC->GetDefinitionForHandle(Handle);
	State.SourceAsset = const_cast<UAscendAbilityDefinition*>(Definition);
	State.DisplayName = FText::FromString(Definition ? Definition->GetName() : GetNameSafe(Spec.Ability));
	FGameplayTagContainer CooldownTags;
	if (Definition)
	{
		CooldownTags = Definition->CooldownTags;
		if (const auto* UI = Definition->FindFragmentByClass<FAscendAbilityFragment_UIData>())
		{ State.Icon = UI->AbilityIcon; if (!UI->AbilityName.IsEmpty()) { State.DisplayName = UI->AbilityName; } }
	}
	const UGameplayAbility* Ability = Spec.GetPrimaryInstance() ? Spec.GetPrimaryInstance() : Spec.Ability.Get();
	if (!Ability || !ASC->AbilityActorInfo.IsValid()) { State.StatusReason = TEXT("NoAbilityInfo"); return State; }
	float Remaining = 0.f, Duration = 0.f;
	Ability->GetCooldownTimeRemainingAndDuration(Handle, ASC->AbilityActorInfo.Get(), Remaining, Duration);
	State.CooldownRemaining = NonnegativeFinite(Remaining);
	State.CooldownDuration = NonnegativeFinite(Duration);
	if (const FGameplayTagContainer* AbilityCooldownTags = Ability->GetCooldownTags()) { CooldownTags.AppendTags(*AbilityCooldownTags); }
	if (!CooldownTags.IsEmpty())
	{
		// Total duration and remaining must come from the same live effect: attack-speed
		// modifiers, duration buffs and refreshed cooldowns are already reflected here.
		for (const auto& Pair : ASC->GetActiveEffectsTimeRemainingAndDuration(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags)))
		{
			if (FMath::IsFinite(Pair.Key) && FMath::IsFinite(Pair.Value) && Pair.Key > State.CooldownRemaining && Pair.Value > 0.f)
			{ State.CooldownRemaining = Pair.Key; State.CooldownDuration = Pair.Value; }
		}
	}
	if (const UGameplayEffect* Cost = Ability->GetCostGameplayEffect())
	{
		for (const FGameplayModifierInfo& Modifier : Cost->Modifiers)
		{
			float Magnitude = 0.f;
			if (Modifier.Attribute == UAscendAttributeSet::GetManaAttribute() && Modifier.ModifierOp == EGameplayModOp::Additive &&
				Modifier.ModifierMagnitude.GetStaticMagnitudeIfPossible(Spec.Level, Magnitude))
			{ State.EnergyCost += NonnegativeFinite(-Magnitude); }
		}
	}
	State.bResourceBlocked = !Ability->CheckCost(Handle, ASC->AbilityActorInfo.Get());
	State.bAvailable = State.CooldownRemaining <= 0.f && !State.bResourceBlocked && !AscendASC->IsAbilityInputBlocked() &&
		Ability->CanActivateAbility(Handle, ASC->AbilityActorInfo.Get());
	State.StatusReason = State.CooldownRemaining > 0.f ? TEXT("Cooldown") : State.bResourceBlocked ? TEXT("Energy") :
		State.bActive ? TEXT("ActiveSkill") : State.bAvailable ? TEXT("Ready") : TEXT("AbilityBlocked");
	return State;
}
