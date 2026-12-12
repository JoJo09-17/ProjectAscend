#include "Combat/AscendFighterSkillProfile.h"
#include "AscendGameplayTags.h"

UAscendFighterSkillProfile::UAscendFighterSkillProfile()
{
    InputTag = AscendGameplayTags::InputTag_Ability_Slot3;
    RushFeedback.ShakeDuration=.075f;
    RushFeedback.ShakeLocationAmplitude=.65f;
    RushFeedback.ShakeRotationAmplitude=.16f;
    RushFeedback.ShakeFrequency=30.f;
    RushFeedback.KickAmplitude=.45f;
    RushFeedback.KickRotation=.06f;
    RushFeedback.RumbleIntensity=.25f;
    RushFeedback.RumbleDuration=.07f;
}
