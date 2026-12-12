#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Combat/Progression/AscendCharacterProgressionDefinition.h"
#include "AscendMagicUITestLibrary.generated.h"

/** Editor PIE verification of the real focused spellbook, without native desktop input. */
UCLASS()
class PROJECTASCEND_API UAscendMagicUITestLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** Paired, non-repeating key events from the book's navigation whitelist. Requires modal focus. */
    UFUNCTION(BlueprintCallable, Category="Testing|Magic")
    static bool PressSpellbookKey(FName KeyName);
    /** Live local PIE only. Returns -1 outside the verification viewport. */
    UFUNCTION(BlueprintPure, Category="Testing|Magic")
    static float GetPlayerElementalEnergy();
    /** Live local PIE only; bounded by the real MaxMana attribute. */
    UFUNCTION(BlueprintCallable, Category="Testing|Magic")
    static bool SetPlayerElementalEnergy(float Amount);
    /** Spawn a transient flat casting platform above the level and move only the PIE pawn there. */
    UFUNCTION(BlueprintCallable, Category="Testing|Magic")
    static bool PrepareScrollCastingPlatform();
    /** Local PIE fixture: real player-attributed GAS damage, never a direct XP/loot grant. */
    UFUNCTION(BlueprintCallable, Category="Testing|Magic")
    static bool ApplyPlayerProgressionDamage(AActor* Target, float Damage);
    /** A transient local-PIE target for deterministic progression boundary checks. */
    UFUNCTION(BlueprintCallable, Category="Testing|Magic")
    static AActor* SpawnProgressionTestEnemy(EAscendProgressionRewardKind Kind);
};
