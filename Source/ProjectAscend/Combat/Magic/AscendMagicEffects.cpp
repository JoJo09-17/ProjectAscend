#include "Combat/Magic/AscendMagicEffects.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AscendGameplayTags.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"

namespace
{
FGameplayModifierInfo PowerModifier(const FGameplayAttribute& Attribute)
{
    FGameplayModifierInfo Modifier;
    Modifier.Attribute = Attribute;
    Modifier.ModifierOp = EGameplayModOp::Additive;
    FSetByCallerFloat Power;
    Power.DataTag = AscendGameplayTags::SetByCaller_Damage;
    Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Power);
    return Modifier;
}
}

UAscendMagicDamageEffect::UAscendMagicDamageEffect()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(PowerModifier(UAscendAttributeSet::GetIncomingDamageAttribute()));
}

UAscendMagicHealingEffect::UAscendMagicHealingEffect()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    Modifiers.Add(PowerModifier(UAscendAttributeSet::GetHealingAttribute()));
}

bool FAscendMagicDamage::Apply(AActor* Source, AActor* Target, UObject* Spell, float Power, const FHitResult& Hit)
{
    if (!IsValid(Source) || !Source->HasAuthority() || !FMath::IsFinite(Power) || Power <= 0.f ||
        !UAscendMeleeCombatComponent::AreHostile(Source, Target)) { return false; }
    auto* Caster = Cast<AAscendCharacterBase>(Source);
    auto* Victim = Cast<AAscendCharacterBase>(Target);
    auto* SourceASC = Caster ? Caster->GetAbilitySystemComponent() : nullptr;
    auto* TargetASC = Victim ? Victim->GetAbilitySystemComponent() : nullptr;
    if (!SourceASC || !TargetASC) { return false; }
    const auto* Definition = Cast<UAscendMagicScrollDefinition>(Spell);
    if (Definition && Definition->LongRangeThreshold > 0.f &&
        FVector::DistSquared(Source->GetActorLocation(),Target->GetActorLocation()) >= FMath::Square(Definition->LongRangeThreshold))
        Power *= 1.f + Definition->LongRangePowerPercent / 100.f;
    auto Context = SourceASC->MakeEffectContext();
    Context.AddInstigator(Source, Source);
    Context.AddSourceObject(Spell);
    Context.AddHitResult(Hit);
    auto Spec = SourceASC->MakeOutgoingSpec(UAscendMagicDamageEffect::StaticClass(), 1.f, Context);
    if (!Spec.IsValid()) { return false; }
    Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Power);
    SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
    if (Caster->CombatFeedback)
    {
        const auto* Enemy = Cast<AAscendEnemyCharacter>(Target);
        Caster->CombatFeedback->PlayHitLanded(Target->GetActorLocation() - Source->GetActorLocation(),
            (Enemy ? Enemy->GetReceivedHitFeedbackScale() : 1.f) * (Definition ? Definition->HitFeedbackScale : 1.f));
        if (Definition && !Caster->IsDead()) { Caster->CombatFeedback->PlayLocalHitStop(Definition->HitStopSeconds); }
    }
    if (Definition && Victim->CombatFeedback && !Victim->IsDead()) { Victim->CombatFeedback->PlayLocalHitStop(Definition->HitStopSeconds); }
    return true;
}
