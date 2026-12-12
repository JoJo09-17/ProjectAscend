#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "Combat/Magic/AscendScrollProfession.h"
#include "Combat/Progression/AscendCharacterProgressionDefinition.h"
#include "AscendSpellbookSubsystem.generated.h"

class UAscendMagicScrollCatalog;
class UAscendMagicScrollDefinition;

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendElementScrollLoadout
{
    GENERATED_BODY()
    FAscendElementScrollLoadout() { EquippedSpells.SetNum(3); EquippedPassives.SetNum(3); }
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FName> EquippedSpells;
    UPROPERTY(SaveGame, BlueprintReadOnly) TArray<FName> EquippedPassives;
};

USTRUCT()
struct FAscendProfessionScrollLoadout
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TMap<EAscendElement, FAscendElementScrollLoadout> Elements;
};

UCLASS()
class PROJECTASCEND_API UAscendSpellbookSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    // Keep the original serialization default: v1 saves can omit this property.
    // Fresh/migrated v4 states explicitly set 4 so the tag is always serialized.
    UPROPERTY(SaveGame) int32 Version = 1;
    UPROPERTY(SaveGame) TArray<FName> LearnedSpells;
    // Retained only for v1/v2 deserialization. v3 stores all equipment per element.
    UPROPERTY(SaveGame) TArray<FName> EquippedSpells;
    UPROPERTY(SaveGame) TArray<FName> EquippedPassives;
    UPROPERTY(SaveGame) TMap<EAscendElement, FAscendElementScrollLoadout> ElementLoadouts;
    UPROPERTY(SaveGame) EAscendElement SelectedElement = EAscendElement::None;
    /** v5: ElementLoadouts belongs to SelectedProfession; the other two professions live here. */
    UPROPERTY(SaveGame) EAscendScrollProfession SelectedProfession = EAscendScrollProfession::Saber;
    UPROPERTY(SaveGame) TMap<EAscendScrollProfession, FAscendProfessionScrollLoadout> OtherProfessionLoadouts;
    // v4: actual ownership and XP share a transaction with the combat receipt.
    // LearnedSpells remains the historical superset used to validate saved loadouts.
    UPROPERTY(SaveGame) TArray<FName> AcquiredScrolls;
    UPROPERTY(SaveGame) TMap<int32,FName> ArcherPassiveSlots;
    UPROPERTY(SaveGame) TMap<FName,int32> ScrollRanks;
    void Acquire(FName Id, int32 MaxRank)
    {
        const int32 Previous = AcquiredScrolls.Contains(Id) ? FMath::Max(1,ScrollRanks.FindRef(Id)) : 0;
        if (MaxRank > 1) ScrollRanks.Add(Id,FMath::Min(MaxRank,Previous+1));
        LearnedSpells.AddUnique(Id);
        AcquiredScrolls.AddUnique(Id);
    }
    UPROPERTY(SaveGame) bool bGMScrollLevelsUnlocked = false;
    UPROPERTY(SaveGame) int64 TotalExperience = 0;
    UPROPERTY(SaveGame) FGuid ProgressionJourneyId;
    UPROPERTY(SaveGame) TArray<FGuid> ProcessedCombatReceipts;
    UPROPERTY(SaveGame) bool bPendingLegacyProgressionMigration = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAscendSpellbookChanged);

/** Local journey's permanent spellbook, independent of pawn/death/dungeon run state. */
UCLASS()
class PROJECTASCEND_API UAscendSpellbookSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    UPROPERTY(BlueprintAssignable) FAscendSpellbookChanged OnChanged;
    UFUNCTION(BlueprintCallable, Category="Magic|Save") bool InitializeBook(UAscendMagicScrollCatalog* InCatalog);
    UFUNCTION(BlueprintPure, Category="Magic") bool IsReady() const { return State != nullptr && !bLoadFailed; }
    /** Storage failures can retry; malformed/future saves require an explicit recovery action. */
    bool CanRetryInitialization() const { return !IsReady() && !bLoadFailed; }
    UFUNCTION(BlueprintPure, Category="Magic") UAscendMagicScrollCatalog* GetCatalog() const { return Catalog; }
    UFUNCTION(BlueprintPure, Category="Magic") FText GetLastError() const { return LastError; }
    UFUNCTION(BlueprintPure, Category="Magic") int32 GetScrollRank(FName Id) const;
    UFUNCTION(BlueprintPure, Category="Magic") bool IsLearned(FName SpellId) const;
    UFUNCTION(BlueprintPure, Category="Magic") TArray<UAscendMagicScrollDefinition*> GetLearnedScrolls() const;
    UFUNCTION(BlueprintPure, Category="Magic") UAscendMagicScrollDefinition* GetScrollForSlot(int32 Slot) const;
    UFUNCTION(BlueprintPure, Category="Magic") UAscendMagicScrollDefinition* GetPassiveScrollForSlot(int32 Slot) const;
    UFUNCTION(BlueprintPure, Category="Magic") TArray<UAscendMagicScrollDefinition*> GetEquippedPassiveScrolls() const;
    UFUNCTION(BlueprintPure, Category="Magic") EAscendElement GetSelectedLoadoutElement() const;
    UFUNCTION(BlueprintPure, Category="Magic") EAscendScrollProfession GetSelectedProfession() const;
    bool SelectCharacterLoadout(EAscendElement Element, EAscendScrollProfession Profession);
    UFUNCTION(BlueprintPure, Category="Magic|Progression") int32 GetCompletionProgress() const { return CompletionProgress; }
    /** Synchronize authoritative journey progress and permanently learn every eligible reward in one write. */
    UFUNCTION(BlueprintCallable, Category="Magic|Progression") bool ApplyCompletionProgress(int32 CompletedRuns);
    UFUNCTION(BlueprintPure, Category="Character|Progression") int32 GetCharacterLevel() const;
    UFUNCTION(BlueprintPure, Category="Character|Progression") int64 GetTotalExperience() const;
    UFUNCTION(BlueprintPure, Category="Character|Progression") int64 GetExperienceInLevel() const;
    UFUNCTION(BlueprintPure, Category="Character|Progression") int64 GetExperienceToNextLevel() const;
    UFUNCTION(BlueprintPure, Category="Character|Progression") float GetExperienceFraction() const;
    UFUNCTION(BlueprintPure, Category="Character|Progression") bool IsAtMaxLevel() const;
    UFUNCTION(BlueprintPure, Category="Character|Progression") FText GetLastRewardMessage() const { return LastRewardMessage; }
    UFUNCTION(BlueprintPure, Category="Character|Progression") int32 GetRewardRevision() const { return RewardRevision; }
    /** Journey identity owns resets; only a successful transaction publishes new ownership/XP. */
    UFUNCTION(BlueprintCallable, Category="Character|Progression") bool SynchronizeJourney(FGuid JourneyId, int32 LegacyCompletedRuns);
    /** Returns true once this receipt is durably committed (including an already processed receipt). */
    UFUNCTION(BlueprintCallable, Category="Character|Progression") bool QueueCombatReward(FGuid ReceiptId, EAscendProgressionRewardKind Kind, EAscendElement Element);
    UFUNCTION(BlueprintCallable, Category="Character|Progression") bool RetryPendingCombatRewards();
    bool QueueWorldCombatReward(FGuid ReceiptId, EAscendProgressionRewardKind Kind, EAscendElement Element, UWorld* World, FVector Location);
    bool CollectWorldScroll(class AAscendDroppedScroll* Pickup);
    void RefreshWorldScrolls();
    UFUNCTION(BlueprintPure, Category="Character|Progression") bool HasPendingCombatRewards() const { return !PendingCombatRewards.IsEmpty(); }
    /** Switch the visible configuration atomically. None exposes empty slots without deleting any element's history. */
    bool SelectElementLoadout(EAscendElement Element);
    UFUNCTION(BlueprintCallable, Category="Magic") bool LearnScroll(FName SpellId);
    UFUNCTION(BlueprintCallable, Category="Magic") bool LearnScrolls(const TArray<FName>& SpellIds);
    /** Native mutation; gameplay callers must pass through the component's safe-point and element gates. */
    bool EquipScroll(int32 Slot, FName SpellId);
    bool EquipPassiveScroll(int32 Slot, FName SpellId);
    /** Compatibility entry point: selects the element's saved loadout; never erases other element loadouts. */
    bool ClearIncompatibleSlots(EAscendElement Element);
    UFUNCTION(BlueprintPure, Category="Magic") float GetCooldownRemaining(FName SpellId) const;
    float GetGlobalCooldownRemaining() const;
#if !UE_BUILD_SHIPPING
    bool GMAddXP(int64 Amount);
    bool GMUnlockScrolls();
    bool GMResetProgression();
    void GMSetNoCooldown(bool bEnable);
    bool GMHasNoCooldown() const { return bGMNoCooldown; }
#endif
    void CommitCast(const UAscendMagicScrollDefinition* Scroll);
    /** Native-only alternate save profile, set before initialization (automation/explicit profiles). */
    bool SetSaveSlotName(const FString& InSlot);
    bool ValidateState(const UAscendSpellbookSaveGame* Candidate) const;
private:
    UAscendSpellbookSaveGame* CreateStarterState();
    bool Commit(UAscendSpellbookSaveGame* Candidate, const FText* RewardMessage = nullptr);
    bool EquipInGroup(int32 Slot, FName SpellId, bool bPassive);
    bool IsProgressionUnlocked(FName SpellId) const;
    bool UsesLevelDropProgression() const;
    bool HasSynchronizedJourney() const;
    const FAscendElementScrollLoadout* GetSelectedLoadout() const;
    double GetSessionSeconds() const;
    UPROPERTY(Transient) TObjectPtr<UAscendMagicScrollCatalog> Catalog;
    UPROPERTY(Transient) TObjectPtr<UAscendSpellbookSaveGame> State;
    UPROPERTY(EditDefaultsOnly, Category="Magic|Save") FString SaveSlotName = TEXT("ProjectAscendSpellbook");
    FText LastError;
    FText LastRewardMessage;
    int32 RewardRevision = 0;
    bool bLoadFailed = false;
    // Journey owns and persists this count. Never trust a separate spellbook save for progression.
    int32 CompletionProgress = 0;
    FGuid RequestedJourneyId;
    struct FPendingCombatReward
    {
        FGuid ReceiptId;
        FGuid JourneyId;
        EAscendProgressionRewardKind Kind = EAscendProgressionRewardKind::Normal;
        EAscendElement Element = EAscendElement::None;
        float ChanceRoll = 0.f;
        float SelectionRoll = 0.f;
        bool bPrepared = false;
        bool bRequiresPickup = false;
        int64 Experience = 0;
        FName ScrollId;
    };
    TArray<FPendingCombatReward> PendingCombatRewards;
    struct FWorldScroll
    {
        TWeakObjectPtr<UWorld> World;
        TWeakObjectPtr<class AAscendDroppedScroll> Actor;
        FVector Location = FVector::ZeroVector;
        FGuid JourneyId;
        FName ScrollId;
    };
    TMap<FGuid, FWorldScroll> WorldScrolls;
    bool bProcessingCombatRewards = false;
    bool bSynchronizingJourney = false;
    TMap<FName, double> ReadyTimes;
#if !UE_BUILD_SHIPPING
    bool bGMNoCooldown = false;
#endif
    double GlobalReadyTime = 0.;
    mutable TWeakObjectPtr<UWorld> ClockWorld;
    mutable double LastWorldSeconds = 0.;
    mutable double SessionSeconds = 0.;
};
