#pragma once
#include "CoreMinimal.h"
#include "AscendScrollProfession.generated.h"

UENUM(BlueprintType)
enum class EAscendScrollProfession : uint8 { Common, Saber, Fighter, Archer };

inline FString AscendScrollProfessionName(EAscendScrollProfession Profession)
{
    switch (Profession)
    {
    case EAscendScrollProfession::Saber: return TEXT("剑士专属");
    case EAscendScrollProfession::Fighter: return TEXT("拳师专属");
    case EAscendScrollProfession::Archer: return TEXT("弓手专属");
    default: return TEXT("通用");
    }
}
