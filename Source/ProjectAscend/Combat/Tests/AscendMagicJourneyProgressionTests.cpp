#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "World/Journey/AscendJourneyDefinition.h"
#include "World/Journey/AscendJourneySaveGame.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

namespace AscendMagicJourneyProgressionTests
{
const FName DungeonId(TEXT("SkyCitySideHall"));

/** Legacy completion compatibility only. Production uses level-gated actual drops.
 * Every fixture owns a transient catalog copy and two GUID save paths; no player assets/saves are edited. */
struct FFixture
{
    const FString Token = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString JourneySlot = TEXT("AscendScrollJourney_") + Token;
    const FString BookSlot = TEXT("AscendScrollProgression_") + Token;
    TStrongObjectPtr<UGameInstance> Session{NewObject<UGameInstance>(GEngine)};
    TStrongObjectPtr<UAscendJourneyDefinition> Definition{NewObject<UAscendJourneyDefinition>()};
    TStrongObjectPtr<UAscendMagicScrollCatalog> Catalog;
    TStrongObjectPtr<UAscendJourneySubsystem> Journey;
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book;

    FFixture() : Catalog(NewLegacyCatalog()), Journey(NewJourneyReader()), Book(NewBookReader()) {}
    ~FFixture()
    {
        for (const FString& Slot : {JourneySlot, BookSlot})
        {
            // Nonrecursive cleanup is confined to this fixture's two exact GUID paths.
            IFileManager::Get().DeleteDirectory(*Path(Slot), false, false);
            UGameplayStatics::DeleteGameInSlot(Slot, 0);
        }
    }
    static FString Path(const FString& Slot)
    { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), Slot + TEXT(".sav")); }
    UAscendMagicScrollCatalog* NewLegacyCatalog() const
    {
        const auto* Authored = LoadObject<UAscendMagicScrollCatalog>(nullptr,
            TEXT("/Game/Combat/Magic/DA_MagicScrollCatalog.DA_MagicScrollCatalog"));
        if (!Authored) { return nullptr; }
        auto* Legacy = DuplicateObject<UAscendMagicScrollCatalog>(Authored, Session.Get());
        Legacy->bUnlockByLevelDrops = false;
        Legacy->bUnlockByDungeonCompletions = true;
        Legacy->Scrolls.RemoveAll([](const auto& Scroll) { return Scroll && Scroll->RequiredLevel > 8; });
        // This fixture reconstructs the pre-profession catalog. Never relax current assets.
        for (auto& Scroll : Legacy->Scrolls)
        {
            Scroll = DuplicateObject<UAscendMagicScrollDefinition>(Scroll,Legacy);
            Scroll->Profession = EAscendScrollProfession::Common;
            if (Scroll->Execution == EAscendScrollExecution::WeaponAttack) { Scroll->Execution = EAscendScrollExecution::Pulse; }
        }
        // Keep the authored five starters and old reward graph for compatibility coverage.
        return Legacy;
    }
    UAscendJourneySubsystem* NewJourneyReader() const
    {
        auto* Result = NewObject<UAscendJourneySubsystem>(Session.Get());
        Result->SaveSlotName = JourneySlot;
        return Result;
    }
    UAscendSpellbookSubsystem* NewBookReader() const
    {
        auto* Result = NewObject<UAscendSpellbookSubsystem>(Session.Get());
        Result->SetSaveSlotName(BookSlot);
        return Result;
    }
    bool Initialize() const
    {
        return Catalog.IsValid() && !Catalog->bUnlockByLevelDrops && Catalog->bUnlockByDungeonCompletions && Catalog->IsValidCatalog()
            && Journey->LoadOrCreate(Definition.Get()) && Book->InitializeBook(Catalog.Get())
            && Book->ApplyCompletionProgress(Journey->GetCompletedDungeonRuns());
    }
    UAscendMagicScrollDefinition* Scroll(EAscendElement Element, int32 Required, bool bPassive) const
    {
        for (const auto& Entry : Catalog->Scrolls)
            if (Entry && Entry->Element == Element && Entry->IsPassive() == bPassive
                && Catalog->GetRequiredCompletions(Entry->SpellId) == Required) { return Entry; }
        return nullptr;
    }
    bool BlockWrites(const FString& Slot, TArray<uint8>& OriginalBytes) const
    {
        return FFileHelper::LoadFileToArray(OriginalBytes, *Path(Slot))
            && UGameplayStatics::DeleteGameInSlot(Slot, 0)
            && IFileManager::Get().MakeDirectory(*Path(Slot), true);
    }
    bool RestoreWrites(const FString& Slot, const TArray<uint8>& OriginalBytes) const
    {
        return IFileManager::Get().DeleteDirectory(*Path(Slot), false, false)
            && FFileHelper::SaveArrayToFile(OriginalBytes, *Path(Slot));
    }
};

bool ContainsAsciiProperty(const TArray<uint8>& Bytes, const ANSICHAR* Name)
{
    const int32 Size = FCStringAnsi::Strlen(Name) + 1;
    for (int32 Index = 0; Index + Size <= Bytes.Num(); ++Index)
        if (FMemory::Memcmp(Bytes.GetData() + Index, Name, Size) == 0) { return true; }
    return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicJourneyUnlockTest, "Ascend.Magic.Progression.LegacyCompletion.JourneyVictoriesAndSavedElementLoadouts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicJourneyUnlockTest::RunTest(const FString&)
{
    using namespace AscendMagicJourneyProgressionTests;
    FFixture F;
    if (!TestTrue(TEXT("Transient legacy-completion catalog and both isolated saves initialize"), F.Initialize())) { return false; }
    TestEqual(TEXT("A new journey has no victories"), F.Journey->GetCompletedDungeonRuns(), 0);
    TestEqual(TEXT("A new personal collection exposes only five basics"), F.Book->GetLearnedScrolls().Num(), 5);
    for (EAscendElement Element : {EAscendElement::Wind, EAscendElement::Water, EAscendElement::Earth, EAscendElement::Thunder, EAscendElement::Fire})
    {
        if (!TestTrue(TEXT("Each element has its own initial configuration"), F.Book->SelectElementLoadout(Element))) { return false; }
        auto* Starter = F.Scroll(Element, 0, false);
        if (!TestNotNull(TEXT("Each element has exactly one authored starter"), Starter)) { return false; }
        TestEqual(TEXT("The basic spell begins in that element's slot one"), F.Book->GetScrollForSlot(1), Starter);
        TestNull(TEXT("Initial active slot two is empty"), F.Book->GetScrollForSlot(2));
        TestNull(TEXT("Initial active slot three is empty"), F.Book->GetScrollForSlot(3));
        TestEqual(TEXT("Initial passives are not auto-equipped"), F.Book->GetEquippedPassiveScrolls().Num(), 0);
    }
    TestFalse(TEXT("A dungeon victory without entrance context is rejected"), F.Journey->RecordDungeonVictory(DungeonId));
    TestTrue(TEXT("Repair progress remains usable"), F.Journey->CompleteRepair(TEXT("WindwayWest")));
    TestEqual(TEXT("A repair does not count as a completed dungeon"), F.Journey->GetCompletedDungeonRuns(), 0);
    TestTrue(TEXT("Refreshing after a repair preserves the progression gate"), F.Book->ApplyCompletionProgress(F.Journey->GetCompletedDungeonRuns()));
    TArray<FName> AllIds;
    for (const auto& Scroll : F.Catalog->Scrolls) { AllIds.Add(Scroll->SpellId); }
    TestFalse(TEXT("Reading an all-scroll library cannot bypass required victories"), F.Book->LearnScrolls(AllIds));
    TestEqual(TEXT("Rejected reading and repair leave just five visible spells"), F.Book->GetLearnedScrolls().Num(), 5);
    TestTrue(TEXT("A retreat attempt begins"), F.Journey->BeginDungeon(DungeonId, DungeonId));
    TestTrue(TEXT("An unfinished dungeon can be abandoned"), F.Journey->EndDungeon(EAscendJourneyReturnTarget::Entrance));
    TestEqual(TEXT("Retreat never counts as a victory"), F.Journey->GetCompletedDungeonRuns(), 0);

    const int32 ExpectedCounts[] = {5, 20, 35, 50, 60};
    for (int32 Count = 1; Count <= 4; ++Count)
    {
        if (!TestTrue(TEXT("A fresh complete run starts through its authored entrance"), F.Journey->BeginDungeon(DungeonId, DungeonId)) ||
            !TestTrue(TEXT("The boss-completion callback records the run"), F.Journey->RecordDungeonVictory(DungeonId))) { return false; }
        const int32 Revision = F.Journey->GetState()->Revision;
        TestTrue(TEXT("The return-portal retry accepts an already recorded victory"), F.Journey->RecordDungeonVictory(DungeonId));
        TestEqual(TEXT("Boss and return callbacks cannot count the same run twice"), F.Journey->GetCompletedDungeonRuns(), Count);
        TestEqual(TEXT("Duplicate callbacks do not write another progress revision"), F.Journey->GetState()->Revision, Revision);
        TestTrue(TEXT("Legacy completion mode releases its retained reward tier"), F.Book->ApplyCompletionProgress(F.Journey->GetCompletedDungeonRuns()));
        TestEqual(FString::Printf(TEXT("Legacy victory %d exposes the old tier's collection size"), Count), F.Book->GetLearnedScrolls().Num(), ExpectedCounts[Count]);
        TestTrue(TEXT("The successful run ends at its entrance"), F.Journey->EndDungeon(EAscendJourneyReturnTarget::Entrance));
    }

    auto* FireActive = F.Scroll(EAscendElement::Fire, 4, false);
    auto* FirePassive = F.Scroll(EAscendElement::Fire, 4, true);
    auto* WindActive = F.Scroll(EAscendElement::Wind, 3, false);
    auto* WindPassive = F.Scroll(EAscendElement::Wind, 2, true);
    if (!TestNotNull(TEXT("Late fire active exists"), FireActive) || !TestNotNull(TEXT("Late fire passive exists"), FirePassive) ||
        !TestNotNull(TEXT("Late wind active exists"), WindActive) || !TestNotNull(TEXT("Wind passive exists"), WindPassive)) { return false; }
    TestTrue(TEXT("Fire configuration selected"), F.Book->SelectElementLoadout(EAscendElement::Fire));
    TestTrue(TEXT("Fire active saved in slot two"), F.Book->EquipScroll(2, FireActive->SpellId));
    TestTrue(TEXT("Fire passive saved in slot three"), F.Book->EquipPassiveScroll(3, FirePassive->SpellId));
    F.Book->CommitCast(FireActive);
    TestTrue(TEXT("Wind configuration selected independently"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestTrue(TEXT("Wind active saved in slot three"), F.Book->EquipScroll(3, WindActive->SpellId));
    TestTrue(TEXT("Wind passive saved in slot two"), F.Book->EquipPassiveScroll(2, WindPassive->SpellId));
    TestTrue(TEXT("Returning to fire restores its configuration"), F.Book->SelectElementLoadout(EAscendElement::Fire));
    TestEqual(TEXT("Fire active was not overwritten by wind"), F.Book->GetScrollForSlot(2), FireActive);
    TestEqual(TEXT("Fire passive was not overwritten by wind"), F.Book->GetPassiveScrollForSlot(3), FirePassive);
    TestTrue(TEXT("Changing elements never resets an active spell's cooldown"), F.Book->GetCooldownRemaining(FireActive->SpellId) > 0.f);

    TStrongObjectPtr<UAscendJourneySubsystem> ReloadJourney(F.NewJourneyReader());
    TStrongObjectPtr<UAscendSpellbookSubsystem> ReloadBook(F.NewBookReader());
    if (!TestTrue(TEXT("Journey progress reloads from its own disk file"), ReloadJourney->LoadOrCreate(F.Definition.Get())) ||
        !TestTrue(TEXT("Element configurations reload from the personal file"), ReloadBook->InitializeBook(F.Catalog.Get()))) { return false; }
    TestEqual(TEXT("All four victories survived subsystem reconstruction"), ReloadJourney->GetCompletedDungeonRuns(), 4);
    TestEqual(TEXT("A spellbook alone does not trust previous unlocks as progression"), ReloadBook->GetLearnedScrolls().Num(), 5);
    TestTrue(TEXT("Reloaded authoritative journey progress unlocks saved collection"), ReloadBook->ApplyCompletionProgress(ReloadJourney->GetCompletedDungeonRuns()));
    TestEqual(TEXT("All sixty eligible scrolls return after progress sync"), ReloadBook->GetLearnedScrolls().Num(), 60);
    TestEqual(TEXT("Selected fire active survives reconstruction"), ReloadBook->GetScrollForSlot(2), FireActive);
    TestEqual(TEXT("Selected fire passive survives reconstruction"), ReloadBook->GetPassiveScrollForSlot(3), FirePassive);
    TestTrue(TEXT("Inactive wind configuration also survives reconstruction"), ReloadBook->SelectElementLoadout(EAscendElement::Wind));
    TestEqual(TEXT("Wind active restores to its own slot"), ReloadBook->GetScrollForSlot(3), WindActive);
    TestEqual(TEXT("Wind passive restores to its own slot"), ReloadBook->GetPassiveScrollForSlot(2), WindPassive);

    TestTrue(TEXT("Explicit new journey resets progression"), ReloadJourney->NewJourney(F.Definition.Get()));
    TestEqual(TEXT("New journey completion count is zero"), ReloadJourney->GetCompletedDungeonRuns(), 0);
    TestTrue(TEXT("Reduced journey progress is applied immediately"), ReloadBook->ApplyCompletionProgress(0));
    TestEqual(TEXT("New journey only permits the five basic spells"), ReloadBook->GetLearnedScrolls().Num(), 5);
    TestFalse(TEXT("Previously owned late spells remain locked in the new journey"), ReloadBook->IsLearned(WindActive->SpellId));
    TestNull(TEXT("A locked saved active cannot execute"), ReloadBook->GetScrollForSlot(3));
    TestNull(TEXT("A locked saved passive cannot contribute"), ReloadBook->GetPassiveScrollForSlot(2));
    TStrongObjectPtr<UAscendSpellbookSaveGame> Raw(Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromSlot(F.BookSlot, 0)));
    if (!TestNotNull(TEXT("The raw personal save remains readable"), Raw.Get())) { return false; }
    const auto* WindHistory = Raw->ElementLoadouts.Find(EAscendElement::Wind);
    if (!TestNotNull(TEXT("Locked wind configuration is retained as history"), WindHistory)) { return false; }
    if (!TestEqual(TEXT("Saved active history retains three slots"), WindHistory->EquippedSpells.Num(), 3) ||
        !TestEqual(TEXT("Saved passive history retains three slots"), WindHistory->EquippedPassives.Num(), 3)) { return false; }
    TestEqual(TEXT("The raw locked active ID is preserved"), WindHistory->EquippedSpells[2], WindActive->SpellId);
    TestEqual(TEXT("The raw locked passive ID is preserved"), WindHistory->EquippedPassives[1], WindPassive->SpellId);
    for (int32 Count = 1; Count <= 4; ++Count)
    {
        if (!TestTrue(TEXT("The new journey can earn its own victories"), ReloadJourney->BeginDungeon(DungeonId, DungeonId)) ||
            !TestTrue(TEXT("The new journey victory is persisted"), ReloadJourney->RecordDungeonVictory(DungeonId)) ||
            !TestTrue(TEXT("The new journey rewards synchronize"), ReloadBook->ApplyCompletionProgress(ReloadJourney->GetCompletedDungeonRuns())) ||
            !TestTrue(TEXT("The new journey run ends"), ReloadJourney->EndDungeon(EAscendJourneyReturnTarget::Entrance))) { return false; }
    }
    TestEqual(TEXT("Re-earning progress restores the original wind active without re-equipping"), ReloadBook->GetScrollForSlot(3), WindActive);
    TestEqual(TEXT("Re-earning progress restores the original wind passive without re-equipping"), ReloadBook->GetPassiveScrollForSlot(2), WindPassive);
    TestTrue(TEXT("Fire's saved history is still independent after new-journey progression"), ReloadBook->SelectElementLoadout(EAscendElement::Fire));
    TestEqual(TEXT("Fire's late active returns to its saved slot"), ReloadBook->GetScrollForSlot(2), FireActive);
    TestEqual(TEXT("Fire's late passive returns to its saved slot"), ReloadBook->GetPassiveScrollForSlot(3), FirePassive);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicJourneyMigrationTest, "Ascend.Magic.Progression.LegacyCompletion.JourneyLegacyMigrationAndReadProtection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicJourneyMigrationTest::RunTest(const FString&)
{
    using namespace AscendMagicJourneyProgressionTests;
    FFixture F;
    auto* Legacy = NewObject<UAscendJourneySaveGame>();
    Legacy->ActivatedCampIds.Add(Legacy->ActiveCampId);
    Legacy->ClearedDungeonIds.Add(DungeonId);
    if (!TestTrue(TEXT("Fixture writes a real old journey file"), UGameplayStatics::SaveGameToSlot(Legacy, F.JourneySlot, 0))) { return false; }
    TArray<uint8> LegacyBytes;
    if (!TestTrue(TEXT("Old save bytes are readable"), FFileHelper::LoadFileToArray(LegacyBytes, *F.Path(F.JourneySlot)))) { return false; }
    TestFalse(TEXT("Old default version can genuinely be omitted by UE serialization"), ContainsAsciiProperty(LegacyBytes, "SaveVersion"));
    TestFalse(TEXT("Old absent completion field has no fabricated replay count"), ContainsAsciiProperty(LegacyBytes, "CompletedDungeonRuns"));
    TestFalse(TEXT("The v1 fixture genuinely predates the progression identity field"), ContainsAsciiProperty(LegacyBytes, "ProgressionId"));
    if (!TestTrue(TEXT("Old first-clear progress migrates successfully"), F.Journey->LoadOrCreate(F.Definition.Get())) ||
        !TestTrue(TEXT("The copied legacy-mode spellbook is available"), F.Catalog.IsValid() && F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    TestEqual(TEXT("One proven old dungeon first clear grants one completion"), F.Journey->GetCompletedDungeonRuns(), 1);
    TestEqual(TEXT("Migration writes the current journey version"), F.Journey->GetState()->SaveVersion, UAscendJourneySaveGame::CurrentVersion);
    TestTrue(TEXT("Migrated v1 journey receives a stable progression identity"), F.Journey->GetState()->ProgressionId.IsValid());
    TestTrue(TEXT("Migrated first clear releases the old mode's first tier"), F.Book->ApplyCompletionProgress(F.Journey->GetCompletedDungeonRuns()));
    TestEqual(TEXT("Legacy completion mode exposes its twenty-scroll first tier"), F.Book->GetLearnedScrolls().Num(), 20);

    auto* LegacyV2 = NewObject<UAscendJourneySaveGame>();
    LegacyV2->SaveVersion = 2;
    LegacyV2->ActivatedCampIds.Add(LegacyV2->ActiveCampId);
    LegacyV2->ClearedDungeonIds.Add(DungeonId);
    LegacyV2->CompletedDungeonRuns = 3;
    if (!TestTrue(TEXT("Fixture writes a v2 journey with proven replay count and no GUID"), UGameplayStatics::SaveGameToSlot(LegacyV2, F.JourneySlot, 0))) { return false; }
    TArray<uint8> LegacyV2Bytes;
    if (!TestTrue(TEXT("V2 bytes are readable"), FFileHelper::LoadFileToArray(LegacyV2Bytes, *F.Path(F.JourneySlot)))) { return false; }
    TestFalse(TEXT("V2 fixture genuinely omits the later identity property"), ContainsAsciiProperty(LegacyV2Bytes, "ProgressionId"));
    TStrongObjectPtr<UAscendJourneySubsystem> MigratedV2(F.NewJourneyReader());
    if (!TestTrue(TEXT("A missing GUID in v2 is migrated, not rejected as a corrupt v3"), MigratedV2->LoadOrCreate(F.Definition.Get()))) { return false; }
    TestEqual(TEXT("V2 retains all recorded completions during migration"), MigratedV2->GetCompletedDungeonRuns(), 3);
    TestEqual(TEXT("V2 upgrades to the supported journey version"), MigratedV2->GetState()->SaveVersion, UAscendJourneySaveGame::CurrentVersion);
    const FGuid MigratedIdentity = MigratedV2->GetState()->ProgressionId;
    TestTrue(TEXT("V2 migration assigns a valid identity"), MigratedIdentity.IsValid());
    TStrongObjectPtr<UAscendJourneySubsystem> ReloadV2(F.NewJourneyReader());
    if (!TestTrue(TEXT("Migrated v2 state reloads from disk"), ReloadV2->LoadOrCreate(F.Definition.Get()))) { return false; }
    TestTrue(TEXT("Migration saves the identity so reload cannot mint a different journey"), ReloadV2->GetState()->ProgressionId == MigratedIdentity);
    for (bool bFuture : {true, false})
    {
        auto* Invalid = NewObject<UAscendJourneySaveGame>();
        Invalid->ActivatedCampIds.Add(Invalid->ActiveCampId);
        Invalid->SaveVersion = bFuture ? UAscendJourneySaveGame::CurrentVersion + 1 : UAscendJourneySaveGame::CurrentVersion;
        Invalid->CompletedDungeonRuns = bFuture ? 0 : -1;
        Invalid->ProgressionId = FGuid::NewGuid();
        if (!TestTrue(TEXT("Invalid fixture is written to its own GUID path"), UGameplayStatics::SaveGameToSlot(Invalid, F.JourneySlot, 0))) { return false; }
        TArray<uint8> Before, After;
        if (!TestTrue(TEXT("Invalid file bytes are captured"), FFileHelper::LoadFileToArray(Before, *F.Path(F.JourneySlot)))) { return false; }
        TStrongObjectPtr<UAscendJourneySubsystem> Rejected(F.NewJourneyReader());
        TestFalse(TEXT("Future version or negative completion count is rejected"), Rejected->LoadOrCreate(F.Definition.Get()));
        TestTrue(TEXT("Rejected progression blocks automatic writes"), Rejected->IsSaveWriteBlocked());
        TestFalse(TEXT("Rejected progression does not expose playable state"), Rejected->IsReady());
        TestFalse(TEXT("Auto-save cannot replace the rejected file"), Rejected->Save());
        TestFalse(TEXT("A victory cannot replace the rejected file"), Rejected->RecordDungeonVictory(DungeonId));
        if (!TestTrue(TEXT("Rejected file remains readable"), FFileHelper::LoadFileToArray(After, *F.Path(F.JourneySlot)))) { return false; }
        TestTrue(TEXT("Every byte of rejected progression is preserved"), Before == After);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicJourneyWriteRetryTest, "Ascend.Magic.Progression.LegacyCompletion.VictorySaveFailureAndRetry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicJourneyWriteRetryTest::RunTest(const FString&)
{
    using namespace AscendMagicJourneyProgressionTests;
    FFixture F;
    if (!TestTrue(TEXT("Two isolated progress files initialize"), F.Initialize()) ||
        !TestTrue(TEXT("A valid dungeon context exists before storage fails"), F.Journey->BeginDungeon(DungeonId, DungeonId))) { return false; }
    TArray<uint8> Before;
    if (!TestTrue(TEXT("The fixture blocks only its own exact journey file path"), F.BlockWrites(F.JourneySlot, Before))) { return false; }
    const auto* StateBefore = F.Journey->GetState();
    TestFalse(TEXT("A real disk write failure rejects victory persistence"), F.Journey->RecordDungeonVictory(DungeonId));
    TestTrue(TEXT("Failed victory keeps the previous in-memory state"), F.Journey->GetState() == StateBefore);
    TestEqual(TEXT("Failed victory does not increment completion count"), F.Journey->GetCompletedDungeonRuns(), 0);
    TestFalse(TEXT("Failed victory does not grant the first-clear flag"), F.Journey->HasFlag(DungeonId));
    TestTrue(TEXT("Failed victory leaves the run retryable"), F.Journey->HasActiveDungeonContext());
    TestTrue(TEXT("Book can only see the unchanged authoritative count"), F.Book->ApplyCompletionProgress(F.Journey->GetCompletedDungeonRuns()));
    TestEqual(TEXT("Failed victory grants no scroll tier"), F.Book->GetLearnedScrolls().Num(), 5);
    if (!TestTrue(TEXT("The fixture restores the original file and writable path"), F.RestoreWrites(F.JourneySlot, Before))) { return false; }
    TestTrue(TEXT("The same run can persist once storage recovers"), F.Journey->RecordDungeonVictory(DungeonId));
    TestTrue(TEXT("The return retry is idempotent after successful storage"), F.Journey->RecordDungeonVictory(DungeonId));
    TestEqual(TEXT("The retry counts exactly one completed run"), F.Journey->GetCompletedDungeonRuns(), 1);
    TestTrue(TEXT("Recovered victory unlocks its reward tier"), F.Book->ApplyCompletionProgress(F.Journey->GetCompletedDungeonRuns()));
    TestEqual(TEXT("The recovered tier has exactly twenty scrolls"), F.Book->GetLearnedScrolls().Num(), 20);
    TStrongObjectPtr<UAscendJourneySubsystem> Reload(F.NewJourneyReader());
    TestTrue(TEXT("Retried victory was actually saved"), Reload->LoadOrCreate(F.Definition.Get()));
    TestEqual(TEXT("Disk contains one victory after retries"), Reload->GetCompletedDungeonRuns(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicRewardSaveRetryTest, "Ascend.Magic.Progression.LegacyCompletion.RewardSaveFailureRecoversFromJourney",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicRewardSaveRetryTest::RunTest(const FString&)
{
    using namespace AscendMagicJourneyProgressionTests;
    FFixture F;
    if (!TestTrue(TEXT("Two isolated progress files initialize"), F.Initialize()) ||
        !TestTrue(TEXT("A real dungeon run context begins"), F.Journey->BeginDungeon(DungeonId, DungeonId)) ||
        !TestTrue(TEXT("The completed run is durable before awarding scrolls"), F.Journey->RecordDungeonVictory(DungeonId))) { return false; }
    TArray<uint8> Before;
    if (!TestTrue(TEXT("The fixture blocks only its own spellbook file"), F.BlockWrites(F.BookSlot, Before))) { return false; }
    TestFalse(TEXT("Reward persistence failure is visible to the caller"), F.Book->ApplyCompletionProgress(F.Journey->GetCompletedDungeonRuns()));
    TestEqual(TEXT("Uncommitted reward batch never enters the learned collection"), F.Book->GetLearnedScrolls().Num(), 5);
    TestEqual(TEXT("Spellbook failure cannot roll back a durable journey victory"), F.Journey->GetCompletedDungeonRuns(), 1);
    if (!TestTrue(TEXT("The old personal save is restored when storage recovers"), F.RestoreWrites(F.BookSlot, Before))) { return false; }
    TStrongObjectPtr<UAscendJourneySubsystem> ReloadJourney(F.NewJourneyReader());
    TStrongObjectPtr<UAscendSpellbookSubsystem> ReloadBook(F.NewBookReader());
    if (!TestTrue(TEXT("Durable victory reloads independently"), ReloadJourney->LoadOrCreate(F.Definition.Get())) ||
        !TestTrue(TEXT("Old personal collection still loads"), ReloadBook->InitializeBook(F.Catalog.Get()))) { return false; }
    TestEqual(TEXT("Reloaded journey retains the earned completion"), ReloadJourney->GetCompletedDungeonRuns(), 1);
    TestEqual(TEXT("Missing reward is absent before synchronization"), ReloadBook->GetLearnedScrolls().Num(), 5);
    TestTrue(TEXT("Authoritative progress reissues the missing reward batch"), ReloadBook->ApplyCompletionProgress(ReloadJourney->GetCompletedDungeonRuns()));
    TestEqual(TEXT("Recovery grants the complete first tier exactly once"), ReloadBook->GetLearnedScrolls().Num(), 20);
    TArray<uint8> Awarded, Again;
    if (!TestTrue(TEXT("Recovered reward was saved"), FFileHelper::LoadFileToArray(Awarded, *F.Path(F.BookSlot)))) { return false; }
    TestTrue(TEXT("Repeated progress synchronization is idempotent"), ReloadBook->ApplyCompletionProgress(1));
    if (!TestTrue(TEXT("The reward file remains readable"), FFileHelper::LoadFileToArray(Again, *F.Path(F.BookSlot)))) { return false; }
    TestTrue(TEXT("Repeated synchronization does not rewrite an already granted reward"), Awarded == Again);
    return true;
}
#endif
