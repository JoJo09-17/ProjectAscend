#include "UI/AscendCombatHUDProfile.h"
#include "UI/AscendElementUIProfile.h"

const FAscendHUDSkillArt* UAscendCombatHUDProfile::FindSkillArt(const UObject* Source) const
{
    if (!Source) { return nullptr; }
    const FSoftObjectPath Path(Source);
    return Skills.FindByPredicate([&Path](const FAscendHUDSkillArt& Art) { return Art.SkillAsset.ToSoftObjectPath() == Path; });
}

UAscendCombatHUDProfile* UAscendCombatHUDProfile::GetDefaultProfile()
{
    if (auto* Profile = LoadObject<UAscendCombatHUDProfile>(nullptr,TEXT("/Game/UI/Elements/HUD/DA_CombatHUD.DA_CombatHUD"))) { return Profile; }
    auto* Fallback = GetMutableDefault<UAscendCombatHUDProfile>();
    Fallback->ElementStyle = UAscendElementUIProfile::GetDefaultProfile();
    return Fallback;
}
