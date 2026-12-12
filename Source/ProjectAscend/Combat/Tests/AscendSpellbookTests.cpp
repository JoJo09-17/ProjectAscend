#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Subsystems/SubsystemCollection.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace AscendSpellbookTests
{
struct FFixture
{
    TStrongObjectPtr<UGameInstance> Session{NewObject<UGameInstance>(GEngine)};
    TStrongObjectPtr<UAscendMagicScrollCatalog> Catalog{NewObject<UAscendMagicScrollCatalog>()};
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book;
    FString Slot = TEXT("AscendSpellbookTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FFixture() : Book(NewObject<UAscendSpellbookSubsystem>(Session.Get()))
    {
        for (int32 Index = 0; Index < 4; ++Index)
        {
            auto* Spell = NewObject<UAscendMagicScrollDefinition>(Catalog.Get());
            Spell->SpellId = FName(*FString::Printf(TEXT("test-spell-%d"), Index));
            Spell->DisplayName = FText::FromName(Spell->SpellId);
            Spell->Element = static_cast<EAscendElement>(Index + 1);
            Catalog->Scrolls.Add(Spell);
            if (Index < 3) { Catalog->StarterSpells.Add(Spell->SpellId); Catalog->StarterSlots.Add(Spell->SpellId); }
        }
        Book->SetSaveSlotName(Slot);
    }
    UAscendMagicScrollDefinition* AddScroll(const TCHAR* Name, EAscendElement Element, bool bPassive = false, bool bStarter = false)
    {
        auto* Scroll = NewObject<UAscendMagicScrollDefinition>(Catalog.Get());
        Scroll->SpellId = Name; Scroll->DisplayName = FText::FromString(Name); Scroll->Element = Element;
        if (bPassive) { Scroll->Execution = EAscendScrollExecution::Passive; Scroll->PassiveBonuses.MaxHealth = 2.f; }
        Catalog->Scrolls.Add(Scroll);
        if (bStarter) { Catalog->StarterSpells.Add(Scroll->SpellId); }
        return Scroll;
    }
    void BlockWrites() const
    {
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        // This exact GUID-scoped path is owned by the fixture, never a player's profile.
        IFileManager::Get().MakeDirectory(*Path());
    }
    void RestoreWrites() const { IFileManager::Get().DeleteDirectory(*Path(), false, false); }
    ~FFixture()
    {
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        IFileManager::Get().DeleteDirectory(*Path(), false, false);
    }
    FString Path() const { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), Slot + TEXT(".sav")); }
    UAscendSpellbookSubsystem* Reload() const
    {
        auto* Result = NewObject<UAscendSpellbookSubsystem>(Session.Get());
        Result->SetSaveSlotName(Slot);
        Result->InitializeBook(Catalog.Get());
        return Result;
    }
};

struct FProgressionFixture : FFixture
{
    TArray<UAscendMagicScrollDefinition*> Rewards;
    FProgressionFixture()
    {
        Catalog->bUnlockByDungeonCompletions = true;
        Catalog->StarterSlots.Reset();
        Catalog->StarterSpells.Add(Catalog->Scrolls[3]->SpellId);
        AddScroll(TEXT("earth-basic"), EAscendElement::Earth, false, true);
        Rewards = {
            AddScroll(TEXT("wind-tier-one"), EAscendElement::Wind),
            AddScroll(TEXT("fire-tier-two"), EAscendElement::Fire, true),
            AddScroll(TEXT("earth-tier-three"), EAscendElement::Earth),
            AddScroll(TEXT("wind-tier-four"), EAscendElement::Wind, true)
        };
        for (int32 Index = 0; Index < Rewards.Num(); ++Index)
        {
            FAscendScrollCompletionReward Tier;
            Tier.RequiredCompletions = Index + 1;
            Tier.ScrollIds.Add(Rewards[Index]->SpellId);
            Catalog->CompletionRewards.Add(Tier);
        }
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendArcherSharedScrollsTest, "Ascend.Magic.Spellbook.ArcherSharedScrolls",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendArcherSharedScrollsTest::RunTest(const FString&)
{
    AscendSpellbookTests::FFixture Test;
    auto* Production = LoadObject<UAscendMagicScrollCatalog>(nullptr, TEXT("/Game/Combat/Magic/DA_MagicScrollCatalog.DA_MagicScrollCatalog"));
    if (!TestNotNull(TEXT("Production catalog"), Production)) { return false; }
    const TArray<FName> Ids = {TEXT("archer-fan"), TEXT("archer-freedom"), TEXT("archer-burst")};
    for (FName Id : Ids)
    {
        auto* Scroll = Production->FindScroll(Id);
        if (!TestNotNull(Id.ToString(), Scroll)) { return false; }
        Test.Catalog->Scrolls.Add(Scroll);
    }
    Test.Book->InitializeBook(Test.Catalog.Get());
    TestTrue(TEXT("Learn scrolls in isolated fixture"), Test.Book->LearnScrolls(Ids));
    Test.Book->SelectCharacterLoadout(EAscendElement::Wind, EAscendScrollProfession::Archer);
    for (int32 I=0; I<Ids.Num(); ++I)
        TestTrue(TEXT("Equip shared passive"), Test.Book->EquipPassiveScroll(I+1,Ids[I]));
    auto* Loaded = Test.Reload();
    for (uint8 E=uint8(EAscendElement::Wind); E<=uint8(EAscendElement::Earth); ++E)
    {
        TestTrue(TEXT("Switch Archer element"), Loaded->SelectCharacterLoadout(static_cast<EAscendElement>(E), EAscendScrollProfession::Archer));
        for (int32 I=0; I<Ids.Num(); ++I)
            TestEqual(TEXT("Same scroll after save and element switch"), Loaded->GetPassiveScrollForSlot(I+1), Production->FindScroll(Ids[I]));
    }
    Loaded->SelectCharacterLoadout(EAscendElement::Fire,EAscendScrollProfession::Saber);
    TestTrue(TEXT("Archer passives excluded from Saber"), Loaded->GetEquippedPassiveScrolls().IsEmpty());
    auto* Ranks = NewObject<UAscendSpellbookSaveGame>();
    const int32 MaxRank = Production->FindScroll(Ids[0])->MaxRank;
    for (int32 Expected : {1,2,2})
    {
        Ranks->Acquire(Ids[0],MaxRank);
        TestEqual(TEXT("Fan duplicate rank and cap"),Ranks->ScrollRanks.FindRef(Ids[0]),Expected);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookConfiguredSlotTest, "Ascend.Magic.Spellbook.NativeInitializationUsesConfiguredSlotWithoutIO",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookConfiguredSlotTest::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> Session(NewObject<UGameInstance>(GEngine));
    auto* Defaults = GetMutableDefault<UAscendSpellbookSubsystem>();
    const auto* Property = FindFProperty<FStrProperty>(UAscendSpellbookSubsystem::StaticClass(), TEXT("SaveSlotName"));
    if (!TestNotNull(TEXT("PIE can configure the reflected save slot"), Property)) { return false; }
    FString& DefaultSlot = *Property->ContainerPtrToValuePtr<FString>(Defaults);
    const FString OriginalSlot = DefaultSlot;
    const FString IsolatedSlot = TEXT("AscendSpellbookInitTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    {
        TGuardValue<FString> Override(DefaultSlot, IsolatedSlot);
        TStrongObjectPtr<UAscendSpellbookSubsystem> Book(NewObject<UAscendSpellbookSubsystem>(Session.Get()));
        TestTrue(TEXT("Reproduce native field reset before subsystem initialization"), Book->SetSaveSlotName(TEXT("ProjectAscendSpellbook")));
        FSubsystemCollection<UGameInstanceSubsystem> Collection;
        Book->Initialize(Collection); // Do not initialize the game instance or other subsystems.
        TestEqual(TEXT("Initialize copies the configured CDO slot"), Property->GetPropertyValue_InContainer(Book.Get()), IsolatedSlot);
        TestFalse(TEXT("Subsystem initialization does not load a book"), Book->IsReady());
        TestNull(TEXT("Subsystem initialization does not load a catalog"), Book->GetCatalog());
        TestEqual(TEXT("Subsystem initialization does not infer journey progress"), Book->GetCompletionProgress(), 0);
        TestFalse(TEXT("Subsystem initialization creates no disk save"), UGameplayStatics::DoesSaveGameExist(IsolatedSlot, 0));
        TestTrue(TEXT("Native test profiles can still override before book loading"), Book->SetSaveSlotName(IsolatedSlot + TEXT("_Override")));
    }
    TestEqual(TEXT("Test restores the original CDO profile"), DefaultSlot, OriginalSlot);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookLoadoutTest, "Ascend.Magic.Spellbook.PermanentLearningAndThreeSlots",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookLoadoutTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FFixture F;
    auto* SecondWind = F.AddScroll(TEXT("second-wind"), EAscendElement::Wind);
    TestTrue(TEXT("Catalog validates"), F.Catalog->IsValidCatalog());
    if (!TestTrue(TEXT("New personal book saves starters"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    const FName Fire = F.Catalog->Scrolls[3]->SpellId;
    TestEqual(TEXT("An unselected book exposes no element"), F.Book->GetSelectedLoadoutElement(), EAscendElement::None);
    TestNull(TEXT("An unselected book has no active fallback"), F.Book->GetScrollForSlot(1));
    TestFalse(TEXT("None cannot equip even a learned scroll"), F.Book->EquipScroll(1, F.Catalog->StarterSlots[0]));
    TestTrue(TEXT("Wind loadout selected"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestFalse(TEXT("A locked scroll cannot be equipped"), F.Book->EquipScroll(1, Fire));
    TestFalse(TEXT("Invalid slot is rejected"), F.Book->EquipScroll(4, F.Catalog->StarterSlots[0]));
    TestFalse(TEXT("Unknown scroll cannot be learned"), F.Book->LearnScroll(TEXT("missing")));
    TestFalse(TEXT("Invalid discovery bundle is rejected atomically"), F.Book->LearnScrolls({Fire, TEXT("missing")}));
    TestFalse(TEXT("Partial discovery bundle does not leak learning"), F.Book->IsLearned(Fire));
    TestTrue(TEXT("Reading permanently learns"), F.Book->LearnScroll(Fire));
    TestTrue(TEXT("Reading again is idempotent"), F.Book->LearnScroll(Fire));
    TestEqual(TEXT("No duplicate learned scrolls"), F.Book->GetLearnedScrolls().Num(), 4);
    TestFalse(TEXT("Native equip cannot bypass selected-element restriction"), F.Book->EquipScroll(2, Fire));
    TestTrue(TEXT("Learn another same-element spell"), F.Book->LearnScroll(SecondWind->SpellId));
    TestTrue(TEXT("Second wind spell occupies third slot"), F.Book->EquipScroll(3, SecondWind->SpellId));
    TestTrue(TEXT("Equipped spell can move by atomic swap"), F.Book->EquipScroll(1, SecondWind->SpellId));
    TestEqual(TEXT("Requested slot has second wind"), F.Book->GetScrollForSlot(1), SecondWind);
    TestEqual(TEXT("Displaced spell returns to source slot"), F.Book->GetScrollForSlot(3), F.Catalog->Scrolls[0].Get());
    TestTrue(TEXT("A slot can be left empty"), F.Book->EquipScroll(3, NAME_None));
    TestNull(TEXT("Empty slot has no fallback skill"), F.Book->GetScrollForSlot(3));
    TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
    TestTrue(TEXT("New session reads actual disk save"), Reloaded->IsReady());
    TestTrue(TEXT("Discovery survives the new session"), Reloaded->IsLearned(Fire));
    TestEqual(TEXT("Selected element survives reload"), Reloaded->GetSelectedLoadoutElement(), EAscendElement::Wind);
    TestEqual(TEXT("Configured slots survive reload"), Reloaded->GetScrollForSlot(1), SecondWind);
    TestNull(TEXT("An intentionally empty slot survives reload"), Reloaded->GetScrollForSlot(3));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookCooldownTest, "Ascend.Magic.Spellbook.CooldownFollowsSpellNotSlot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookCooldownTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FFixture F;
    if (!F.Book->InitializeBook(F.Catalog.Get())) { AddError(TEXT("Fixture save failed")); return false; }
    TestTrue(TEXT("Select wind"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    auto* Spell = F.Catalog->Scrolls[0].Get();
    F.Book->CommitCast(Spell);
    TestTrue(TEXT("Accepted cast enters cooldown"), F.Book->GetCooldownRemaining(Spell->SpellId) > 0.f);
    TestTrue(TEXT("Move equipped spell"), F.Book->EquipScroll(3, Spell->SpellId));
    TestTrue(TEXT("Moving cannot refresh cooldown"), F.Book->GetCooldownRemaining(Spell->SpellId) > 0.f);
    F.Book->EquipScroll(3, NAME_None);
    F.Book->EquipScroll(1, Spell->SpellId);
    TestTrue(TEXT("Unequip and equip cannot refresh cooldown"), F.Book->GetCooldownRemaining(Spell->SpellId) > 0.f);
    TestTrue(TEXT("Switch away"), F.Book->SelectElementLoadout(EAscendElement::Fire));
    TestTrue(TEXT("Switch through None"), F.Book->SelectElementLoadout(EAscendElement::None));
    TestTrue(TEXT("Switch back"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestTrue(TEXT("Switching elements cannot refresh cooldown"), F.Book->GetCooldownRemaining(Spell->SpellId) > 0.f);
    TestTrue(TEXT("Global cooldown also survives configuration changes"), F.Book->GetGlobalCooldownRemaining() > 0.f);
    TestTrue(TEXT("Pawn reinitialization reuses the same book"), F.Book->InitializeBook(F.Catalog.Get()));
    TestTrue(TEXT("Reinitialization preserves cooldown"), F.Book->GetCooldownRemaining(Spell->SpellId) > 0.f);
    TestEqual(TEXT("Other spells retain their independent cooldowns"), F.Book->GetCooldownRemaining(F.Catalog->Scrolls[1]->SpellId), 0.f);
    TestTrue(TEXT("Legacy catalog can receive progress synchronization"), F.Book->ApplyCompletionProgress(99));
    TestFalse(TEXT("Progress-disabled catalogs do not grant every scroll"), F.Book->IsLearned(F.Catalog->Scrolls[3]->SpellId));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookCorruptSaveTest, "Ascend.Magic.Spellbook.ProtectsUnreadableAndFutureSave",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookCorruptSaveTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FFixture F;
    auto* Future = NewObject<UAscendSpellbookSaveGame>();
    Future->Version = 99;
    Future->LearnedSpells = F.Catalog->StarterSpells;
    Future->EquippedSpells = F.Catalog->StarterSlots;
    if (!TestTrue(TEXT("Future format fixture saved"), UGameplayStatics::SaveGameToSlot(Future, F.Slot, 0))) { return false; }
    TArray<uint8> Before, After;
    if (!TestTrue(TEXT("Future fixture bytes loaded"), FFileHelper::LoadFileToArray(Before, *F.Path()))) { return false; }
    TestFalse(TEXT("Future save is not downgraded"), F.Book->InitializeBook(F.Catalog.Get()));
    TestFalse(TEXT("Blocked load cannot learn"), F.Book->LearnScroll(F.Catalog->Scrolls[3]->SpellId));
    TestFalse(TEXT("Blocked load cannot equip"), F.Book->EquipScroll(1, F.Catalog->StarterSlots[0]));
    FFileHelper::LoadFileToArray(After, *F.Path());
    TestTrue(TEXT("Future save remains byte-identical"), Before == After);
    FFileHelper::SaveStringToFile(TEXT("not-a-save"), *F.Path());
    TestFalse(TEXT("Unreadable save remains blocked"), F.Book->InitializeBook(F.Catalog.Get()));
    FString Content;
    FFileHelper::LoadFileToString(Content, *F.Path());
    TestEqual(TEXT("Unreadable file is preserved"), Content, FString(TEXT("not-a-save")));

    // Locate fields in the known-good engine-produced header rather than
    // depending on the current engine branch length or custom-version count.
    constexpr int32 BranchLengthOffset = 4 * sizeof(int32) + 3 * sizeof(uint16) + sizeof(uint32);
    if (!TestTrue(TEXT("Fixture contains an engine branch header"), Before.Num() > BranchLengthOffset + int32(sizeof(int32)))) { return false; }
    int32 BranchLength = 0;
    FMemory::Memcpy(&BranchLength, Before.GetData() + BranchLengthOffset, sizeof(BranchLength));
    const int64 BranchBytes = FMath::Abs(int64(BranchLength)) * (BranchLength < 0 ? sizeof(uint16) : sizeof(uint8));
    const int64 CustomFormatOffset = BranchLengthOffset + int64(sizeof(int32)) + BranchBytes;
    if (!TestTrue(TEXT("Fixture contains custom-version header"), CustomFormatOffset + 2 * int64(sizeof(int32)) < Before.Num())) { return false; }
    int32 CustomCount = 0;
    FMemory::Memcpy(&CustomCount, Before.GetData() + CustomFormatOffset + sizeof(int32), sizeof(CustomCount));
    const int64 ClassNameOffset = CustomFormatOffset + 2 * int64(sizeof(int32)) + int64(CustomCount) * 20;
    if (!TestTrue(TEXT("Fixture contains a class-name header"), CustomCount >= 0 && ClassNameOffset > 64 && ClassNameOffset + int64(sizeof(int32)) + 1 < Before.Num())) { return false; }

    auto RejectWithoutWrite = [&](const TCHAR* Label, const TArray<uint8>& InvalidBytes)
    {
        if (!TestTrue(FString(Label) + TEXT(" fixture saved"), UGameplayStatics::SaveDataToSlot(InvalidBytes, F.Slot, 0))) { return; }
        TestFalse(FString(Label) + TEXT(" is rejected"), F.Book->InitializeBook(F.Catalog.Get()));
        TestFalse(FString(Label) + TEXT(" cannot learn"), F.Book->LearnScroll(F.Catalog->Scrolls[3]->SpellId));
        TestTrue(FString(Label) + TEXT(" remains readable as bytes"), UGameplayStatics::LoadDataFromSlot(After, F.Slot, 0));
        TestTrue(FString(Label) + TEXT(" remains byte-identical"), InvalidBytes == After);
    };
    TArray<uint8> TruncatedHeader = Before;
    TruncatedHeader.SetNum(int32(ClassNameOffset + sizeof(int32) + 1));
    RejectWithoutWrite(TEXT("Truncated class-name header"), TruncatedHeader);
    TArray<uint8> InvalidCustomFormat = Before;
    const int32 UnsupportedCustomFormat = MAX_int32;
    FMemory::Memcpy(InvalidCustomFormat.GetData() + CustomFormatOffset, &UnsupportedCustomFormat, sizeof(UnsupportedCustomFormat));
    RejectWithoutWrite(TEXT("Invalid custom-version format"), InvalidCustomFormat);

    Future->Version = 1;
    TestTrue(TEXT("Valid recovery fixture saved"), UGameplayStatics::SaveGameToSlot(Future, F.Slot, 0));
    TestTrue(TEXT("Restoring a valid file permits load retry"), F.Book->InitializeBook(F.Catalog.Get()));
    TestTrue(TEXT("Recovered book retains learned spells"), F.Book->IsLearned(F.Catalog->StarterSpells[0]));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookFailedWriteTest, "Ascend.Magic.Spellbook.FailedWriteDoesNotLearnOrRebind",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookFailedWriteTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FFixture F;
    if (!F.Book->InitializeBook(F.Catalog.Get())) { AddError(TEXT("Fixture save failed")); return false; }
    TestTrue(TEXT("Select wind before blocking storage"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    F.BlockWrites();
    const FName NewId = F.Catalog->Scrolls[3]->SpellId;
    TestFalse(TEXT("Failed write reports failure"), F.Book->LearnScroll(NewId));
    TestFalse(TEXT("No temporary learning on failed write"), F.Book->IsLearned(NewId));
    TestFalse(TEXT("Failed equip reports failure"), F.Book->EquipScroll(3, F.Catalog->StarterSlots[0]));
    TestEqual(TEXT("Existing slot remains unchanged"), F.Book->GetScrollForSlot(1), F.Catalog->Scrolls[0].Get());
    TestNull(TEXT("Failed move leaves its target empty"), F.Book->GetScrollForSlot(3));
    TestFalse(TEXT("Failed selection does not publish another loadout"), F.Book->SelectElementLoadout(EAscendElement::Fire));
    TestEqual(TEXT("Selected element remains unchanged"), F.Book->GetSelectedLoadoutElement(), EAscendElement::Wind);
    TestTrue(TEXT("Selecting the same element needs no disk write"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    F.RestoreWrites();
    TestTrue(TEXT("Restoring storage permits retry"), F.Book->LearnScroll(NewId));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookPassiveSaveTest, "Ascend.Magic.Spellbook.PassiveSlotsAndLegacyMigration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookPassiveSaveTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FFixture F;
    auto* First = F.AddScroll(TEXT("test-passive-one"), EAscendElement::Wind, true, true);
    auto* Second = F.AddScroll(TEXT("test-passive-two"), EAscendElement::Wind, true);
    auto* Legacy = NewObject<UAscendSpellbookSaveGame>();
    Legacy->Version = 1;
    Legacy->LearnedSpells = F.Catalog->StarterSlots;
    Legacy->EquippedSpells = {F.Catalog->StarterSlots[1], NAME_None, F.Catalog->StarterSlots[0]};
    TestTrue(TEXT("Legacy fixture saved"), UGameplayStatics::SaveGameToSlot(Legacy, F.Slot, 0));
    TArray<uint8> LegacyBytes;
    UGameplayStatics::LoadDataFromSlot(LegacyBytes, F.Slot, 0);
    const ANSICHAR VersionField[] = "Version";
    bool bHasVersionTag = false;
    for (int32 Index = 0; Index + int32(sizeof(VersionField)) <= LegacyBytes.Num(); ++Index)
        bHasVersionTag |= FMemory::Memcmp(LegacyBytes.GetData() + Index, VersionField, sizeof(VersionField)) == 0;
    TestFalse(TEXT("Legacy fixture reproduces UE omission of default Version field"), bHasVersionTag);
    if (!TestTrue(TEXT("Legacy book migrates"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    TestNull(TEXT("Migration waits for character element selection"), F.Book->GetScrollForSlot(1));
    TestTrue(TEXT("Select migrated thunder loadout"), F.Book->SelectElementLoadout(EAscendElement::Thunder));
    TestEqual(TEXT("Thunder retains its original mixed slot"), F.Book->GetScrollForSlot(1), F.Catalog->Scrolls[1].Get());
    TestTrue(TEXT("Select migrated wind loadout"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestEqual(TEXT("Wind retains its original mixed slot"), F.Book->GetScrollForSlot(3), F.Catalog->Scrolls[0].Get());
    TestNull(TEXT("Migration does not refill an empty wind starter slot"), F.Book->GetScrollForSlot(1));
    TestNull(TEXT("Intentionally empty active slot is preserved"), F.Book->GetScrollForSlot(2));
    TestTrue(TEXT("New guaranteed starter added to existing book"), F.Book->IsLearned(First->SpellId));
    TestEqual(TEXT("No passive is automatically equipped"), F.Book->GetEquippedPassiveScrolls().Num(), 0);
    TestFalse(TEXT("Passive cannot occupy an active slot"), F.Book->EquipScroll(2, First->SpellId));
    TestFalse(TEXT("Active cannot occupy a passive slot"), F.Book->EquipPassiveScroll(1, F.Catalog->StarterSlots[0]));
    TestFalse(TEXT("Unlearned passive cannot be equipped"), F.Book->EquipPassiveScroll(1, Second->SpellId));
    TestTrue(TEXT("Passive equips in its own group"), F.Book->EquipPassiveScroll(1, First->SpellId));
    TestTrue(TEXT("Learn another passive"), F.Book->LearnScroll(Second->SpellId));
    TestTrue(TEXT("Second passive equips"), F.Book->EquipPassiveScroll(2, Second->SpellId));
    TestTrue(TEXT("Passive swap is atomic"), F.Book->EquipPassiveScroll(2, First->SpellId));
    TestEqual(TEXT("Displaced passive moves to original slot"), F.Book->GetPassiveScrollForSlot(1), Second);
    F.Book->CommitCast(First);
    TestEqual(TEXT("Passive never starts cooldown"), F.Book->GetCooldownRemaining(First->SpellId), 0.f);
    TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
    TestTrue(TEXT("Upgraded v4 save loads"), Reloaded->IsReady());
    TestEqual(TEXT("Passive slots persist"), Reloaded->GetPassiveScrollForSlot(2), First);
    TestNull(TEXT("Active empty slot remains independent"), Reloaded->GetScrollForSlot(2));
    F.BlockWrites();
    TestFalse(TEXT("Failed write cannot unequip a passive"), Reloaded->EquipPassiveScroll(2, NAME_None));
    TestEqual(TEXT("Failed write preserves live passive"), Reloaded->GetPassiveScrollForSlot(2), First);
    F.RestoreWrites();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookElementLoadoutTest, "Ascend.Magic.Spellbook.PerElementLoadoutsPersistAndRestore",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookElementLoadoutTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FFixture F;
    auto* WindPassive = F.AddScroll(TEXT("wind-passive"), EAscendElement::Wind, true, true);
    auto* FirePassive = F.AddScroll(TEXT("fire-passive"), EAscendElement::Fire, true, true);
    if (!TestTrue(TEXT("Personal book initializes"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    TestTrue(TEXT("Select wind"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    auto* WindActive = F.Catalog->Scrolls[0].Get();
    auto* FireActive = F.Catalog->Scrolls[3].Get();
    TestTrue(TEXT("Wind active uses custom slot three"), F.Book->EquipScroll(3, WindActive->SpellId));
    TestTrue(TEXT("Wind passive uses slot one"), F.Book->EquipPassiveScroll(1, WindPassive->SpellId));
    TestFalse(TEXT("Other element passive cannot bypass native gate"), F.Book->EquipPassiveScroll(2, FirePassive->SpellId));
    TestTrue(TEXT("Learn fire active"), F.Book->LearnScroll(FireActive->SpellId));
    const int32 LearnedBefore = F.Book->GetLearnedScrolls().Num();
    F.Book->CommitCast(WindActive);
    TestFalse(TEXT("Invalid element cannot mutate equipment"), F.Book->SelectElementLoadout(static_cast<EAscendElement>(255)));
    TestEqual(TEXT("Invalid element leaves active untouched"), F.Book->GetScrollForSlot(3), WindActive);
    TestTrue(TEXT("Switch to fire"), F.Book->SelectElementLoadout(EAscendElement::Fire));
    TestTrue(TEXT("Fire active uses slot two"), F.Book->EquipScroll(2, FireActive->SpellId));
    TestTrue(TEXT("Fire passive uses slot three"), F.Book->EquipPassiveScroll(3, FirePassive->SpellId));
    TestTrue(TEXT("Compatibility API restores wind rather than clearing history"), F.Book->ClearIncompatibleSlots(EAscendElement::Wind));
    TestEqual(TEXT("Wind active returns to custom slot three"), F.Book->GetScrollForSlot(3), WindActive);
    TestEqual(TEXT("Wind passive returns to slot one"), F.Book->GetPassiveScrollForSlot(1), WindPassive);
    TestNull(TEXT("Deliberately empty wind slot remains empty"), F.Book->GetScrollForSlot(1));
    TestEqual(TEXT("All learned elements remain in collection"), F.Book->GetLearnedScrolls().Num(), LearnedBefore);
    TestTrue(TEXT("Switching configuration cannot reset cooldown"), F.Book->GetCooldownRemaining(WindActive->SpellId) > 0.f);
    TestTrue(TEXT("None selection saves an empty visible loadout"), F.Book->SelectElementLoadout(EAscendElement::None));
    for (int32 Slot = 1; Slot <= 3; ++Slot)
    {
        TestNull(TEXT("None hides every active slot"), F.Book->GetScrollForSlot(Slot));
        TestNull(TEXT("None hides every passive slot"), F.Book->GetPassiveScrollForSlot(Slot));
    }
    TestFalse(TEXT("None cannot equip active"), F.Book->EquipScroll(1, WindActive->SpellId));
    TestFalse(TEXT("None cannot equip passive"), F.Book->EquipPassiveScroll(1, WindPassive->SpellId));
    TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
    TestTrue(TEXT("None selection persists to disk"), Reloaded->IsReady());
    TestEqual(TEXT("Reloaded book has no selected element"), Reloaded->GetSelectedLoadoutElement(), EAscendElement::None);
    TestTrue(TEXT("Fire history survives None and restart"), Reloaded->SelectElementLoadout(EAscendElement::Fire));
    TestEqual(TEXT("Fire active restored from disk"), Reloaded->GetScrollForSlot(2), FireActive);
    TestEqual(TEXT("Fire passive restored from disk"), Reloaded->GetPassiveScrollForSlot(3), FirePassive);
    TStrongObjectPtr<UAscendSpellbookSubsystem> FireReloaded(F.Reload());
    TestEqual(TEXT("Selected fire survives restart"), FireReloaded->GetSelectedLoadoutElement(), EAscendElement::Fire);
    TestEqual(TEXT("Active selected loadout survives restart"), FireReloaded->GetScrollForSlot(2), FireActive);
    TestEqual(TEXT("Passive selected loadout survives restart"), FireReloaded->GetPassiveScrollForSlot(3), FirePassive);
    F.BlockWrites();
    TestTrue(TEXT("Already selected loadout needs no disk write"), FireReloaded->SelectElementLoadout(EAscendElement::Fire));
    TestFalse(TEXT("Failed selection reports failure"), FireReloaded->SelectElementLoadout(EAscendElement::Wind));
    TestEqual(TEXT("Failed write preserves selected element"), FireReloaded->GetSelectedLoadoutElement(), EAscendElement::Fire);
    TestEqual(TEXT("Failed write preserves active group"), FireReloaded->GetScrollForSlot(2), FireActive);
    TestEqual(TEXT("Failed write preserves passive group"), FireReloaded->GetPassiveScrollForSlot(3), FirePassive);
    F.RestoreWrites();
    TestTrue(TEXT("Element selection retries after storage recovers"), FireReloaded->SelectElementLoadout(EAscendElement::Wind));
    TestEqual(TEXT("Inactive wind active history survived failed selection"), FireReloaded->GetScrollForSlot(3), WindActive);
    TestEqual(TEXT("Inactive wind passive history survived failed selection"), FireReloaded->GetPassiveScrollForSlot(1), WindPassive);
    TestEqual(TEXT("Every learned scroll remains collected"), FireReloaded->GetLearnedScrolls().Num(), LearnedBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookV2MigrationTest, "Ascend.Magic.Spellbook.V2MixedSlotsMigrateToElementHistory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookV2MigrationTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FFixture F;
    auto* WindPassive = F.AddScroll(TEXT("legacy-wind-passive"), EAscendElement::Wind, true);
    auto* FirePassive = F.AddScroll(TEXT("legacy-fire-passive"), EAscendElement::Fire, true);
    auto* Legacy = NewObject<UAscendSpellbookSaveGame>();
    Legacy->Version = 2;
    Legacy->LearnedSpells = F.Catalog->StarterSpells;
    Legacy->LearnedSpells.Append({WindPassive->SpellId, FirePassive->SpellId});
    Legacy->EquippedSpells = {F.Catalog->StarterSlots[0], NAME_None, F.Catalog->StarterSlots[2]};
    Legacy->EquippedPassives = {FirePassive->SpellId, NAME_None, WindPassive->SpellId};
    if (!TestTrue(TEXT("v2 mixed fixture saved"), UGameplayStatics::SaveGameToSlot(Legacy, F.Slot, 0))) { return false; }
    if (!TestTrue(TEXT("v2 mixed fixture migrates"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    TestEqual(TEXT("Migration preserves entire collection"), F.Book->GetLearnedScrolls().Num(), Legacy->LearnedSpells.Num());
    TestTrue(TEXT("Select migrated wind"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestEqual(TEXT("Wind active keeps slot one"), F.Book->GetScrollForSlot(1), F.Catalog->Scrolls[0].Get());
    TestEqual(TEXT("Wind passive keeps slot three"), F.Book->GetPassiveScrollForSlot(3), WindPassive);
    TestNull(TEXT("Foreign passive was not copied into wind"), F.Book->GetPassiveScrollForSlot(1));
    TestTrue(TEXT("Select migrated water"), F.Book->SelectElementLoadout(EAscendElement::Water));
    TestEqual(TEXT("Water active keeps slot three"), F.Book->GetScrollForSlot(3), F.Catalog->Scrolls[2].Get());
    TestTrue(TEXT("Select migrated fire"), F.Book->SelectElementLoadout(EAscendElement::Fire));
    TestEqual(TEXT("Fire passive keeps slot one"), F.Book->GetPassiveScrollForSlot(1), FirePassive);
    TestNull(TEXT("Empty fire active remains empty"), F.Book->GetScrollForSlot(1));
    TStrongObjectPtr<UAscendSpellbookSaveGame> Saved(Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromSlot(F.Slot, 0)));
    if (!TestNotNull(TEXT("Migrated disk state readable"), Saved.Get())) { return false; }
    TestEqual(TEXT("Migration writes v5"), Saved->Version, 5);
    TestEqual(TEXT("Exactly five independent loadouts are saved"), Saved->ElementLoadouts.Num(), 5);
    TestTrue(TEXT("Legacy equipment fields are retired"), Saved->EquippedSpells.IsEmpty() && Saved->EquippedPassives.IsEmpty());
    TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
    TestTrue(TEXT("Migrated v4 reloads"), Reloaded->IsReady());
    TestEqual(TEXT("Selected migrated passive survives reload"), Reloaded->GetPassiveScrollForSlot(1), FirePassive);
    TestTrue(TEXT("Inactive migrated wind loadout reloads"), Reloaded->SelectElementLoadout(EAscendElement::Wind));
    TestEqual(TEXT("Inactive migrated wind passive persists"), Reloaded->GetPassiveScrollForSlot(3), WindPassive);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookV3ValidationTest, "Ascend.Magic.Spellbook.ProtectsMalformedPerElementSave",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookV3ValidationTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FFixture F;
    if (!TestTrue(TEXT("Valid fixture initializes"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    TStrongObjectPtr<UAscendSpellbookSaveGame> Valid(Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromSlot(F.Slot, 0)));
    if (!TestNotNull(TEXT("Valid v4 state loads"), Valid.Get())) { return false; }
    // UE serializes enum properties by name. An unnamed numeric value such as
    // 255 becomes NAME_None, which resolves to this enum's valid None value on
    // load. Validate the illegal numeric state directly, before normalization.
    auto* UnknownSelection = DuplicateObject<UAscendSpellbookSaveGame>(Valid.Get(), F.Session.Get());
    UnknownSelection->SelectedElement = static_cast<EAscendElement>(255);
    TestFalse(TEXT("Unknown numeric selected element fails validation"), F.Book->ValidateState(UnknownSelection));
    TestFalse(TEXT("Unknown numeric selected element cannot be selected"), F.Book->SelectElementLoadout(UnknownSelection->SelectedElement));
    auto CheckInvalid = [&](const TCHAR* Label, TFunctionRef<void(UAscendSpellbookSaveGame*)> Mutate)
    {
        auto* Invalid = DuplicateObject<UAscendSpellbookSaveGame>(Valid.Get(), F.Session.Get());
        Mutate(Invalid);
        TestFalse(FString(Label) + TEXT(" fails validation"), F.Book->ValidateState(Invalid));
        if (!TestTrue(FString(Label) + TEXT(" fixture saved"), UGameplayStatics::SaveGameToSlot(Invalid, F.Slot, 0))) { return; }
        TArray<uint8> Before, After;
        UGameplayStatics::LoadDataFromSlot(Before, F.Slot, 0);
        TStrongObjectPtr<UAscendSpellbookSubsystem> Broken(F.Reload());
        TestFalse(FString(Label) + TEXT(" refuses initialization"), Broken->IsReady());
        TestFalse(FString(Label) + TEXT(" cannot select a loadout"), Broken->SelectElementLoadout(EAscendElement::Wind));
        UGameplayStatics::LoadDataFromSlot(After, F.Slot, 0);
        TestTrue(FString(Label) + TEXT(" remains byte-identical"), Before == After);
    };
    CheckInvalid(TEXT("Missing element"), [](auto* Save) { Save->ElementLoadouts.Remove(EAscendElement::Earth); });
    CheckInvalid(TEXT("Wrong slot count"), [](auto* Save) { Save->ElementLoadouts[EAscendElement::Wind].EquippedSpells.SetNum(2); });
    CheckInvalid(TEXT("Duplicate active"), [&](auto* Save) { Save->ElementLoadouts[EAscendElement::Wind].EquippedSpells[1] = F.Catalog->StarterSlots[0]; });
    CheckInvalid(TEXT("Foreign element active"), [&](auto* Save)
    {
        Save->ElementLoadouts[EAscendElement::Thunder].EquippedSpells[1] = NAME_None;
        Save->ElementLoadouts[EAscendElement::Wind].EquippedSpells[1] = F.Catalog->StarterSlots[1];
    });
    CheckInvalid(TEXT("Active in passive group"), [&](auto* Save)
    {
        Save->ElementLoadouts[EAscendElement::Wind].EquippedSpells[0] = NAME_None;
        Save->ElementLoadouts[EAscendElement::Wind].EquippedPassives[0] = F.Catalog->StarterSlots[0];
    });
    CheckInvalid(TEXT("Unlearned active"), [&](auto* Save) { Save->ElementLoadouts[EAscendElement::Fire].EquippedSpells[0] = F.Catalog->Scrolls[3]->SpellId; });
    CheckInvalid(TEXT("Unexpected legacy slots"), [&](auto* Save) { Save->EquippedSpells = F.Catalog->StarterSlots; });
    CheckInvalid(TEXT("Negative experience"), [](auto* Save) { Save->TotalExperience = -1; });
    CheckInvalid(TEXT("Unowned acquired scroll"), [&](auto* Save) { Save->AcquiredScrolls.Add(F.Catalog->Scrolls[3]->SpellId); });
    CheckInvalid(TEXT("Duplicate acquired scroll"), [&](auto* Save) { Save->AcquiredScrolls.Add(F.Catalog->StarterSpells[0]); });
    CheckInvalid(TEXT("Invalid combat receipt"), [](auto* Save) { Save->ProcessedCombatReceipts.Add(FGuid()); });
    CheckInvalid(TEXT("Duplicate combat receipt"), [](auto* Save)
    {
        Save->ProgressionJourneyId = FGuid::NewGuid();
        const FGuid Receipt = FGuid::NewGuid(); Save->ProcessedCombatReceipts = {Receipt, Receipt};
    });
    CheckInvalid(TEXT("Legacy migration cannot be armed after journey binding"), [](auto* Save)
    { Save->ProgressionJourneyId = FGuid::NewGuid(); Save->bPendingLegacyProgressionMigration = true; });
    TestTrue(TEXT("Restored known-good state can be written"), UGameplayStatics::SaveGameToSlot(Valid.Get(), F.Slot, 0));
    TStrongObjectPtr<UAscendSpellbookSubsystem> Restored(F.Reload());
    TestTrue(TEXT("Restoring known-good state permits recovery"), Restored->IsReady());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookProgressTest, "Ascend.Magic.Spellbook.CompletionRewardsAreAuthoritativeAndAtomic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookProgressTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FProgressionFixture F;
    if (!TestTrue(TEXT("Progression catalog validates"), F.Catalog->IsValidCatalog()) ||
        !TestTrue(TEXT("Fresh progression profile saves"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    TestEqual(TEXT("New journey has zero completed runs"), F.Book->GetCompletionProgress(), 0);
    TestEqual(TEXT("Only five basic scrolls start learned"), F.Book->GetLearnedScrolls().Num(), 5);
    for (uint8 Value = uint8(EAscendElement::Wind); Value <= uint8(EAscendElement::Earth); ++Value)
    {
        const auto Element = static_cast<EAscendElement>(Value);
        TestTrue(TEXT("Each elemental starter loadout selects"), F.Book->SelectElementLoadout(Element));
        const auto* Basic = F.Book->GetScrollForSlot(1);
        if (TestNotNull(TEXT("Each new element has its basic spell in slot one"), Basic))
        {
            TestEqual(TEXT("Basic spell matches element"), Basic->Element, Element);
            TestEqual(TEXT("Basic spell requires no completions"), F.Catalog->GetRequiredCompletions(Basic->SpellId), 0);
        }
        TestNull(TEXT("Second active slot starts empty"), F.Book->GetScrollForSlot(2));
        TestNull(TEXT("Third active slot starts empty"), F.Book->GetScrollForSlot(3));
        TestEqual(TEXT("New profiles have no equipped passives"), F.Book->GetEquippedPassiveScrolls().Num(), 0);
    }
    TestTrue(TEXT("Select wind for reward tests"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestFalse(TEXT("Discovery cannot bypass a completion lock"), F.Book->LearnScroll(F.Rewards[0]->SpellId));
    TestFalse(TEXT("Native equip cannot bypass completion lock"), F.Book->EquipScroll(2, F.Rewards[0]->SpellId));
    TestFalse(TEXT("Negative authoritative progress is rejected"), F.Book->ApplyCompletionProgress(-1));
    TestEqual(TEXT("Negative progress does not mutate cached authority"), F.Book->GetCompletionProgress(), 0);
    F.BlockWrites();
    TestFalse(TEXT("Failed reward save reports failure"), F.Book->ApplyCompletionProgress(1));
    TestEqual(TEXT("Journey authority remains current despite reward save failure"), F.Book->GetCompletionProgress(), 1);
    TestFalse(TEXT("Failed reward save does not publish learning"), F.Book->IsLearned(F.Rewards[0]->SpellId));
    TestFalse(TEXT("Mixed eligible and locked discovery bundle is rejected"), F.Book->LearnScrolls({F.Rewards[0]->SpellId, F.Rewards[1]->SpellId}));
    TestEqual(TEXT("Rejected bundle preserves collection"), F.Book->GetLearnedScrolls().Num(), 5);
    F.RestoreWrites();
    TestTrue(TEXT("Same completion count retries reward write after storage recovery"), F.Book->ApplyCompletionProgress(1));
    TestEqual(TEXT("First reward is now permanently learned"), F.Book->GetLearnedScrolls().Num(), 6);
    TestTrue(TEXT("First reward can equip after successful write"), F.Book->EquipScroll(2, F.Rewards[0]->SpellId));
    TestFalse(TEXT("Second completion reward remains locked"), F.Book->IsLearned(F.Rewards[1]->SpellId));
    for (int32 Runs = 2; Runs <= 4; ++Runs)
    {
        TestTrue(TEXT("Subsequent completions grant their batch"), F.Book->ApplyCompletionProgress(Runs));
        TestEqual(TEXT("Collection grows at the authored threshold"), F.Book->GetLearnedScrolls().Num(), 5 + Runs);
    }
    TestTrue(TEXT("Further completions are idempotent"), F.Book->ApplyCompletionProgress(100));
    TestEqual(TEXT("Further completions do not duplicate ownership"), F.Book->GetLearnedScrolls().Num(), 9);
    TestTrue(TEXT("Intentionally clear basic spell"), F.Book->EquipScroll(1, NAME_None));
    TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
    TestTrue(TEXT("Progression save reloads"), Reloaded->IsReady());
    TestEqual(TEXT("New book waits for journey authority instead of trusting saved unlocks"), Reloaded->GetCompletionProgress(), 0);
    TestEqual(TEXT("Only basics are visible before authority synchronization"), Reloaded->GetLearnedScrolls().Num(), 5);
    TestNull(TEXT("Saved locked active is hidden before progress synchronization"), Reloaded->GetScrollForSlot(2));
    TestNull(TEXT("Loading never refills an intentionally empty starter slot"), Reloaded->GetScrollForSlot(1));
    TestTrue(TEXT("Restored journey count reactivates saved equipment"), Reloaded->ApplyCompletionProgress(4));
    TestEqual(TEXT("Saved reward returns to the same slot"), Reloaded->GetScrollForSlot(2), F.Rewards[0]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookLegacyProgressTest, "Ascend.Magic.Spellbook.LegacyCollectionAndLoadoutsRespectCompletionProgress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookLegacyProgressTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FProgressionFixture F;
    auto* Legacy = NewObject<UAscendSpellbookSaveGame>();
    Legacy->Version = 2;
    for (const auto& Scroll : F.Catalog->Scrolls) { Legacy->LearnedSpells.Add(Scroll->SpellId); }
    Legacy->EquippedSpells = {F.Catalog->Scrolls[3]->SpellId, NAME_None, F.Rewards[0]->SpellId};
    Legacy->EquippedPassives = {F.Rewards[1]->SpellId, F.Rewards[3]->SpellId, NAME_None};
    if (!TestTrue(TEXT("Legacy all-learned fixture saves"), UGameplayStatics::SaveGameToSlot(Legacy, F.Slot, 0)) ||
        !TestTrue(TEXT("Legacy all-learned profile migrates"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    TestEqual(TEXT("Legacy collection cannot bypass zero-completion rules"), F.Book->GetLearnedScrolls().Num(), 5);
    TestTrue(TEXT("Select migrated wind"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestNull(TEXT("Legacy locked active is hidden"), F.Book->GetScrollForSlot(3));
    TestNull(TEXT("Legacy locked passive is hidden"), F.Book->GetPassiveScrollForSlot(2));
    TestFalse(TEXT("Rereading an owned but locked legacy scroll cannot unlock it"), F.Book->LearnScroll(F.Rewards[0]->SpellId));
    TestFalse(TEXT("Locked legacy passive cannot be rebound"), F.Book->EquipPassiveScroll(1, F.Rewards[3]->SpellId));
    TestTrue(TEXT("First completion restores the eligible legacy active"), F.Book->ApplyCompletionProgress(1));
    TestEqual(TEXT("Legacy active returns to original slot"), F.Book->GetScrollForSlot(3), F.Rewards[0]);
    TestNull(TEXT("Later passive stays hidden"), F.Book->GetPassiveScrollForSlot(2));
    F.Book->CommitCast(F.Rewards[0]);
    TestTrue(TEXT("Fourth completion restores all legacy ownership"), F.Book->ApplyCompletionProgress(4));
    TestEqual(TEXT("Legacy passive returns to original slot"), F.Book->GetPassiveScrollForSlot(2), F.Rewards[3]);
    TestTrue(TEXT("Select migrated fire"), F.Book->SelectElementLoadout(EAscendElement::Fire));
    TestEqual(TEXT("Other element legacy passive returns to original slot"), F.Book->GetPassiveScrollForSlot(1), F.Rewards[1]);
    TestTrue(TEXT("Authoritative progress reduction applies immediately"), F.Book->ApplyCompletionProgress(0));
    TestNull(TEXT("Permission reduction immediately hides passive"), F.Book->GetPassiveScrollForSlot(1));
    TestTrue(TEXT("Saving another selected element accepts locked raw history"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestNull(TEXT("Permission reduction immediately hides active"), F.Book->GetScrollForSlot(3));
    TestTrue(TEXT("Changing permissions never refreshes cooldown"), F.Book->GetCooldownRemaining(F.Rewards[0]->SpellId) > 0.f);
    TStrongObjectPtr<UAscendSpellbookSaveGame> Saved(Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromSlot(F.Slot, 0)));
    if (!TestNotNull(TEXT("Reduced-progress profile is readable"), Saved.Get())) { return false; }
    TestEqual(TEXT("Permission reduction never deletes legacy collection"), Saved->LearnedSpells.Num(), 9);
    TestEqual(TEXT("Permission reduction preserves locked active history"), Saved->ElementLoadouts[EAscendElement::Wind].EquippedSpells[2], F.Rewards[0]->SpellId);
    TestEqual(TEXT("Permission reduction preserves locked passive history"), Saved->ElementLoadouts[EAscendElement::Wind].EquippedPassives[1], F.Rewards[3]->SpellId);
    TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
    TestTrue(TEXT("Locked raw state reloads without corruption"), Reloaded->IsReady());
    TestTrue(TEXT("Later completions restore rather than erase old configuration"), Reloaded->ApplyCompletionProgress(4));
    TestEqual(TEXT("Original active survives reduced-progress restart"), Reloaded->GetScrollForSlot(3), F.Rewards[0]);
    TestEqual(TEXT("Original passive survives reduced-progress restart"), Reloaded->GetPassiveScrollForSlot(2), F.Rewards[3]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSpellbookProgressRevocationTest, "Ascend.Magic.Spellbook.ProgressRevocationSurvivesRewardWriteFailure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSpellbookProgressRevocationTest::RunTest(const FString&)
{
    using namespace AscendSpellbookTests;
    FProgressionFixture F;
    auto* Legacy = NewObject<UAscendSpellbookSaveGame>();
    Legacy->Version = 2; Legacy->LearnedSpells = F.Catalog->StarterSpells;
    Legacy->LearnedSpells.Add(F.Rewards[3]->SpellId);
    Legacy->EquippedSpells.SetNum(3);
    Legacy->EquippedPassives = {NAME_None, F.Rewards[3]->SpellId, NAME_None};
    if (!TestTrue(TEXT("Partial legacy collection saved"), UGameplayStatics::SaveGameToSlot(Legacy, F.Slot, 0)) ||
        !TestTrue(TEXT("Partial legacy profile migrates"), F.Book->InitializeBook(F.Catalog.Get())) ||
        !TestTrue(TEXT("Select wind profile"), F.Book->SelectElementLoadout(EAscendElement::Wind))) { return false; }
    F.BlockWrites();
    TestFalse(TEXT("Missing lower-tier rewards cannot save"), F.Book->ApplyCompletionProgress(4));
    TestEqual(TEXT("Already owned high-tier passive uses actual journey authority"), F.Book->GetPassiveScrollForSlot(2), F.Rewards[3]);
    TestFalse(TEXT("Progress reduction still reports unsaved eligible reward"), F.Book->ApplyCompletionProgress(1));
    TestEqual(TEXT("Authority decreases despite failed reward write"), F.Book->GetCompletionProgress(), 1);
    TestNull(TEXT("Now-ineligible legacy passive immediately stops being equipped"), F.Book->GetPassiveScrollForSlot(2));
    TestFalse(TEXT("Failed eligible reward write never publishes ownership"), F.Book->IsLearned(F.Rewards[0]->SpellId));
    F.RestoreWrites();
    TestTrue(TEXT("Retry writes eligible reward without unlocking higher tiers"), F.Book->ApplyCompletionProgress(1));
    TestTrue(TEXT("Eligible reward becomes learned after recovery"), F.Book->IsLearned(F.Rewards[0]->SpellId));
    TestNull(TEXT("High-tier passive remains locked after recovery"), F.Book->GetPassiveScrollForSlot(2));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendProfessionSaveTest,"Ascend.Magic.Spellbook.ProfessionMigrationAndPersistence",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendProfessionSaveTest::RunTest(const FString&)
{
    AscendSpellbookTests::FFixture F;
    auto* Fist=F.AddScroll(TEXT("fist"),EAscendElement::Wind); Fist->Profession=EAscendScrollProfession::Fighter;
    auto* Sword=F.AddScroll(TEXT("sword"),EAscendElement::Wind); Sword->Profession=EAscendScrollProfession::Saber;
    auto* Arrow=F.AddScroll(TEXT("arrow"),EAscendElement::Wind); Arrow->Profession=EAscendScrollProfession::Archer;
    auto* Passive=F.AddScroll(TEXT("fist-passive"),EAscendElement::Wind,true); Passive->Profession=EAscendScrollProfession::Fighter;
    auto* Legacy=NewObject<UAscendSpellbookSaveGame>(); Legacy->Version=4;
    for (const auto& Scroll:F.Catalog->Scrolls) { Legacy->LearnedSpells.Add(Scroll->SpellId); Legacy->AcquiredScrolls.Add(Scroll->SpellId); }
    for (uint8 E=1;E<=5;++E) Legacy->ElementLoadouts.Add(static_cast<EAscendElement>(E),FAscendElementScrollLoadout());
    auto& Wind=Legacy->ElementLoadouts.FindChecked(EAscendElement::Wind);
    Wind.EquippedSpells={Fist->SpellId,Sword->SpellId,Arrow->SpellId}; Wind.EquippedPassives[1]=Passive->SpellId;
    Legacy->SelectedElement=EAscendElement::Wind;
    TestTrue(TEXT("Write isolated pre-profession save"),UGameplayStatics::SaveGameToSlot(Legacy,F.Slot,0));
    TestTrue(TEXT("Migrate prior save"),F.Book->InitializeBook(F.Catalog.Get()));
    TestNull(TEXT("Saber no longer equips Fighter's old slot"),F.Book->GetScrollForSlot(1));
    TestEqual(TEXT("Saber keeps original slot index"),F.Book->GetScrollForSlot(2),Sword);
    TestTrue(TEXT("Old acquisitions are retained"),F.Book->IsLearned(Fist->SpellId) && F.Book->IsLearned(Arrow->SpellId));
    TestFalse(TEXT("Native equip gate rejects another profession"),F.Book->EquipScroll(1,Fist->SpellId));
    TestTrue(TEXT("Switch to Fighter atomically"),F.Book->SelectCharacterLoadout(EAscendElement::Wind,EAscendScrollProfession::Fighter));
    TestEqual(TEXT("Fighter inherits its old active"),F.Book->GetScrollForSlot(1),Fist);
    TestEqual(TEXT("Fighter inherits its old passive"),F.Book->GetPassiveScrollForSlot(2),Passive);
    TestNull(TEXT("Fighter does not inherit sword slot"),F.Book->GetScrollForSlot(2));
    TestTrue(TEXT("Common spell can fill Fighter slot"),F.Book->EquipScroll(3,F.Catalog->Scrolls[0]->SpellId));
    TestTrue(TEXT("Clear a Fighter slot deliberately"),F.Book->EquipScroll(1,NAME_None));
    TestTrue(TEXT("Archer inherits only its original arrow slot"),F.Book->SelectCharacterLoadout(EAscendElement::Wind,EAscendScrollProfession::Archer));
    TestEqual(TEXT("Arrow stays at slot three"),F.Book->GetScrollForSlot(3),Arrow);
    TestFalse(TEXT("Passive equip gate also checks profession"),F.Book->EquipPassiveScroll(1,Passive->SpellId));
    auto* Reload=F.Reload();
    TestEqual(TEXT("Selected profession survives reload"),Reload->GetSelectedProfession(),EAscendScrollProfession::Archer);
    TestTrue(TEXT("Reload Fighter configuration"),Reload->SelectCharacterLoadout(EAscendElement::Wind,EAscendScrollProfession::Fighter));
    TestNull(TEXT("Deliberately empty Fighter slot survives"),Reload->GetScrollForSlot(1));
    TestEqual(TEXT("Common equipment independently persists per profession"),Reload->GetScrollForSlot(3),F.Catalog->Scrolls[0].Get());
    TestTrue(TEXT("Switch away from Wind and back"),Reload->SelectCharacterLoadout(EAscendElement::Fire,EAscendScrollProfession::Fighter) && Reload->SelectCharacterLoadout(EAscendElement::Wind,EAscendScrollProfession::Fighter));
    TestEqual(TEXT("Profession and element persistence compose"),Reload->GetPassiveScrollForSlot(2),Passive);
    return true;
}
#endif
