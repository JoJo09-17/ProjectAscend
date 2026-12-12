#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Progression/AscendCharacterProgressionDefinition.h"

bool FAscendScrollPassiveBonuses::IsValid() const
{
    for (float Value : { MaxHealth, MaxMana, Damage })
        if (!FMath::IsFinite(Value) || Value < 0.f || Value > 10000.f) { return false; }
    if (!FMath::IsFinite(AttackSpeed) || AttackSpeed < 0.f || AttackSpeed > 2.f) { return false; }
    for (float Value : { SpellPowerPercent, SpellCostPercent, SpellCooldownPercent, ProjectileSpeedPercent,
        SpellRangePercent, SpellRadiusPercent, HealingPercent })
        if (!FMath::IsFinite(Value) || Value < 0.f || Value > 100.f) { return false; }
    return !Equals(FAscendScrollPassiveBonuses());
}

bool FAscendScrollPassiveBonuses::HasAttributeBonuses() const
{
    return MaxHealth > 0.f || MaxMana > 0.f || Damage > 0.f || AttackSpeed > 0.f;
}

bool FAscendScrollPassiveBonuses::Equals(const FAscendScrollPassiveBonuses& Other) const
{
    return MaxHealth == Other.MaxHealth && MaxMana == Other.MaxMana && Damage == Other.Damage && AttackSpeed == Other.AttackSpeed
        && SpellPowerPercent == Other.SpellPowerPercent && SpellCostPercent == Other.SpellCostPercent
        && SpellCooldownPercent == Other.SpellCooldownPercent && ProjectileSpeedPercent == Other.ProjectileSpeedPercent
        && SpellRangePercent == Other.SpellRangePercent && SpellRadiusPercent == Other.SpellRadiusPercent && HealingPercent == Other.HealingPercent;
}

void FAscendScrollPassiveBonuses::Add(const FAscendScrollPassiveBonuses& Other)
{
    MaxHealth += Other.MaxHealth; MaxMana += Other.MaxMana; Damage += Other.Damage; AttackSpeed += Other.AttackSpeed;
    SpellPowerPercent += Other.SpellPowerPercent; SpellCostPercent += Other.SpellCostPercent; SpellCooldownPercent += Other.SpellCooldownPercent;
    ProjectileSpeedPercent += Other.ProjectileSpeedPercent; SpellRangePercent += Other.SpellRangePercent;
    SpellRadiusPercent += Other.SpellRadiusPercent; HealingPercent += Other.HealingPercent;
}

bool UAscendMagicScrollDefinition::IsValidDefinition() const
{
    const auto Positive = [](float Value) { return FMath::IsFinite(Value) && Value > 0.f; };
    if (SpellId.IsNone() || DisplayName.IsEmpty() || MaxRank < 1 || MaxRank > 5 || Element > EAscendElement::Earth || (Element == EAscendElement::None && !bArrowMechanic)) { return false; }
    if (bArrowMechanic && (!IsPassive() || Profession != EAscendScrollProfession::Archer)) { return false; }
    if (RequiredLevel < 1 || !FMath::IsFinite(DropWeight) || DropWeight < 0.f) { return false; }
    if (Profession > EAscendScrollProfession::Archer) { return false; }
    const bool bHeavyField = Execution == EAscendScrollExecution::HeavyImpactField;
    const bool bMirage = Execution == EAscendScrollExecution::WaterMirage;
    if (Execution == EAscendScrollExecution::BlastStep &&
        (Element != EAscendElement::Fire || Profession != EAscendScrollProfession::Archer || ProjectileCount != 1 ||
         !Positive(PulseForwardOffset) || !Positive(RetreatSpeed) || !Positive(RetreatLift) || !Positive(VolleyRadius) ||
         !Positive(VolleyPowerScale) || !Positive(VolleyAimDistance) || !Positive(StaggerSeconds) || !Positive(RadialVelocity))) return false;
    if (bKindling || Execution == EAscendScrollExecution::FireThread)
    {
        if (Element != EAscendElement::Fire || Profession != EAscendScrollProfession::Archer ||
            ProjectileCount != 1 || ChainTargets || bPierceEnemies || bReturnsToCaster ||
            !Positive(FireSeconds) || FireSeconds > 30.f) return false;
        if (bKindling)
        {
            if (Execution != EAscendScrollExecution::Projectile || !Positive(BurnPower) ||
                !Positive(SpreadInterval) || SpreadInterval < .2f || SeedLimit < 1 || SeedLimit > 6) return false;
        }
        else if (!Positive(PulseForwardOffset) || !Positive(FinalExplosionPower)) return false;
    }
    const bool bRain = Execution == EAscendScrollExecution::RainArrow;
    const bool bCurtain = Execution == EAscendScrollExecution::WaterCurtain;
    if ((bRain || bCurtain) && (Element != EAscendElement::Water || Profession != EAscendScrollProfession::Archer ||
        ProjectileCount != 1 || !SpellMaterial || !Positive(PulseForwardOffset))) return false;
    if (bRain && (!Positive(RainSpeedScale) || RainSpeedScale > 1.f || !Positive(FinalExplosionPower))) return false;
    if (bCurtain && (!Positive(CurtainHeight) || !Positive(CurtainSeconds) || !Positive(WaveSpeed) || !Positive(WaveDistance)
        || !Positive(StaggerSeconds) || !Positive(RadialVelocity))) return false;
    if (bMirage && (Element != EAscendElement::Water || Profession != EAscendScrollProfession::Archer ||
        !Positive(MirageLifetime) || !Positive(LureRadius) || !Positive(MirageSlowSeconds) || !Positive(MirageSpeedScale) ||
        MirageSpeedScale > 1.f || !SpellMaterial || !Positive(PulseForwardOffset) || ProjectileCount != 1)) return false;
    if (bHeavyField && (Profession != EAscendScrollProfession::Archer || bArrowMechanic)) return false;
    if (Execution == EAscendScrollExecution::Passive) { return PassiveBonuses.IsValid() || (bArrowMechanic && Profession == EAscendScrollProfession::Archer); }
    if (WaveSkips < 0 || WaveSkips > 6) return false;
    if (WaveSkips && (Execution != EAscendScrollExecution::Projectile || Profession != EAscendScrollProfession::Archer ||
        Element != EAscendElement::Water || bPierceEnemies || bReturnsToCaster || ChainTargets || !BubbleMaterial ||
        !Positive(BubbleLiftCm) || !Positive(BubbleSeconds) || BubbleSeconds > 2.f)) return false;
    if (WeaponStage < 0 || WeaponStage > 3 || ContactPulses < 1 || ContactPulses > 4 ||
        !FMath::IsFinite(ContactInterval) || ContactInterval < .1f || ContactInterval > 2.f ||
        !FMath::IsFinite(HitFeedbackScale) || HitFeedbackScale < 0.f || HitFeedbackScale > 4.f ||
        !FMath::IsFinite(HitStopSeconds) || HitStopSeconds < 0.f || HitStopSeconds > .1f ||
        !FMath::IsFinite(ComboPowerPercent) || ComboPowerPercent < 0.f || ComboPowerPercent > 100.f ||
        !FMath::IsFinite(LongRangeThreshold) || LongRangeThreshold < 0.f || LongRangeThreshold > 10000.f ||
        !FMath::IsFinite(LongRangePowerPercent) || LongRangePowerPercent < 0.f || LongRangePowerPercent > 100.f) { return false; }
    if (Execution == EAscendScrollExecution::WeaponAttack &&
        Profession != EAscendScrollProfession::Fighter && Profession != EAscendScrollProfession::Saber) { return false; }
    if (PulseCount < 1 || PulseCount > 12 || !Positive(PulseInterval) || PulseInterval < .1f || PulseInterval > 10.f
        || !FMath::IsFinite(InitialDelay) || InitialDelay < 0.f || InitialDelay > 10.f
        || !FMath::IsFinite(AreaHealing) || AreaHealing < 0.f || AreaHealing > 10000.f
        || !FMath::IsFinite(RadialVelocity) || FMath::Abs(RadialVelocity) > 1500.f
        || !FMath::IsFinite(StaggerSeconds) || StaggerSeconds < 0.f || StaggerSeconds > 2.f
        || !FMath::IsFinite(DrainFraction) || DrainFraction < 0.f || DrainFraction > 1.f
        || ChainTargets < 0 || ChainTargets > 6 || !Positive(ChainRadius) || ChainRadius > 2000.f
        || !FMath::IsFinite(ChainFalloff) || ChainFalloff < .1f || ChainFalloff > 1.f) { return false; }
    // Multi-target pulses cannot recursively chain into each other's primary victims.
    if (Execution != EAscendScrollExecution::Projectile && ChainTargets > 0) { return false; }
    if (!bRain && !bHeavyField && Execution != EAscendScrollExecution::Pulse && (PulseCount > 1 || InitialDelay > 0.f || AreaHealing > 0.f || !bAreaDealsDamage)) { return false; }
    if (!bAreaDealsDamage && AreaHealing <= 0.f) { return false; }
    if (RadialVelocity != 0.f && StaggerSeconds <= 0.f) { return false; }
    return (UsesGroundArrow() || bHeavyField || Execution <= EAscendScrollExecution::Heal || Execution == EAscendScrollExecution::WeaponAttack) && Positive(EnergyCost)
        && Positive(CooldownSeconds) && Positive(GlobalCooldownSeconds) && Positive(Power)
        && Positive(Range) && Positive(Radius) && Positive(ProjectileSpeed)
        && FMath::IsFinite(ArcWidth) && ArcWidth >= 0.f
        && ProjectileCount >= 1 && ProjectileCount <= 7
        && FMath::IsFinite(ProjectileSpreadDegrees) && ProjectileSpreadDegrees >= 0.f && ProjectileSpreadDegrees <= 90.f
        && FMath::IsFinite(PulseForwardOffset) && PulseForwardOffset >= 0.f && PulseForwardOffset <= Range;
}

UAscendMagicScrollDefinition* UAscendMagicScrollCatalog::FindScroll(FName Id) const
{
    for (UAscendMagicScrollDefinition* Scroll : Scrolls) { if (Scroll && Scroll->SpellId == Id) { return Scroll; } }
    return nullptr;
}

int32 UAscendMagicScrollCatalog::GetRequiredCompletions(FName Id) const
{
    if (!FindScroll(Id)) { return INDEX_NONE; }
    if (StarterSpells.Contains(Id)) { return 0; }
    for (const auto& Reward : CompletionRewards)
        if (Reward.ScrollIds.Contains(Id)) { return Reward.RequiredCompletions; }
    return INDEX_NONE;
}

int32 UAscendMagicScrollCatalog::GetRequiredLevel(FName Id) const
{
    const auto* Scroll = FindScroll(Id);
    return Scroll ? Scroll->RequiredLevel : INDEX_NONE;
}

bool UAscendMagicScrollCatalog::IsStarterScroll(FName Id) const
{
    return FindScroll(Id) && StarterSpells.Contains(Id);
}

bool UAscendMagicScrollCatalog::IsValidCatalog() const
{
    if (Scrolls.IsEmpty() || StarterSlots.Num() > 3) { return false; }
    if (bUnlockByLevelDrops && (bUnlockByDungeonCompletions || !ProgressionProfile || !ProgressionProfile->IsValidDefinition())) { return false; }
    TSet<FName> Ids, Equipped;
    for (UAscendMagicScrollDefinition* Scroll : Scrolls)
    {
        if (!Scroll || !Scroll->IsValidDefinition() || Ids.Contains(Scroll->SpellId)) { return false; }
        if (bUnlockByLevelDrops && (Scroll->RequiredLevel > ProgressionProfile->MaxLevel ||
            (StarterSpells.Contains(Scroll->SpellId) ? Scroll->RequiredLevel != 1 : Scroll->DropWeight <= 0.f))) { return false; }
        Ids.Add(Scroll->SpellId);
    }
    TSet<FName> Assigned;
    for (const FName Id : StarterSpells)
    {
        if (!Ids.Contains(Id) || ((bUnlockByDungeonCompletions || bUnlockByLevelDrops) && Assigned.Contains(Id))) { return false; }
        Assigned.Add(Id);
    }
    for (const FName Id : StarterSlots)
    {
        if (Id.IsNone()) { continue; }
        if (!StarterSpells.Contains(Id) || Equipped.Contains(Id) || FindScroll(Id)->IsPassive()) { return false; }
        Equipped.Add(Id);
    }
    for (const auto& Reward : DiscoveryRewards) { if (Reward.Key.IsNone() || !Ids.Contains(Reward.Value)) { return false; } }
    for (const auto& Bundle : DiscoveryBundles)
    {
        if (Bundle.Key.IsNone() || Bundle.Value.ScrollIds.IsEmpty()) { return false; }
        TSet<FName> RewardIds;
        for (FName Id : Bundle.Value.ScrollIds)
        {
            if (!Ids.Contains(Id) || RewardIds.Contains(Id)) { return false; }
            RewardIds.Add(Id);
        }
    }
    if (bUnlockByDungeonCompletions)
    {
        TSet<int32> Thresholds;
        for (const auto& Reward : CompletionRewards)
        {
            if (Reward.RequiredCompletions <= 0 || Thresholds.Contains(Reward.RequiredCompletions) || Reward.ScrollIds.IsEmpty()) { return false; }
            Thresholds.Add(Reward.RequiredCompletions);
            for (FName Id : Reward.ScrollIds)
            {
                if (!Ids.Contains(Id) || Assigned.Contains(Id)) { return false; }
                Assigned.Add(Id);
            }
        }
        if (Assigned.Num() != Ids.Num()) { return false; }
    }
    return true;
}
