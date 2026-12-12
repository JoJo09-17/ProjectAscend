#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicPassiveEffect.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_ScrollMaxHealth, "SetByCaller.Scroll.MaxHealth");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_ScrollMaxMana, "SetByCaller.Scroll.MaxMana");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_ScrollDamage, "SetByCaller.Scroll.Damage");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_ScrollAttackSpeed, "SetByCaller.Scroll.AttackSpeed");

namespace
{
struct FPreserveScrollVitals
{
    UAbilitySystemComponent* ASC;
    float Health;
    float Mana;
    explicit FPreserveScrollVitals(UAbilitySystemComponent* InASC) : ASC(InASC),
        Health(ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute())),
        Mana(ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute())) {}
    ~FPreserveScrollVitals()
    {
        // Max-attribute changes proportionally adjust current values in the attribute set.
        // Preserve the absolute resource amount, capped at the final maximum; never grant a refill.
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),
            FMath::Clamp(Health, 0.f, ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute())));
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),
            FMath::Clamp(Mana, 0.f, ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute())));
    }
};
float BonusFactor(float Percent) { return 1.f + FMath::Clamp(Percent, 0.f, 300.f) / 100.f; }
float DiscountFactor(float Percent) { return 1.f - FMath::Clamp(Percent, 0.f, 80.f) / 100.f; }
}

UAscendMagicPassiveEffect::UAscendMagicPassiveEffect()
{
    DurationPolicy = EGameplayEffectDurationType::Infinite;
    const FGameplayAttribute Attributes[] = { UAscendAttributeSet::GetMaxHealthAttribute(), UAscendAttributeSet::GetMaxManaAttribute(),
        UAscendAttributeSet::GetDamageAttribute(), UAscendAttributeSet::GetAttackSpeedAttribute() };
    const FGameplayTag Tags[] = { TAG_ScrollMaxHealth, TAG_ScrollMaxMana, TAG_ScrollDamage, TAG_ScrollAttackSpeed };
    for (int32 Index = 0; Index < 4; ++Index)
    {
        FGameplayModifierInfo Modifier; Modifier.Attribute = Attributes[Index]; Modifier.ModifierOp = EGameplayModOp::Additive;
        FSetByCallerFloat Value; Value.DataTag = Tags[Index];
        Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Value); Modifiers.Add(Modifier);
    }
}

void UAscendMagicScrollComponent::RefreshPassiveBonuses()
{
    if (bRefreshingPassives) { return; }
    TGuardValue<bool> Guard(bRefreshingPassives, true);
    auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    auto* ASC = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
    auto* Spellbook = GetSpellbook();
    if (bPassivesSuspended || !IsEnabled() || !Hero || !Hero->HasAuthority() || Hero->IsDead() || !ASC ||
        ASC->GetAvatarActor() != Hero || !Spellbook || !Spellbook->IsReady() ||
        !ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
    { ClearPassiveBonuses(); return; }
    const EAscendElement Element = GetCurrentElement();
    // None can be a transient startup state before the player's travel selection is restored.
    // An explicit None change hides the selection without erasing any element's configuration.
    if (!bHandlingElementChange && Element != EAscendElement::None && !Spellbook->SelectCharacterLoadout(Element, GetCurrentProfession()))
    { LastCastFailure = Spellbook->GetLastError(); }
    FAscendScrollPassiveBonuses Next;
    for (const auto* Scroll : Spellbook->GetEquippedPassiveScrolls())
        if (Element != EAscendElement::None && Scroll && Scroll->SupportsElement(Element) && Scroll->SupportsProfession(GetCurrentProfession()) && Scroll->IsPassive() && Scroll->IsValidDefinition())
        { Next.Add(Scroll->PassiveBonuses); }
    if (PassiveASC.Get() == ASC && AppliedBonuses.Equals(Next) &&
        (!Next.HasAttributeBonuses() || ASC->GetActiveGameplayEffect(PassiveEffect))) { return; }
    if (PassiveASC.Get() != ASC) { ClearPassiveBonuses(); }
    FPreserveScrollVitals Preserve(ASC);
    if (PassiveEffect.IsValid()) { ASC->RemoveActiveGameplayEffect(PassiveEffect); PassiveEffect.Invalidate(); }
    PassiveASC = ASC;
    AppliedBonuses = FAscendScrollPassiveBonuses();
    if (Next.HasAttributeBonuses())
    {
        auto Context = ASC->MakeEffectContext(); Context.AddSourceObject(this);
        auto Spec = ASC->MakeOutgoingSpec(UAscendMagicPassiveEffect::StaticClass(), 1.f, Context);
        if (!Spec.IsValid()) { return; }
        Spec.Data->SetSetByCallerMagnitude(TAG_ScrollMaxHealth, Next.MaxHealth);
        Spec.Data->SetSetByCallerMagnitude(TAG_ScrollMaxMana, Next.MaxMana);
        Spec.Data->SetSetByCallerMagnitude(TAG_ScrollDamage, Next.Damage);
        Spec.Data->SetSetByCallerMagnitude(TAG_ScrollAttackSpeed, Next.AttackSpeed);
        PassiveEffect = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
        if (!PassiveEffect.IsValid()) { return; }
    }
    AppliedBonuses = Next;
}

void UAscendMagicScrollComponent::ClearPassiveBonuses()
{
    if (auto* ASC = PassiveASC.Get(); ASC && PassiveEffect.IsValid())
    {
        FPreserveScrollVitals Preserve(ASC);
        ASC->RemoveActiveGameplayEffect(PassiveEffect);
    }
    PassiveEffect.Invalidate(); PassiveASC.Reset(); AppliedBonuses = FAscendScrollPassiveBonuses();
}

void UAscendMagicScrollComponent::SuspendPassiveBonuses()
{
    bPassivesSuspended = true;
    ClearPassiveBonuses();
}

void UAscendMagicScrollComponent::ResumePassiveBonuses()
{
    bPassivesSuspended = false;
    RefreshPassiveBonuses();
}

void UAscendMagicScrollComponent::OnPassiveOwnerDied(AAscendCharacterBase* Victim)
{
    if (Victim == GetOwner()) { CancelFireActions(); FinishFieldCharge(false); ClearPassiveBonuses(); }
}

float UAscendMagicScrollComponent::GetEffectiveEnergyCost(const UAscendMagicScrollDefinition* Spell) const
{
    return Spell && !Spell->IsPassive() && FMath::IsFinite(Spell->EnergyCost)
        ? FMath::Max(0.f, Spell->EnergyCost) * DiscountFactor(AppliedBonuses.SpellCostPercent) : 0.f;
}

float UAscendMagicScrollComponent::GetEffectiveCooldown(const UAscendMagicScrollDefinition* Spell) const
{
    return Spell && !Spell->IsPassive() && FMath::IsFinite(Spell->CooldownSeconds)
        ? FMath::Max(.05f, Spell->CooldownSeconds * DiscountFactor(AppliedBonuses.SpellCooldownPercent)) : 0.f;
}

float UAscendMagicScrollComponent::GetEffectivePulseForwardOffset(const UAscendMagicScrollDefinition* Spell) const
{
    return Spell ? Spell->PulseForwardOffset * BonusFactor(AppliedBonuses.SpellRangePercent) : 0.f;
}

UAscendMagicScrollDefinition* UAscendMagicScrollComponent::MakeSpellSnapshot(const UAscendMagicScrollDefinition* Definition) const
{
    if (!Definition || Definition->IsPassive() || !Definition->IsValidDefinition()) { return nullptr; }
    auto* Snapshot = DuplicateObject<UAscendMagicScrollDefinition>(Definition, GetTransientPackage());
    Snapshot->EnergyCost = GetEffectiveEnergyCost(Definition);
    Snapshot->CooldownSeconds = GetEffectiveCooldown(Definition);
    Snapshot->AreaHealing *= BonusFactor(AppliedBonuses.HealingPercent);
    Snapshot->DrainFraction = FMath::Min(1.f, Snapshot->DrainFraction * BonusFactor(AppliedBonuses.HealingPercent));
    Snapshot->Power *= BonusFactor(Definition->Execution == EAscendScrollExecution::Heal ? AppliedBonuses.HealingPercent : AppliedBonuses.SpellPowerPercent);
    if (Definition->bKindling) Snapshot->BurnPower *= BonusFactor(AppliedBonuses.SpellPowerPercent);
    if (Definition->Execution == EAscendScrollExecution::FireThread)
        Snapshot->FinalExplosionPower *= BonusFactor(AppliedBonuses.SpellPowerPercent);
    Snapshot->Range *= BonusFactor(AppliedBonuses.SpellRangePercent);
    Snapshot->PulseForwardOffset = GetEffectivePulseForwardOffset(Definition);
    Snapshot->Radius *= BonusFactor(AppliedBonuses.SpellRadiusPercent);
    Snapshot->ProjectileSpeed *= BonusFactor(AppliedBonuses.ProjectileSpeedPercent);
    return Snapshot;
}

bool UAscendMagicScrollComponent::EquipPassiveScroll(int32 Slot, FName SpellId)
{
    RefreshPassiveBonuses();
    if (!CanConfigure(LastCastFailure)) { return false; }
    if (!SpellId.IsNone() && !CanEquipElement(GetSpellbook()->GetCatalog()->FindScroll(SpellId), LastCastFailure)) { return false; }
    const bool bEquipped = GetSpellbook()->EquipPassiveScroll(Slot, SpellId);
    if (!bEquipped) { LastCastFailure = GetSpellbook()->GetLastError(); }
    return bEquipped;
}
