#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "World/Journey/AscendJourneyDefinition.h"
#include "AscendJourneySubsystem.generated.h"

class UAscendJourneySaveGame;

UENUM(BlueprintType)
enum class EAscendJourneyReturnTarget : uint8 { Entrance, Camp };

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyArrival
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) TSoftObjectPtr<UWorld> Map;
    UPROPERTY(BlueprintReadOnly) FName PointId;
    UPROPERTY(BlueprintReadOnly) FName ChapterId;
    UPROPERTY(BlueprintReadOnly) bool bResetVitals = true;
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyDungeonContext
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName ChapterId;
    UPROPERTY(BlueprintReadOnly) FName DungeonId;
    UPROPERTY(BlueprintReadOnly) FName EntrancePointId;
    UPROPERTY(BlueprintReadOnly) FName CampId;
    UPROPERTY(BlueprintReadOnly) TSoftObjectPtr<UWorld> WorldMap;
    UPROPERTY(BlueprintReadOnly) TSoftObjectPtr<UWorld> DungeonMap;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAscendJourneyProgressChanged);

/** One local journey slot; world travel and pawn rebuilding belong to the flow layer. */
UCLASS()
class PROJECTASCEND_API UAscendJourneySubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    /** Tests may select their own unique slot before loading; gameplay uses the default single slot. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Journey|Save") FString SaveSlotName = TEXT("ProjectAscendJourney");
    UPROPERTY(BlueprintAssignable, Category="Journey") FAscendJourneyProgressChanged OnProgressChanged;
    /** Cached after success: repeated map setup never discards an active dungeon/arrival. */
    UFUNCTION(BlueprintCallable, Category="Journey|Save") bool LoadOrCreate(UAscendJourneyDefinition* InDefinition);
    /** Explicit destructive choice; the only operation permitted to replace an unreadable save. */
    UFUNCTION(BlueprintCallable, Category="Journey|Save") bool NewJourney(UAscendJourneyDefinition* InDefinition);
    UFUNCTION(BlueprintCallable, Category="Journey|Save") bool Save();
    UFUNCTION(BlueprintPure, Category="Journey|Save") bool HasDiskSave() const;
    UFUNCTION(BlueprintPure, Category="Journey|Save") bool IsReady() const;
    UFUNCTION(BlueprintPure, Category="Journey|Save") bool IsSaveWriteBlocked() const { return bLoadFailed; }
    UFUNCTION(BlueprintPure, Category="Journey|Save") FText GetLastError() const { return LastError; }
    UFUNCTION(BlueprintPure, Category="Journey") UAscendJourneyDefinition* GetDefinition() const { return Definition; }
    const UAscendJourneySaveGame* GetState() const { return State; }
    UFUNCTION(BlueprintPure, Category="Journey") FName GetActiveCampId() const;
    UFUNCTION(BlueprintPure, Category="Journey") FName GetProfessionId() const;
    UFUNCTION(BlueprintPure, Category="Journey") EAscendElement GetElement() const;
    UFUNCTION(BlueprintPure, Category="Journey") int32 GetCompletedDungeonRuns() const;
    UFUNCTION(BlueprintPure, Category="Journey") FGuid GetProgressionId() const;
    UFUNCTION(BlueprintCallable, Category="Journey") bool ActivateCamp(FName CampId);
    UFUNCTION(BlueprintCallable, Category="Journey") bool CompleteRepair(FName RepairId);
    UFUNCTION(BlueprintPure, Category="Journey") bool HasFlag(FName StableId) const;
    UFUNCTION(BlueprintPure, Category="Journey") bool CanDescend() const;
    bool SelectProfession(FName Id, EAscendElement Element);
    UFUNCTION(BlueprintCallable, Category="Journey") bool SavePlayerChoice(AActor* Player);
    UFUNCTION(BlueprintCallable, Category="Journey") bool RestorePlayerChoice(AActor* Player);
    /** Only the new journey's authored entrance should call BeginDungeon. Legacy SkyCity has no context. */
    UFUNCTION(BlueprintCallable, Category="Journey|Dungeon") bool BeginDungeon(FName DungeonId, FName EntrancePointId);
    UFUNCTION(BlueprintPure, Category="Journey|Dungeon") bool HasActiveDungeonContext() const { return bDungeonActive; }
    UFUNCTION(BlueprintPure, Category="Journey|Dungeon") bool IsDungeonContextForMap(FName MapPackage) const;
    UFUNCTION(BlueprintPure, Category="Journey|Dungeon") FAscendJourneyDungeonContext GetDungeonContext() const { return DungeonContext; }
    UFUNCTION(BlueprintCallable, Category="Journey|Dungeon") bool RecordDungeonVictory(FName DungeonId);
    /** Queues arrival and clears only the session dungeon context. Does not OpenLevel. */
    UFUNCTION(BlueprintCallable, Category="Journey|Dungeon") bool EndDungeon(EAscendJourneyReturnTarget Target);
    UFUNCTION(BlueprintCallable, Category="Journey|Travel") bool QueueCampArrival();
    UFUNCTION(BlueprintCallable, Category="Journey|Travel") bool QueueWorldArrival(FName PointId);
    UFUNCTION(BlueprintCallable, Category="Journey|Travel") bool QueueDescentArrival();
    UFUNCTION(BlueprintPure, Category="Journey|Travel") bool HasPendingArrival() const { return bArrivalPending; }
    UFUNCTION(BlueprintCallable, Category="Journey|Travel") bool ConsumeArrival(FAscendJourneyArrival& OutArrival);
private:
    bool ValidateState(const UAscendJourneySaveGame* Candidate, FText& OutError) const;
    bool Commit(UAscendJourneySaveGame* Candidate, bool bExplicitNew = false);
    UAscendJourneySaveGame* CopyState() const;
    void UpdateChapterUnlock(UAscendJourneySaveGame& Candidate) const;
    bool Fail(const FString& Message);
    UPROPERTY(Transient) TObjectPtr<UAscendJourneyDefinition> Definition;
    UPROPERTY(Transient) TObjectPtr<UAscendJourneySaveGame> State;
    UPROPERTY(Transient) FText LastError;
    UPROPERTY(Transient) FAscendJourneyDungeonContext DungeonContext;
    UPROPERTY(Transient) FAscendJourneyArrival PendingArrival;
    bool bLoadFailed = false;
    bool bDungeonActive = false;
    // Session receipt: boss death and the return portal may both retry the same victory.
    bool bDungeonVictoryRecorded = false;
    bool bArrivalPending = false;
    FString LoadedSlotName;
};
