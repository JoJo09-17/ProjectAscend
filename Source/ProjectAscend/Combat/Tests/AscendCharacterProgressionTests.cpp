#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Combat/Magic/AscendDroppedScroll.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace AscendCharacterProgressionTests
{
struct FFixture
{
    TStrongObjectPtr<UGameInstance> Session{NewObject<UGameInstance>(GEngine)};
    TStrongObjectPtr<UAscendMagicScrollCatalog> Catalog{NewObject<UAscendMagicScrollCatalog>()};
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book{NewObject<UAscendSpellbookSubsystem>(Session.Get())};
    UAscendCharacterProgressionDefinition* Profile = nullptr;
    UAscendMagicScrollDefinition* WindTwo = nullptr;
    UAscendMagicScrollDefinition* WindThree = nullptr;
    UAscendMagicScrollDefinition* WindFour = nullptr;
    UAscendMagicScrollDefinition* FireTwo = nullptr;
    FString Slot = TEXT("AscendCharacterProgressionTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FGuid Journey = FGuid::NewGuid();

    FFixture()
    {
        Profile = NewObject<UAscendCharacterProgressionDefinition>(Catalog.Get());
        Profile->MaxLevel = 4;
        Catalog->ProgressionProfile = Profile;
        Catalog->bUnlockByLevelDrops = true;
        for (uint8 Value = uint8(EAscendElement::Wind); Value <= uint8(EAscendElement::Earth); ++Value)
        {
            auto* Scroll = AddScroll(*FString::Printf(TEXT("basic-%d"), Value), EAscendElement(Value), 1);
            Catalog->StarterSpells.Add(Scroll->SpellId);
        }
        WindTwo = AddScroll(TEXT("wind-level-two"), EAscendElement::Wind, 2);
        WindThree = AddScroll(TEXT("wind-level-three"), EAscendElement::Wind, 3, true);
        WindFour = AddScroll(TEXT("wind-level-four"), EAscendElement::Wind, 4);
        FireTwo = AddScroll(TEXT("fire-level-two"), EAscendElement::Fire, 2);
        FAscendScrollCompletionReward Tier;
        Tier.RequiredCompletions = 1; Tier.ScrollIds = {WindTwo->SpellId, FireTwo->SpellId};
        Catalog->CompletionRewards.Add(Tier);
        Tier.RequiredCompletions = 2; Tier.ScrollIds = {WindThree->SpellId}; Catalog->CompletionRewards.Add(Tier);
        Tier.RequiredCompletions = 3; Tier.ScrollIds = {WindFour->SpellId}; Catalog->CompletionRewards.Add(Tier);
        Book->SetSaveSlotName(Slot);
    }
    UAscendMagicScrollDefinition* AddScroll(const TCHAR* Name, EAscendElement Element, int32 Level, bool bPassive = false)
    {
        auto* Scroll = NewObject<UAscendMagicScrollDefinition>(Catalog.Get());
        Scroll->SpellId = Name; Scroll->DisplayName = FText::FromString(Name); Scroll->Element = Element;
        Scroll->RequiredLevel = Level;
        if (bPassive) { Scroll->Execution = EAscendScrollExecution::Passive; Scroll->PassiveBonuses.MaxHealth = 2.f; }
        Catalog->Scrolls.Add(Scroll);
        return Scroll;
    }
    bool Start() { return Book->InitializeBook(Catalog.Get()) && Book->SynchronizeJourney(Journey, 0); }
    bool Reward(EAscendProgressionRewardKind Kind = EAscendProgressionRewardKind::Normal, EAscendElement Element = EAscendElement::Wind)
    { return Book->QueueCombatReward(FGuid::NewGuid(), Kind, Element); }
    FString Path() const { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), Slot + TEXT(".sav")); }
    void BlockWrites() const
    {
        // Only this fixture's unique profile is replaced by a directory.
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        IFileManager::Get().MakeDirectory(*Path());
    }
    void RestoreWrites() const { IFileManager::Get().DeleteDirectory(*Path(), false, false); }
    ~FFixture()
    {
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        IFileManager::Get().DeleteDirectory(*Path(), false, false);
    }
    UAscendSpellbookSubsystem* Reload() const
    {
        auto* Result = NewObject<UAscendSpellbookSubsystem>(Session.Get());
        Result->SetSaveSlotName(Slot); Result->InitializeBook(Catalog.Get());
        return Result;
    }
    bool WriteLegacyAllLearned() const
    {
        auto* Legacy = NewObject<UAscendSpellbookSaveGame>();
        Legacy->Version = 3;
        for (const auto& Scroll : Catalog->Scrolls) { Legacy->LearnedSpells.Add(Scroll->SpellId); }
        for (uint8 Value = uint8(EAscendElement::Wind); Value <= uint8(EAscendElement::Earth); ++Value)
        { Legacy->ElementLoadouts.Add(EAscendElement(Value), FAscendElementScrollLoadout()); }
        Legacy->SelectedElement = EAscendElement::Wind;
        auto& Wind = Legacy->ElementLoadouts.FindChecked(EAscendElement::Wind);
        Wind.EquippedSpells[1] = WindTwo->SpellId;
        Wind.EquippedPassives[0] = WindThree->SpellId;
        return UGameplayStatics::SaveGameToSlot(Legacy, Slot, 0);
    }
};
}

#if !UE_BUILD_SHIPPING
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendGMProgressionTest, "Ascend.Magic.CharacterProgression.GMCommands",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendGMProgressionTest::RunTest(const FString&)
{
    AscendCharacterProgressionTests::FFixture F;
    if (!TestTrue(TEXT("Initialize isolated journey"), F.Start())) { return false; }
    TestTrue(TEXT("Unlock every scroll"), F.Book->GMUnlockScrolls());
    TestEqual(TEXT("Unlock is independent of XP"), F.Book->GetTotalExperience(), int64(0));
    F.Book->CommitCast(F.WindFour);
    TestTrue(TEXT("High level spell works at level one"), F.Book->GetCooldownRemaining(F.WindFour->SpellId) > 0.f);
    F.Book->GMSetNoCooldown(true);
    F.Book->CommitCast(F.WindFour);
    TestEqual(TEXT("Spell cooldown cleared"), F.Book->GetCooldownRemaining(F.WindFour->SpellId), 0.f);
    TestEqual(TEXT("Global cooldown cleared"), F.Book->GetGlobalCooldownRemaining(), 0.f);
    F.Book->GMSetNoCooldown(false);
    F.Book->CommitCast(F.WindFour);
    TestTrue(TEXT("Cooldown resumes"), F.Book->GetGlobalCooldownRemaining() > 0.f);
    TestTrue(TEXT("Grant XP"), F.Book->GMAddXP(37));
    TestEqual(TEXT("Exact XP"), F.Book->GetTotalExperience(), int64(37));
    auto* Reloaded = F.Reload();
    TestTrue(TEXT("Bind reloaded journey"), Reloaded->SynchronizeJourney(F.Journey, 0));
    TestTrue(TEXT("Unlock persists"), Reloaded->IsLearned(F.WindFour->SpellId));
    TestTrue(TEXT("Huge grants are capped"), Reloaded->GMAddXP(MAX_int64));
    TestEqual(TEXT("Cap"), Reloaded->GetTotalExperience(), F.Profile->GetExperienceForLevel(F.Profile->MaxLevel));
    TestTrue(TEXT("Start different journey"), Reloaded->SynchronizeJourney(FGuid::NewGuid(), 0));
    TestFalse(TEXT("New journey has normal progression"), Reloaded->IsLearned(F.WindFour->SpellId));
    return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterEligibilityTest, "Ascend.Magic.CharacterProgression.LevelEligibilityDoesNotGrantOwnership",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterEligibilityTest::RunTest(const FString&)
{
    using namespace AscendCharacterProgressionTests;
    FFixture F;
    TestTrue(TEXT("Level drop catalog validates"), F.Catalog->IsValidCatalog());
    if (!TestTrue(TEXT("Fresh book initialized"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
    TestFalse(TEXT("No rewards before journey identity is known"), F.Reward());
    TestTrue(TEXT("Bind authoritative journey"), F.Book->SynchronizeJourney(F.Journey, 0));
    TestEqual(TEXT("Five starter scrolls"), F.Book->GetLearnedScrolls().Num(), 5);
    TestTrue(TEXT("Select wind"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    F.Profile->NormalDropChance = 1.f;
    TestTrue(TEXT("Low level kill commits XP even with empty eligible pool"), F.Reward());
    TestEqual(TEXT("Normal enemy grants configured XP"), F.Book->GetTotalExperience(), int64(20));
    TestFalse(TEXT("Level two scroll cannot drop at level one"), F.Book->IsLearned(F.WindTwo->SpellId));
    F.Profile->NormalExperience = 80; F.Profile->NormalDropChance = 0.f;
    TestTrue(TEXT("Level threshold kill commits"), F.Reward());
    TestEqual(TEXT("Reached level two"), F.Book->GetCharacterLevel(), 2);
    TestEqual(TEXT("Level itself does not grant any scroll"), F.Book->GetLearnedScrolls().Num(), 5);
    TestFalse(TEXT("Eligible but unacquired scroll cannot equip"), F.Book->EquipScroll(2, F.WindTwo->SpellId));
    TestTrue(TEXT("Legacy completion count can synchronize"), F.Book->ApplyCompletionProgress(999));
    TestFalse(TEXT("Completion count no longer grants scrolls"), F.Book->IsLearned(F.WindTwo->SpellId));
    TestFalse(TEXT("Ordinary learning cannot bypass actual drop"), F.Book->LearnScroll(F.WindTwo->SpellId));
    F.Profile->NormalExperience = 0; F.Profile->NormalDropChance = 1.f;
    const FGuid Receipt = FGuid::NewGuid();
    TestTrue(TEXT("Eligible wind scroll drops"), F.Book->QueueCombatReward(Receipt, EAscendProgressionRewardKind::Normal, EAscendElement::Wind));
    TestTrue(TEXT("Second eligible scroll drops across elements"), F.Reward());
    TestTrue(TEXT("Dropped scroll becomes owned"), F.Book->IsLearned(F.WindTwo->SpellId));
    TestTrue(TEXT("Only actual acquisition permits equip"), F.Book->EquipScroll(2, F.WindTwo->SpellId));
    TestTrue(TEXT("Other-element scroll can drop while wind is selected"), F.Book->IsLearned(F.FireTwo->SpellId));
    TestFalse(TEXT("Other-element ownership does not permit wind loadout equip"), F.Book->EquipScroll(3, F.FireTwo->SpellId));
    TestFalse(TEXT("Higher level never drops"), F.Book->IsLearned(F.WindThree->SpellId));
    const int32 Revision = F.Book->GetRewardRevision();
    TestTrue(TEXT("Duplicate receipt succeeds idempotently"), F.Book->QueueCombatReward(Receipt, EAscendProgressionRewardKind::Boss, EAscendElement::Fire));
    TestEqual(TEXT("Duplicate does not replay reward UI"), F.Book->GetRewardRevision(), Revision);
    TestEqual(TEXT("Duplicate does not grant XP"), F.Book->GetTotalExperience(), int64(100));
    TestTrue(TEXT("Exhausted eligible pool still commits the kill"), F.Reward());
    TestEqual(TEXT("Empty pool cannot fall back to higher level scroll"), F.Book->GetLearnedScrolls().Num(), 7);
    TestTrue(TEXT("None element can still gain experience"), F.Reward(EAscendProgressionRewardKind::Normal, EAscendElement::None));
    TestEqual(TEXT("None cannot duplicate exhausted pool"), F.Book->GetLearnedScrolls().Num(), 7);
    TestFalse(TEXT("Invalid reward kind rejected"), F.Book->QueueCombatReward(FGuid::NewGuid(), EAscendProgressionRewardKind(255), EAscendElement::Wind));
    TestFalse(TEXT("Invalid element rejected"), F.Book->QueueCombatReward(FGuid::NewGuid(), EAscendProgressionRewardKind::Normal, EAscendElement(255)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterExperienceTest, "Ascend.Magic.CharacterProgression.ExperienceCurveAndCap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterExperienceTest::RunTest(const FString&)
{
    using namespace AscendCharacterProgressionTests;
    FFixture F;
    F.Profile->NormalDropChance = F.Profile->EliteDropChance = F.Profile->BossDropChance = 0.f;
    F.Profile->EliteExperience = 400; F.Profile->BossExperience = 1000000;
    if (!TestTrue(TEXT("Initialize progression"), F.Start())) { return false; }
    TestTrue(TEXT("Normal reward"), F.Reward());
    TestEqual(TEXT("Level one XP"), F.Book->GetExperienceInLevel(), int64(20));
    TestEqual(TEXT("Level one span"), F.Book->GetExperienceToNextLevel(), int64(100));
    TestTrue(TEXT("XP bar at twenty percent"), FMath::IsNearlyEqual(F.Book->GetExperienceFraction(), .2f, KINDA_SMALL_NUMBER));
    TestTrue(TEXT("Elite reward can skip levels"), F.Reward(EAscendProgressionRewardKind::Elite));
    TestEqual(TEXT("Skipped to level three"), F.Book->GetCharacterLevel(), 3);
    TestEqual(TEXT("Cumulative XP"), F.Book->GetTotalExperience(), int64(420));
    TestEqual(TEXT("XP inside current level"), F.Book->GetExperienceInLevel(), int64(170));
    TestEqual(TEXT("Current level span grows"), F.Book->GetExperienceToNextLevel(), int64(200));
    TestTrue(TEXT("Current level fraction"), FMath::IsNearlyEqual(F.Book->GetExperienceFraction(), .85f, KINDA_SMALL_NUMBER));
    TestTrue(TEXT("Boss XP caps safely"), F.Reward(EAscendProgressionRewardKind::Boss));
    TestTrue(TEXT("At configured maximum"), F.Book->IsAtMaxLevel());
    TestEqual(TEXT("Maximum cumulative threshold"), F.Book->GetTotalExperience(), int64(450));
    TestEqual(TEXT("Maximum level has no next span"), F.Book->GetExperienceToNextLevel(), int64(0));
    TestEqual(TEXT("Maximum level has no within-level overflow"), F.Book->GetExperienceInLevel(), int64(0));
    TestEqual(TEXT("Maximum XP bar stays full"), F.Book->GetExperienceFraction(), 1.f);
    TestTrue(TEXT("Post cap reward still processes"), F.Reward(EAscendProgressionRewardKind::Boss));
    TestEqual(TEXT("Post cap XP does not grow"), F.Book->GetTotalExperience(), int64(450));
    TestEqual(TEXT("Every committed kill updates reward revision"), F.Book->GetRewardRevision(), 4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterProbabilityTest, "Ascend.Magic.CharacterProgression.RewardKindProbabilityBoundaries",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterProbabilityTest::RunTest(const FString&)
{
    using namespace AscendCharacterProgressionTests;
    for (uint8 Kind = 0; Kind <= uint8(EAscendProgressionRewardKind::Boss); ++Kind)
    {
        for (int32 Guaranteed = 0; Guaranteed <= 1; ++Guaranteed)
        {
            FFixture F;
            F.WindTwo->RequiredLevel = 1;
            F.Profile->NormalExperience = F.Profile->EliteExperience = F.Profile->BossExperience = 0;
            F.Profile->NormalDropChance = F.Profile->EliteDropChance = F.Profile->BossDropChance = 0.f;
            if (Kind == 0) { F.Profile->NormalDropChance = float(Guaranteed); }
            if (Kind == 1) { F.Profile->EliteDropChance = float(Guaranteed); }
            if (Kind == 2) { F.Profile->BossDropChance = float(Guaranteed); }
            if (!TestTrue(TEXT("Boundary profile valid"), F.Start())) { return false; }
            TestTrue(TEXT("Boundary reward commits"), F.Reward(EAscendProgressionRewardKind(Kind)));
            TestEqual(*FString::Printf(TEXT("Kind %d chance %d controls drop"), Kind, Guaranteed), F.Book->IsLearned(F.WindTwo->SpellId), Guaranteed != 0);
            TestFalse(TEXT("Boundary roll cannot bypass level"), F.Book->IsLearned(F.WindThree->SpellId));
            TestFalse(TEXT("Boundary roll cannot bypass element"), F.Book->IsLearned(F.FireTwo->SpellId));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterRewardRetryTest, "Ascend.Magic.CharacterProgression.FailedRewardRetriesSameResultInOrder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterRewardRetryTest::RunTest(const FString&)
{
    using namespace AscendCharacterProgressionTests;
    FFixture F;
    F.Profile->NormalExperience = 100; F.Profile->NormalDropChance = 1.f;
    F.Profile->EliteExperience = 0; F.Profile->EliteDropChance = 1.f;
    if (!TestTrue(TEXT("Initialize progression"), F.Start())) { return false; }
    F.FireTwo->RequiredLevel = 4;
    const FGuid First = FGuid::NewGuid(), Second = FGuid::NewGuid();
    F.BlockWrites();
    TestFalse(TEXT("Failed transaction reports failure"), F.Book->QueueCombatReward(First, EAscendProgressionRewardKind::Normal, EAscendElement::Wind));
    TestTrue(TEXT("Failed reward remains pending"), F.Book->HasPendingCombatRewards());
    TestEqual(TEXT("Failed transaction publishes no XP"), F.Book->GetTotalExperience(), int64(0));
    TestFalse(TEXT("Failed transaction publishes no scroll"), F.Book->IsLearned(F.WindTwo->SpellId));
    TestEqual(TEXT("Failed transaction publishes no reward revision"), F.Book->GetRewardRevision(), 0);
    TestFalse(TEXT("Same pending receipt is not duplicated"), F.Book->QueueCombatReward(First, EAscendProgressionRewardKind::Boss, EAscendElement::Fire));
    TestFalse(TEXT("Second kill waits behind failed first kill"), F.Book->QueueCombatReward(Second, EAscendProgressionRewardKind::Elite, EAscendElement::Fire));
    // A prepared reward retains its original XP and selected scroll across retries.
    F.Profile->NormalExperience = 1000; F.Profile->NormalDropChance = 0.f;
    F.FireTwo->RequiredLevel = 2;
    F.RestoreWrites();
    TestTrue(TEXT("Pending transactions retry successfully"), F.Book->RetryPendingCombatRewards());
    TestFalse(TEXT("Successful retry empties pending list"), F.Book->HasPendingCombatRewards());
    TestEqual(TEXT("Prepared XP result remains fixed"), F.Book->GetTotalExperience(), int64(100));
    TestTrue(TEXT("Prepared drop result remains fixed"), F.Book->IsLearned(F.WindTwo->SpellId));
    TestTrue(TEXT("Second reward sees level from first transaction"), F.Book->IsLearned(F.FireTwo->SpellId));
    TestEqual(TEXT("Exactly two unique rewards published"), F.Book->GetRewardRevision(), 2);
    TestTrue(TEXT("Reward feedback includes acquired scroll"), F.Book->GetLastRewardMessage().ToString().Contains(F.FireTwo->DisplayName.ToString()));
    TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
    TestTrue(TEXT("Reloaded reward save validates"), Reloaded->IsReady());
    TestEqual(TEXT("Reload requires journey authority before exposing XP"), Reloaded->GetTotalExperience(), int64(0));
    TestTrue(TEXT("Same journey resumes reward progress"), Reloaded->SynchronizeJourney(F.Journey, 0));
    TestEqual(TEXT("XP survived reload"), Reloaded->GetTotalExperience(), int64(100));
    TestTrue(TEXT("Actual ownership survived reload"), Reloaded->IsLearned(F.FireTwo->SpellId));
    TestTrue(TEXT("Receipt deduplication survives reload"), Reloaded->QueueCombatReward(First, EAscendProgressionRewardKind::Normal, EAscendElement::Wind));
    TestEqual(TEXT("Replayed disk receipt does not change XP"), Reloaded->GetTotalExperience(), int64(100));
    TestEqual(TEXT("Replayed disk receipt has no new UI message"), Reloaded->GetRewardRevision(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterMigrationTest, "Ascend.Magic.CharacterProgression.LegacyRawOwnershipNeedsProvenUnlock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterMigrationTest::RunTest(const FString&)
{
    using namespace AscendCharacterProgressionTests;
    for (int32 Completions = 0; Completions <= 1; ++Completions)
    {
        FFixture F;
        TestTrue(TEXT("Write isolated v3 developer all-learned book"), F.WriteLegacyAllLearned());
        if (!TestTrue(TEXT("Upgrade v3 before journey is ready"), F.Book->InitializeBook(F.Catalog.Get()))) { return false; }
        TestEqual(TEXT("Unknown journey exposes only starter ownership"), F.Book->GetLearnedScrolls().Num(), 5);
        TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
        TestTrue(TEXT("Pending migration survives shutdown before journey sync"), Reloaded->SynchronizeJourney(F.Journey, Completions));
        TestEqual(TEXT("Only backed completion rewards become acquired"), Reloaded->GetLearnedScrolls().Num(), Completions == 0 ? 5 : 7);
        TestEqual(TEXT("Migrated XP is minimum level for proven skills"), Reloaded->GetTotalExperience(), int64(Completions == 0 ? 0 : 100));
        TestEqual(TEXT("Proven legacy slot retains its original position"), Reloaded->GetScrollForSlot(2), Completions == 0 ? nullptr : F.WindTwo);
        TestNull(TEXT("Unproven saved passive is hidden"), Reloaded->GetPassiveScrollForSlot(1));
        TestTrue(TEXT("Later completions synchronize without remigrating"), Reloaded->SynchronizeJourney(F.Journey, 999));
        TestFalse(TEXT("Legacy developer ownership never reactivates by completion count"), Reloaded->IsLearned(F.WindThree->SpellId));
        auto* Saved = Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromSlot(F.Slot, 0));
        if (TestNotNull(TEXT("Migrated disk state exists"), Saved))
        {
            TestEqual(TEXT("New schema is v5"), Saved->Version, 5);
            TestEqual(TEXT("Raw historical collection remains intact"), Saved->LearnedSpells.Num(), 9);
            TestFalse(TEXT("Migration is one-shot"), Saved->bPendingLegacyProgressionMigration);
        }
        TestTrue(TEXT("New journey does not reimport old completion history"), Reloaded->SynchronizeJourney(FGuid::NewGuid(), 999));
        TestEqual(TEXT("New journey resets legacy acquisitions"), Reloaded->GetLearnedScrolls().Num(), 5);
    }
    {
        FFixture F;
        TestTrue(TEXT("Create raw legacy fixture"), F.WriteLegacyAllLearned());
        auto* FreshV4 = Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromSlot(F.Slot, 0));
        if (!TestNotNull(TEXT("Read fixture"), FreshV4)) { return false; }
        FreshV4->Version = 4;
        FreshV4->AcquiredScrolls = F.Catalog->StarterSpells;
        TestTrue(TEXT("Write v4 raw history without migration entitlement"), UGameplayStatics::SaveGameToSlot(FreshV4, F.Slot, 0));
        TestTrue(TEXT("Initialize v4 history"), F.Book->InitializeBook(F.Catalog.Get()));
        TestTrue(TEXT("Bind v4 with high legacy count"), F.Book->SynchronizeJourney(F.Journey, 999));
        TestEqual(TEXT("Fresh v4 never converts raw history into actual acquisition"), F.Book->GetLearnedScrolls().Num(), 5);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterNewJourneyTest, "Ascend.Magic.CharacterProgression.NewJourneyResetsAcquisitionKeepsLoadout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterNewJourneyTest::RunTest(const FString&)
{
    using namespace AscendCharacterProgressionTests;
    FFixture F;
    F.Profile->NormalExperience = 100; F.Profile->NormalDropChance = 1.f;
    F.Profile->EliteExperience = 150; F.Profile->EliteDropChance = 1.f;
    F.Profile->BossDropChance = 1.f;
    F.FireTwo->RequiredLevel = 4;
    if (!TestTrue(TEXT("Initialize first journey"), F.Start())) { return false; }
    TestTrue(TEXT("Acquire level two active"), F.Reward());
    TestTrue(TEXT("Acquire level three passive"), F.Reward(EAscendProgressionRewardKind::Elite));
    TestTrue(TEXT("Select wind"), F.Book->SelectElementLoadout(EAscendElement::Wind));
    TestTrue(TEXT("Configure active slot three"), F.Book->EquipScroll(3, F.WindTwo->SpellId));
    TestTrue(TEXT("Configure passive slot one"), F.Book->EquipPassiveScroll(1, F.WindThree->SpellId));
    F.Book->CommitCast(F.WindTwo);
    const float RemainingCooldown = F.Book->GetCooldownRemaining(F.WindTwo->SpellId);
    F.BlockWrites();
    TestFalse(TEXT("Old journey boss reward waits for save"), F.Reward(EAscendProgressionRewardKind::Boss));
    const FGuid NewJourney = FGuid::NewGuid();
    TestFalse(TEXT("New journey reset does not publish failed save"), F.Book->SynchronizeJourney(NewJourney, 0));
    TestEqual(TEXT("Old journey XP hidden immediately while reset retries"), F.Book->GetTotalExperience(), int64(0));
    TestNull(TEXT("Old journey active cannot be used"), F.Book->GetScrollForSlot(3));
    TestNull(TEXT("Old journey passive cannot be used"), F.Book->GetPassiveScrollForSlot(1));
    TestFalse(TEXT("Old pending reward cannot commit under new authority"), F.Book->RetryPendingCombatRewards());
    F.RestoreWrites();
    TestTrue(TEXT("New journey reset retries successfully"), F.Book->SynchronizeJourney(NewJourney, 0));
    TestFalse(TEXT("Old journey pending rewards are discarded after successful reset"), F.Book->HasPendingCombatRewards());
    TestEqual(TEXT("Reset starts at level one"), F.Book->GetCharacterLevel(), 1);
    TestEqual(TEXT("Reset retains only starter ownership"), F.Book->GetLearnedScrolls().Num(), 5);
    TestEqual(TEXT("Journey synchronization does not reset session cooldowns"), F.Book->GetCooldownRemaining(F.WindTwo->SpellId), RemainingCooldown);
    auto* Saved = Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromSlot(F.Slot, 0));
    if (TestNotNull(TEXT("New journey save exists"), Saved))
    {
        TestEqual(TEXT("Active configuration remains in history"), Saved->ElementLoadouts.FindChecked(EAscendElement::Wind).EquippedSpells[2], F.WindTwo->SpellId);
        TestEqual(TEXT("Passive configuration remains in history"), Saved->ElementLoadouts.FindChecked(EAscendElement::Wind).EquippedPassives[0], F.WindThree->SpellId);
        TestTrue(TEXT("New journey has no old receipts"), Saved->ProcessedCombatReceipts.IsEmpty());
    }
    TestTrue(TEXT("New journey can reacquire active"), F.Reward());
    TestEqual(TEXT("Reacquired active returns in original slot"), F.Book->GetScrollForSlot(3), F.WindTwo);
    TestTrue(TEXT("New journey can reacquire passive"), F.Reward(EAscendProgressionRewardKind::Elite));
    TestEqual(TEXT("Reacquired passive returns in original slot"), F.Book->GetPassiveScrollForSlot(1), F.WindThree);
    TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
    TestTrue(TEXT("Restart restores same journey"), Reloaded->SynchronizeJourney(NewJourney, 0));
    TestEqual(TEXT("Restart restores XP"), Reloaded->GetTotalExperience(), int64(250));
    TestEqual(TEXT("Restart restores active layout"), Reloaded->GetScrollForSlot(3), F.WindTwo);
    TestEqual(TEXT("Restart restores passive layout"), Reloaded->GetPassiveScrollForSlot(1), F.WindThree);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterPendingJourneyTest, "Ascend.Magic.CharacterProgression.KillsDuringFailedJourneyResetRemainPending",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterPendingJourneyTest::RunTest(const FString&)
{
    using namespace AscendCharacterProgressionTests;
    FFixture F;
    F.Profile->NormalExperience = 100; F.Profile->NormalDropChance = 1.f;
    F.WindTwo->RequiredLevel = 4;
    if (!TestTrue(TEXT("Initialize old journey"), F.Start())) { return false; }
    F.BlockWrites();
    TestFalse(TEXT("Old journey has unsaved reward"), F.Reward());
    const FGuid NewJourney = FGuid::NewGuid();
    TestFalse(TEXT("New journey reset fails to persist"), F.Book->SynchronizeJourney(NewJourney, 0));
    const FGuid NewReceipt = FGuid::NewGuid();
    TestFalse(TEXT("New journey kill queues without publishing"), F.Book->QueueCombatReward(NewReceipt, EAscendProgressionRewardKind::Normal, EAscendElement::Fire));
    TestEqual(TEXT("No XP leaks before reset commits"), F.Book->GetTotalExperience(), int64(0));
    F.RestoreWrites();
    TestTrue(TEXT("Reset commits after disk recovers"), F.Book->SynchronizeJourney(NewJourney, 0));
    TestTrue(TEXT("New journey kill is still pending"), F.Book->HasPendingCombatRewards());
    TestTrue(TEXT("New journey kill retries"), F.Book->RetryPendingCombatRewards());
    TestEqual(TEXT("Only new journey kill grants XP"), F.Book->GetTotalExperience(), int64(100));
    TestTrue(TEXT("New journey fire scroll acquired"), F.Book->IsLearned(F.FireTwo->SpellId));
    TestFalse(TEXT("Old journey wind reward discarded"), F.Book->IsLearned(F.WindTwo->SpellId));
    TestEqual(TEXT("Exactly one reward published"), F.Book->GetRewardRevision(), 1);
    TestTrue(TEXT("New receipt persisted"), F.Book->QueueCombatReward(NewReceipt, EAscendProgressionRewardKind::Boss, EAscendElement::Fire));
    TestEqual(TEXT("Persisted receipt remains idempotent"), F.Book->GetTotalExperience(), int64(100));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendPhysicalScrollPickupTest, "Ascend.Magic.CharacterProgression.PhysicalDropRequiresDurablePickup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendPhysicalScrollPickupTest::RunTest(const FString&)
{
    using namespace AscendCharacterProgressionTests;
    FFixture F;
    F.Profile->NormalExperience=100; F.Profile->NormalDropChance=1.f;
    if (!TestTrue(TEXT("Isolated book ready"),F.Start())) return false;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!World) return false;
    World->InitializeActorsForPlay(FURL());
    const FGuid Receipt=FGuid::NewGuid();
    TestTrue(TEXT("World kill commits"),F.Book->QueueWorldCombatReward(Receipt,EAscendProgressionRewardKind::Normal,EAscendElement::Wind,World,FVector(0,0,100)));
    TestEqual(TEXT("XP is immediate"),F.Book->GetTotalExperience(),int64(100));
    TestEqual(TEXT("Ground scroll is not owned"),F.Book->GetLearnedScrolls().Num(),5);
    AAscendDroppedScroll* Item=nullptr;
    int32 Count=0;
    for (TActorIterator<AAscendDroppedScroll> It(World); It; ++It) { Item=*It; ++Count; }
    TestEqual(TEXT("Exactly one physical scroll"),Count,1);
    if (Item)
    {
        const FName Id=Item->GetScroll()->SpellId;
        TestFalse(TEXT("Missing player cannot interact"),Item->TryCollect(nullptr));
        TestFalse(TEXT("Not unlocked before pickup"),F.Book->IsLearned(Id));
        F.BlockWrites();
        TestFalse(TEXT("Failed pickup save is reported"),F.Book->CollectWorldScroll(Item));
        TestFalse(TEXT("Failed save does not unlock"),F.Book->IsLearned(Id));
        TestFalse(TEXT("Failed save leaves item"),Item->IsActorBeingDestroyed());
        F.RestoreWrites();
        TestTrue(TEXT("Explicit pickup commits"),F.Book->CollectWorldScroll(Item));
        TestTrue(TEXT("Pickup unlocks scroll"),F.Book->IsLearned(Id));
        TestTrue(TEXT("Successful pickup removes physical item"),Item->IsActorBeingDestroyed());
        TestFalse(TEXT("Cannot collect twice"),F.Book->CollectWorldScroll(Item));
        TStrongObjectPtr<UAscendSpellbookSubsystem> Reloaded(F.Reload());
        TestTrue(TEXT("Reload identity"),Reloaded->SynchronizeJourney(F.Journey,0));
        TestTrue(TEXT("Pickup ownership persisted"),Reloaded->IsLearned(Id));
    }
    F.Profile->NormalExperience=0;
    F.BlockWrites();
    TestFalse(TEXT("Second physical reward waits for disk"),F.Book->QueueWorldCombatReward(FGuid::NewGuid(),EAscendProgressionRewardKind::Normal,EAscendElement::Wind,World,FVector(0,0,100)));
    World->DestroyWorld(false);
    F.RestoreWrites();
    TestTrue(TEXT("Reward may settle after leaving the map"),F.Book->RetryPendingCombatRewards());
    TestEqual(TEXT("Departed-map reward never becomes automatic learning"),F.Book->GetLearnedScrolls().Num(),6);
    return true;
}
#endif
