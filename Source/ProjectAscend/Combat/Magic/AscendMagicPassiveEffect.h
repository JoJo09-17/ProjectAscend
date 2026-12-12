#pragma once
#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "AscendMagicPassiveEffect.generated.h"

/** One removable effect for the equipped passive slots, never an attribute-base edit. */
UCLASS()
class PROJECTASCEND_API UAscendMagicPassiveEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UAscendMagicPassiveEffect();
};
