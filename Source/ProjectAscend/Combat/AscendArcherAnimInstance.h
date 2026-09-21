#pragma once
#include "Combat/AscendSaberAnimInstance.h"
#include "AscendArcherAnimInstance.generated.h"

/** Archer animation class; shares directional locomotion and interrupt policy with Saber. */
UCLASS(Blueprintable)
class PROJECTASCEND_API UAscendArcherAnimInstance : public UAscendSaberAnimInstance
{
	GENERATED_BODY()
};
