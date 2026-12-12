#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendJourneySaveGame.generated.h"

/** Permanent journey progress only. Dungeon rooms, build ranks and carried units are never serialized. */
UCLASS()
class PROJECTASCEND_API UAscendJourneySaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    static constexpr int32 CurrentVersion = 3;
    // Keep v1's serialization default: old saves can omit this property entirely.
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) int32 SaveVersion = 1;
    /** A new journey starts a new character progression profile, even at the same camp. */
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) FGuid ProgressionId;
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) FName ChapterId = TEXT("Tianqiong");
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) FName ActiveCampId = TEXT("Camp.WindwayStation");
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) FName ProfessionId = TEXT("Saber");
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) EAscendElement Element = EAscendElement::Wind;
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) TSet<FName> ActivatedCampIds;
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) TSet<FName> CompletedRepairIds;
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) TSet<FName> ClearedDungeonIds;
    /** Complete dungeon runs, including replays. Room clears, retreat and death never count. */
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) int32 CompletedDungeonRuns = 0;
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) TSet<FName> CompletedChapterIds;
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) TSet<FName> UnlockedDescentIds;
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) int32 Revision = 0;
    UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly) FDateTime SavedAtUtc;
};
