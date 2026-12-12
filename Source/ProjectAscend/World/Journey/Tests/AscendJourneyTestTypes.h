#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "AscendJourneyTestTypes.generated.h"

/** Valid engine save data with the wrong application schema, used by read-protection tests. */
UCLASS()
class UAscendJourneyForeignSaveFixture : public USaveGame
{
    GENERATED_BODY()
};
