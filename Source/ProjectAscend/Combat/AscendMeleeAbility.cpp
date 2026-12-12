#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AbilitySystem/AbilityTasks/AbilityTask_PlayMontageWaitEvent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

UAscendMeleeAbility::UAscendMeleeAbility()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ActivationGroup = EAscendAbilityActivationGroup::ExclusiveBlocking;
}

bool UAscendMeleeAbility::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
	const AAscendCharacterBase* Avatar = Info ? Cast<AAscendCharacterBase>(Info->AvatarActor.Get()) : nullptr;
	return Avatar && !Avatar->IsDead() && Avatar->GetCharacterMovement()->IsMovingOnGround()
		&& Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, RelevantTags);
}

void UAscendMeleeAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* Event)
{
	Combat = Info->AvatarActor->FindComponentByClass<UAscendMeleeCombatComponent>();
	if (!Combat.IsValid() || !Combat->StartAttack(this, Attack))
	{
		EndAbility(Handle, Info, ActivationInfo, true, true);
		return;
	}
	Super::ActivateAbility(Handle, Info, ActivationInfo, Event);
}

bool UAscendMeleeAbility::ResolveAnimationPlaybackData_Implementation(FAscendAbilityAnimationPlaybackData& OutData) const
{
	OutData.Montage = Attack.Montage;
	const AAscendCharacterBase* Avatar = Cast<AAscendCharacterBase>(GetAvatarActorFromActorInfo());
	OutData.PlayRate = Attack.PlayRate * (Avatar ? Avatar->GetCombatAttackSpeed() : 1.f);
	return OutData.IsValid();
}

void UAscendMeleeAbility::OnAnimationInterruptedNative(FGameplayTag EventTag, const FGameplayEventData& EventData)
{
	Super::OnAnimationInterruptedNative(EventTag, EventData);
	// The montage task reports a replaced swing as "interrupted", which ends this
	// ability without the cancelled flag. Clear the buffered press and the combo
	// progress here, or a queued input would swing again after the interruption.
	if (Combat.IsValid()) { Combat->HandleAttackInterrupted(); }
}

bool UAscendMeleeAbility::ContinueAttack(const FAscendMeleeAttack& NextAttack)
{
	if (!IsActive() || !ActiveMontageTask || !NextAttack.Montage) { return false; }
	// Retire the old task before replacing its montage. Keep this ability and its
	// movement lock alive; old blend-out/completion events must not end the new swing.
	if (UAnimInstance* Anim = GetCurrentActorInfo()->GetAnimInstance())
	{
		if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Attack.Montage))
		{
			Instance->OnMontageBlendingOutStarted.Unbind();
			Instance->OnMontageEnded.Unbind();
		}
	}
	ActiveMontageTask->EndTask(); // AbilityEnded=false: leave the old pose available for blending.
	ActiveMontageTask = nullptr;
	Attack = NextAttack;
	if (StartAnimationAbilityTask(FGameplayEventData())) { return true; }
	K2_CancelAbility();
	return false;
}

bool UAscendMeleeAbility::FinishForMovement(float BlendTime)
{
	if (!IsActive() || !ActiveMontageTask) { return false; }
	auto* Anim = GetCurrentActorInfo()->GetAnimInstance();
	auto* Instance = Anim ? Anim->GetActiveInstanceForMontage(Attack.Montage) : nullptr;
	if (!Instance) { return false; }
	Instance->OnMontageBlendingOutStarted.Unbind();
	Instance->OnMontageEnded.Unbind();
	// Disable only this fading instance: a new attack still owns its root motion.
	Instance->PushDisableRootMotion();
	ActiveMontageTask->EndTask();
	ActiveMontageTask = nullptr;
	Anim->Montage_Stop(FMath::Max(.02f, BlendTime), Attack.Montage);
	// A completed strike preserves the normal combo/finisher grace period.
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	return true;
}

void UAscendMeleeAbility::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo ActivationInfo, bool bReplicate, bool bCancelled)
{
	if (Combat.IsValid()) { Combat->FinishAttack(this, bCancelled); }
	Super::EndAbility(Handle, Info, ActivationInfo, bReplicate, bCancelled);
}
