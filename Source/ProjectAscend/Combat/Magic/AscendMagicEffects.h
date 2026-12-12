#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "AscendMagicEffects.generated.h"

/** Spell power is authored on the scroll, independent of the equipped weapon's element. */
UCLASS()
class PROJECTASCEND_API UAscendMagicDamageEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UAscendMagicDamageEffect();
};

UCLASS()
class PROJECTASCEND_API UAscendMagicHealingEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UAscendMagicHealingEffect();
};

struct PROJECTASCEND_API FAscendMagicDamage
{
    /** Uses the normal target damage pipeline (defense, hit reaction, death, damage numbers). */
    static bool Apply(AActor* Source, AActor* Target, UObject* Spell, float Power, const FHitResult& Hit);
};
