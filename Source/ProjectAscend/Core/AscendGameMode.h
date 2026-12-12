#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AscendGameMode.generated.h"

/**
 * Default game mode for ProjectAscend. Configures player state, HUD, and pawn classes.
 */
UCLASS()
class PROJECTASCEND_API AAscendGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* Controller) override;
};
