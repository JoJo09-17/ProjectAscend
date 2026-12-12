#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscendCombatHUDData.generated.h"

class APawn;
class UTexture2D;

/** Read-only snapshot of the action that the controller actually routes an input slot to. */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendHUDSkillState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 InputSlot = 0;
	UPROPERTY(BlueprintReadOnly) FGameplayTag InputTag;
	/** Melee skill DA or GAS definition; presentation is resolved separately by the HUD profile. */
	UPROPERTY(BlueprintReadOnly) TObjectPtr<UObject> SourceAsset;
	UPROPERTY(BlueprintReadOnly) FText DisplayName;
	UPROPERTY(BlueprintReadOnly) TSoftObjectPtr<UTexture2D> Icon;
	UPROPERTY(BlueprintReadOnly) float CooldownRemaining = 0.f;
	UPROPERTY(BlueprintReadOnly) float CooldownDuration = 0.f;
	UPROPERTY(BlueprintReadOnly) float EnergyCost = 0.f;
	UPROPERTY(BlueprintReadOnly) bool bOccupied = false;
	UPROPERTY(BlueprintReadOnly) bool bActive = false;
	UPROPERTY(BlueprintReadOnly) bool bResourceBlocked = false;
	UPROPERTY(BlueprintReadOnly) bool bAvailable = false;
	UPROPERTY(BlueprintReadOnly) FString KeyboardLabel;
	UPROPERTY(BlueprintReadOnly) FString GamepadLabel;
	/** Stable diagnostic reason; the visual HUD may translate or omit it. */
	UPROPERTY(BlueprintReadOnly) FString StatusReason;
};

UCLASS()
class PROJECTASCEND_API UAscendCombatHUDData : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** Does not activate abilities, spend resources, or alter their cooldowns. */
	UFUNCTION(BlueprintPure, Category="Ascend|HUD")
	static FAscendHUDSkillState QuerySkill(APawn* Pawn, int32 InputSlot);
};
