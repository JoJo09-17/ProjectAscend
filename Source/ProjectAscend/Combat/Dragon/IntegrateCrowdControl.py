"""One-time, narrowly anchored source integration for independent stagger ownership."""
from pathlib import Path
root = Path(__file__).resolve().parents[2]
def edit(path, old, new):
    p = root/path
    s = p.read_text(encoding='utf-8-sig')
    if new in s: return
    assert old in s, (path, old)
    p.write_text(s.replace(old, new), encoding='utf-8')

edit('Character/Base/AscendCharacterBase.h', '\tbool TryInterruptNormalAttack();', '\tbool TryInterruptNormalAttack();\n\tvoid InterruptCombatForStagger();\n\tUFUNCTION(BlueprintPure, Category="Combat") bool IsStaggered() const;\n\tUPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat") TObjectPtr<class UAscendCrowdControlComponent> CrowdControl;')
p='Character/Base/AscendCharacterBase.cpp'
edit(p, '#include "AscendCharacterBase.h"', '#include "AscendCharacterBase.h"\n#include "Combat/AscendCrowdControlComponent.h"')
edit(p, '\tPrimaryActorTick.bCanEverTick = false;', '\tPrimaryActorTick.bCanEverTick = false;\n\tCrowdControl = CreateDefaultSubobject<UAscendCrowdControlComponent>(TEXT("CrowdControl"));')
edit(p, 'if (IsDead() || (IsRangedAttacking()', 'if (IsDead() || IsStaggered() || (IsRangedAttacking()')
edit(p, '\tif (IsDead()) { return false; }', '\tif (IsDead() || IsStaggered()) { return false; }')
edit(p, 'bool AAscendCharacterBase::TryInterruptNormalAttack()', '''bool AAscendCharacterBase::IsStaggered() const { return CrowdControl && CrowdControl->IsStaggered(); }

void AAscendCharacterBase::InterruptCombatForStagger()
{
    if (UAnimMontage* Attack = ActiveRangedMontage.Get())
    {
        // Retire identity before stopping the montage so old release notifies are inert.
        OnRangedAttackEnded(Attack, true);
        if (auto* Anim = GetMesh()->GetAnimInstance()) { Anim->Montage_Stop(.1f, Attack); }
    }
    if (MeleeCombat) { MeleeCombat->CancelAttack(); }
}

bool AAscendCharacterBase::TryInterruptNormalAttack()''')
edit(p, 'void AAscendCharacterBase::HandleDeathStarted()\n{', 'void AAscendCharacterBase::HandleDeathStarted()\n{\n\tif (CrowdControl) { CrowdControl->ClearStagger(); }')
p='Character/Player/AscendCharacterMovementComponent.cpp'
edit(p, '#include "AscendCharacterMovementComponent.h"', '#include "AscendCharacterMovementComponent.h"\n#include "Character/Base/AscendCharacterBase.h"')
edit(p, ' return Combat && Combat->IsAttackMovementLocked() ?', ' const auto* Avatar = Cast<AAscendCharacterBase>(CharacterOwner);\n return (Avatar && Avatar->IsStaggered()) || (Combat && Combat->IsAttackMovementLocked()) ?')
edit(p, ' Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);', ' if (const auto* Avatar = Cast<AAscendCharacterBase>(CharacterOwner); Avatar && Avatar->IsStaggered()) { Acceleration = FVector::ZeroVector; bHasRequestedVelocity = false; }\n Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);')
p='Player/AscendPlayerController.h'
edit(p, '\tvoid FireLightAttack();', '\tvoid FireLightAttack();\n\tvoid ClearCombatInputForStagger();')
p='Player/AscendPlayerController.cpp'
edit(p, 'void AAscendPlayerController::FireLightAttack()', '''void AAscendPlayerController::ClearCombatInputForStagger()
{
    bQueuedRangedAttack = false;
    GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
    PendingMagnetTarget.Reset();
    ResetSprintInput();
}

void AAscendPlayerController::FireLightAttack()''')
edit(p, 'if (Avatar && Avatar->IsDead()) { return; }', 'if (Avatar && (Avatar->IsDead() || Avatar->IsStaggered())) { return; }')
edit(p, 'if (!Avatar || Avatar->IsDead() || !Profile)', 'if (!Avatar || Avatar->IsDead() || Avatar->IsStaggered() || !Profile)')
edit(p, 'void AAscendPlayerController::Input_AbilityInputTagPressed(FGameplayTag InputTag)\n{', 'void AAscendPlayerController::Input_AbilityInputTagPressed(FGameplayTag InputTag)\n{\n\tif (const auto* Hero = Cast<AAscendCharacterBase>(GetPawn()); Hero && Hero->IsStaggered()) { return; }')
edit(p, '\tAPawn* ControlledPawn = GetPawn();', '\tAPawn* ControlledPawn = GetPawn();\n\tif (const auto* Hero = Cast<AAscendCharacterBase>(ControlledPawn); Hero && Hero->IsStaggered()) { return; }')
p='Player/AscendPlayerControllerGamepad.cpp'
edit(p, '(Avatar && Avatar->IsDead())', '(Avatar && (Avatar->IsDead() || Avatar->IsStaggered()))')
p='AbilitySystem/AscendAbilitySystemComponent.cpp'
edit(p, '#include "AbilitySystem/AscendAbilitySystemComponent.h"', '#include "AbilitySystem/AscendAbilitySystemComponent.h"\n#include "Character/Base/AscendCharacterBase.h"')
edit(p, 'bool UAscendAbilitySystemComponent::IsAbilityInputBlocked() const\n{', 'bool UAscendAbilitySystemComponent::IsAbilityInputBlocked() const\n{\n\tif (const auto* Hero = Cast<AAscendCharacterBase>(GetAvatarActor()); Hero && Hero->IsStaggered()) { return true; }')
p='AbilitySystem/Abilities/AscendGameplayAbility.cpp'
edit(p, '\tif (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))', '\tconst auto* Hero = ActorInfo ? Cast<AAscendCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;\n\tif (Hero && !Hero->IsDead() && Hero->IsStaggered()) { return false; }\n\tif (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))')
for p in ['Combat/AscendMeleeCombatComponent.cpp','Combat/AscendMeleeCombatSkill.cpp']:
    edit(p, 'Character->IsDead() || !Profile', 'Character->IsDead() || Character->IsStaggered() || !Profile')
print('Stagger integration complete')
