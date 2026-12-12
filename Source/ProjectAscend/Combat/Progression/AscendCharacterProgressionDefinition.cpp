#include "Combat/Progression/AscendCharacterProgressionDefinition.h"

bool UAscendCharacterProgressionDefinition::IsValidDefinition() const
{
    // These bounds keep the entire cumulative curve exact in int64, including designer overrides.
    if (MaxLevel < 1 || MaxLevel > 1000 || BaseExperienceToLevel < 1 || BaseExperienceToLevel > 1000000 ||
        ExperiencePerLevel < 0 || ExperiencePerLevel > 1000000) { return false; }
    for (int32 Reward : {NormalExperience, EliteExperience, BossExperience})
        if (Reward < 0 || Reward > 1000000) { return false; }
    for (float Chance : {NormalDropChance, EliteDropChance, BossDropChance})
        if (!FMath::IsFinite(Chance) || Chance < 0.f || Chance > 1.f) { return false; }
    return true;
}

int64 UAscendCharacterProgressionDefinition::GetExperienceForLevel(int32 Level) const
{
    if (!IsValidDefinition()) { return 0; }
    const int64 Steps = FMath::Clamp(Level, 1, MaxLevel) - 1;
    return Steps * int64(BaseExperienceToLevel) + Steps * (Steps - 1) / 2 * int64(ExperiencePerLevel);
}

int64 UAscendCharacterProgressionDefinition::GetExperienceToNextLevel(int32 Level) const
{
    if (!IsValidDefinition() || Level < 1 || Level >= MaxLevel) { return 0; }
    return int64(BaseExperienceToLevel) + int64(Level - 1) * int64(ExperiencePerLevel);
}

int32 UAscendCharacterProgressionDefinition::GetLevelForExperience(int64 Experience) const
{
    if (!IsValidDefinition() || Experience <= 0) { return 1; }
    int32 Low = 1, High = MaxLevel;
    while (Low < High)
    {
        const int32 Middle = Low + (High - Low + 1) / 2;
        if (GetExperienceForLevel(Middle) <= Experience) { Low = Middle; }
        else { High = Middle - 1; }
    }
    return Low;
}

int64 UAscendCharacterProgressionDefinition::GetRewardExperience(EAscendProgressionRewardKind Kind) const
{
    if (!IsValidDefinition()) { return 0; }
    switch (Kind)
    {
        case EAscendProgressionRewardKind::Normal: return NormalExperience;
        case EAscendProgressionRewardKind::Elite: return EliteExperience;
        case EAscendProgressionRewardKind::Boss: return BossExperience;
        default: return 0;
    }
}

float UAscendCharacterProgressionDefinition::GetDropChance(EAscendProgressionRewardKind Kind) const
{
    if (!IsValidDefinition()) { return 0.f; }
    switch (Kind)
    {
        case EAscendProgressionRewardKind::Normal: return NormalDropChance;
        case EAscendProgressionRewardKind::Elite: return EliteDropChance;
        case EAscendProgressionRewardKind::Boss: return BossDropChance;
        default: return 0.f;
    }
}
