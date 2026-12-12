#pragma once

#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeProfile.h"

namespace AscendRangedCombo
{
// Called only when the requested and preceding attack kinds differ.
inline bool AllowsKindChange(const AAscendCharacterBase& Hero, const UAscendMeleeProfile& Profile,
                            bool bHeavy, bool bCharging)
{
    if (Hero.IsPlayerControlled() && Profile.CombatStyle == EAscendCombatProfileStyle::Archer)
    {
        const auto& Inputs = Hero.GetBowComboInputs();
        return bHeavy && bCharging && Inputs.Num() == 3 &&
            Inputs[0] == 0 && Inputs[1] == 0 && Inputs[2] == 0;
    }
    return Profile.bAllowMixedCombos;
}
}
