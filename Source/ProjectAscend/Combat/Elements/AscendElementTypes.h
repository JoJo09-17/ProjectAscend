#pragma once

#include "CoreMinimal.h"
#include "AscendElementTypes.generated.h"

/** Shared by players, enemies and elemental dragons. Never reorder serialized values. */
UENUM(BlueprintType)
enum class EAscendElement : uint8
{
	None = 0 UMETA(DisplayName="无元素"),
	Wind = 1 UMETA(DisplayName="风"),
	Thunder = 2 UMETA(DisplayName="雷"),
	Water = 3 UMETA(DisplayName="水"),
	Fire = 4 UMETA(DisplayName="火"),
	Earth = 5 UMETA(DisplayName="土")
};
