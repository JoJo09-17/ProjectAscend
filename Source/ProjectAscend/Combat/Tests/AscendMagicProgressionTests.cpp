#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Progression/AscendCharacterProgressionDefinition.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicProgressionCatalogTest, "Ascend.Magic.Progression.CatalogRequirements",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicProgressionCatalogTest::RunTest(const FString&)
{
    auto* Catalog = NewObject<UAscendMagicScrollCatalog>();
    const FName StarterId(TEXT("Progression.Starter")), ActiveId(TEXT("Progression.Active")), PassiveId(TEXT("Progression.Passive"));
    for (FName Id : {StarterId, ActiveId, PassiveId})
    {
        auto* Scroll = NewObject<UAscendMagicScrollDefinition>(Catalog);
        Scroll->SpellId = Id;
        Scroll->DisplayName = FText::FromName(Id);
        if (Id == PassiveId)
        {
            Scroll->Execution = EAscendScrollExecution::Passive;
            Scroll->PassiveBonuses.MaxMana = 2.f;
        }
        Catalog->Scrolls.Add(Scroll);
    }
    Catalog->StarterSpells.Add(StarterId);
    TestTrue(TEXT("Legacy catalogs do not require completion metadata"), Catalog->IsValidCatalog());
    TestEqual(TEXT("Starter requirement is zero"), Catalog->GetRequiredCompletions(StarterId), 0);
    TestEqual(TEXT("An unassigned known scroll has no completion requirement"), Catalog->GetRequiredCompletions(ActiveId), INDEX_NONE);
    TestEqual(TEXT("An unknown scroll never appears unlocked"), Catalog->GetRequiredCompletions(TEXT("Missing")), INDEX_NONE);
    Catalog->bUnlockByDungeonCompletions = true;
    TestFalse(TEXT("Progression mode rejects an incomplete unlock graph"), Catalog->IsValidCatalog());
    FAscendScrollCompletionReward First;
    First.RequiredCompletions = 1;
    First.ScrollIds.Add(ActiveId);
    FAscendScrollCompletionReward Second;
    Second.RequiredCompletions = 2;
    Second.ScrollIds.Add(PassiveId);
    Catalog->CompletionRewards = {First, Second};
    TestTrue(TEXT("Every scroll assigned exactly once is valid"), Catalog->IsValidCatalog());
    TestEqual(TEXT("Active requirement is resolved from its tier"), Catalog->GetRequiredCompletions(ActiveId), 1);
    TestEqual(TEXT("Passive requirement is resolved from its tier"), Catalog->GetRequiredCompletions(PassiveId), 2);

    Catalog->StarterSpells.Add(StarterId);
    TestFalse(TEXT("Duplicate starters are rejected in progression mode"), Catalog->IsValidCatalog());
    Catalog->StarterSpells.Pop();
    Catalog->CompletionRewards[0].ScrollIds.Add(StarterId);
    TestFalse(TEXT("A starter cannot also be a later reward"), Catalog->IsValidCatalog());
    Catalog->CompletionRewards[0].ScrollIds.Pop();
    Catalog->CompletionRewards[0].ScrollIds.Add(ActiveId);
    TestFalse(TEXT("A tier cannot grant the same scroll twice"), Catalog->IsValidCatalog());
    Catalog->CompletionRewards[0].ScrollIds.Pop();
    Catalog->CompletionRewards[0].ScrollIds.Add(PassiveId);
    TestFalse(TEXT("Two tiers cannot claim the same scroll"), Catalog->IsValidCatalog());
    Catalog->CompletionRewards[0].ScrollIds.Pop();
    Catalog->CompletionRewards[0].ScrollIds.Add(TEXT("Missing"));
    TestFalse(TEXT("Unknown reward IDs are rejected"), Catalog->IsValidCatalog());
    Catalog->CompletionRewards[0].ScrollIds.Pop();
    for (int32 InvalidThreshold : {0, -1, 2})
    {
        Catalog->CompletionRewards[0].RequiredCompletions = InvalidThreshold;
        TestFalse(TEXT("Zero, negative and duplicate completion thresholds are rejected"), Catalog->IsValidCatalog());
    }
    Catalog->CompletionRewards[0].RequiredCompletions = 1;
    Catalog->CompletionRewards[0].ScrollIds.Reset();
    TestFalse(TEXT("Empty tiers cannot hide a missing acquisition source"), Catalog->IsValidCatalog());
    Catalog->CompletionRewards[0].ScrollIds.Add(ActiveId);
    Catalog->StarterSlots.Add(ActiveId);
    TestFalse(TEXT("A locked active cannot be pre-equipped"), Catalog->IsValidCatalog());
    Catalog->StarterSlots[0] = StarterId;
    TestTrue(TEXT("A valid starter may occupy the catalog default slot"), Catalog->IsValidCatalog());
    Catalog->CompletionRewards[1].ScrollIds.Reset();
    TestEqual(TEXT("Removed acquisition metadata returns INDEX_NONE"), Catalog->GetRequiredCompletions(PassiveId), INDEX_NONE);
    TestFalse(TEXT("Every authored scroll must retain one valid unlock source"), Catalog->IsValidCatalog());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicLevelDropCatalogTest, "Ascend.Magic.Progression.LevelDropCatalogRequirements",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicLevelDropCatalogTest::RunTest(const FString&)
{
    auto* Catalog = NewObject<UAscendMagicScrollCatalog>();
    auto* Starter = NewObject<UAscendMagicScrollDefinition>(Catalog);
    Starter->SpellId = TEXT("Level.Starter"); Starter->DisplayName = FText::FromName(Starter->SpellId);
    auto* Reward = NewObject<UAscendMagicScrollDefinition>(Catalog);
    Reward->SpellId = TEXT("Level.Reward"); Reward->DisplayName = FText::FromName(Reward->SpellId);
    Reward->RequiredLevel = 8;
    Catalog->Scrolls = {Starter, Reward}; Catalog->StarterSpells = {Starter->SpellId};
    Catalog->bUnlockByLevelDrops = true;
    TestFalse(TEXT("Level-drop mode requires a validated experience profile"), Catalog->IsValidCatalog());
    auto* Profile = NewObject<UAscendCharacterProgressionDefinition>(Catalog);
    Catalog->ProgressionProfile = Profile;
    TestTrue(TEXT("A starter and a level-eligible drop need no automatic completion grant"), Catalog->IsValidCatalog());
    TestTrue(TEXT("Known starter is recognized"), Catalog->IsStarterScroll(Starter->SpellId));
    TestFalse(TEXT("A non-starter is not guaranteed by level eligibility"), Catalog->IsStarterScroll(Reward->SpellId));
    TestFalse(TEXT("Unknown IDs cannot be mistaken for starters"), Catalog->IsStarterScroll(TEXT("Missing")));
    TestEqual(TEXT("Missing IDs never have a valid level"), Catalog->GetRequiredLevel(TEXT("Missing")), INDEX_NONE);
    TestEqual(TEXT("Reward level is authored on the scroll"), Catalog->GetRequiredLevel(Reward->SpellId), 8);
    FAscendScrollCompletionReward Legacy; Legacy.ScrollIds.Add(Reward->SpellId);
    Catalog->CompletionRewards.Add(Legacy);
    TestTrue(TEXT("Historical completion assignments may remain as inactive migration metadata"), Catalog->IsValidCatalog());
    Catalog->bUnlockByDungeonCompletions = true;
    TestFalse(TEXT("Level drops and automatic completion grants cannot both be enabled"), Catalog->IsValidCatalog());
    Catalog->bUnlockByDungeonCompletions = false;
    Profile->MaxLevel = 7;
    TestFalse(TEXT("A scroll above the progression cap is invalid"), Catalog->IsValidCatalog());
    Profile->MaxLevel = 20;
    Starter->RequiredLevel = 2;
    TestFalse(TEXT("A guaranteed starter must be available at level one"), Catalog->IsValidCatalog());
    Starter->RequiredLevel = 1;
    Reward->RequiredLevel = 0;
    TestFalse(TEXT("A zero-level scroll cannot enter the catalog"), Catalog->IsValidCatalog());
    Reward->RequiredLevel = 8;
    for (float InvalidWeight : {0.f, -1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        Reward->DropWeight = InvalidWeight;
        TestFalse(TEXT("A non-starter requires a finite positive drop weight"), Catalog->IsValidCatalog());
    }
    Reward->DropWeight = 1.f; Starter->DropWeight = 0.f;
    TestTrue(TEXT("Guaranteed starter may be excluded from weighted drops"), Catalog->IsValidCatalog());
    Catalog->StarterSpells.Add(Starter->SpellId);
    TestFalse(TEXT("Duplicate guaranteed grants are rejected"), Catalog->IsValidCatalog());
    Catalog->StarterSpells.Pop();
    Catalog->StarterSlots.Add(Reward->SpellId);
    TestFalse(TEXT("Drop-only rewards cannot appear in new-character slots"), Catalog->IsValidCatalog());
    Catalog->StarterSlots[0] = Starter->SpellId;
    TestTrue(TEXT("Starter-only initial equipment remains valid"), Catalog->IsValidCatalog());
    Profile->NormalDropChance = 1.01f;
    TestFalse(TEXT("Invalid reward probabilities invalidate the whole drop catalog"), Catalog->IsValidCatalog());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterProgressionCurveTest, "Ascend.Magic.Progression.ExperienceCurveAndDropTuning",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterProgressionCurveTest::RunTest(const FString&)
{
    auto* Profile = NewObject<UAscendCharacterProgressionDefinition>();
    TestTrue(TEXT("Default progression is valid"), Profile->IsValidDefinition());
    TestEqual(TEXT("Level two needs one hundred accumulated XP"), Profile->GetExperienceForLevel(2), int64(100));
    TestEqual(TEXT("Level four needs four hundred fifty accumulated XP"), Profile->GetExperienceForLevel(4), int64(450));
    TestEqual(TEXT("Level six needs one thousand accumulated XP"), Profile->GetExperienceForLevel(6), int64(1000));
    TestEqual(TEXT("Level eight needs seventeen hundred fifty accumulated XP"), Profile->GetExperienceForLevel(8), int64(1750));
    TestEqual(TEXT("Default cap has a finite cumulative cost"), Profile->GetExperienceForLevel(20), int64(10450));
    for (int32 Level = 1; Level <= Profile->MaxLevel; ++Level)
    {
        const int64 Threshold = Profile->GetExperienceForLevel(Level);
        TestEqual(FString::Printf(TEXT("Exact level %d threshold advances correctly"), Level), Profile->GetLevelForExperience(Threshold), Level);
        if (Level > 1)
            TestEqual(FString::Printf(TEXT("One XP before level %d stays below its drop gate"), Level), Profile->GetLevelForExperience(Threshold - 1), Level - 1);
        if (Level < Profile->MaxLevel)
            TestEqual(TEXT("HUD XP span matches the next cumulative threshold"), Profile->GetExperienceToNextLevel(Level), Profile->GetExperienceForLevel(Level + 1) - Threshold);
    }
    TestEqual(TEXT("Negative experience cannot yield level zero"), Profile->GetLevelForExperience(-1), 1);
    TestEqual(TEXT("Huge experience saturates at the level cap without overflow"), Profile->GetLevelForExperience(MAX_int64), 20);
    TestEqual(TEXT("The full-level bar has no next-level denominator"), Profile->GetExperienceToNextLevel(20), int64(0));
    TestEqual(TEXT("Invalid low level has no XP span"), Profile->GetExperienceToNextLevel(0), int64(0));
    TestEqual(TEXT("Out-of-range cumulative requests clamp to the cap"), Profile->GetExperienceForLevel(MAX_int32), int64(10450));
    TestEqual(TEXT("Normal kill experience"), Profile->GetRewardExperience(EAscendProgressionRewardKind::Normal), int64(20));
    TestEqual(TEXT("Elite kill experience"), Profile->GetRewardExperience(EAscendProgressionRewardKind::Elite), int64(60));
    TestEqual(TEXT("Boss kill experience"), Profile->GetRewardExperience(EAscendProgressionRewardKind::Boss), int64(200));
    TestEqual(TEXT("Normal drop chance"), Profile->GetDropChance(EAscendProgressionRewardKind::Normal), .08f);
    TestEqual(TEXT("Elite drop chance"), Profile->GetDropChance(EAscendProgressionRewardKind::Elite), .25f);
    TestEqual(TEXT("Boss drop chance"), Profile->GetDropChance(EAscendProgressionRewardKind::Boss), .75f);
    const auto InvalidKind = static_cast<EAscendProgressionRewardKind>(255);
    TestEqual(TEXT("Unknown reward kind cannot grant XP"), Profile->GetRewardExperience(InvalidKind), int64(0));
    TestEqual(TEXT("Unknown reward kind cannot roll a drop"), Profile->GetDropChance(InvalidKind), 0.f);

    Profile->BaseExperienceToLevel = 17; Profile->ExperiencePerLevel = 9; Profile->MaxLevel = 5;
    TestEqual(TEXT("Designer tuning changes the actual cumulative curve"), Profile->GetExperienceForLevel(5), int64(122));
    TestEqual(TEXT("A tuned multi-level award resolves its final level"), Profile->GetLevelForExperience(121), 4);
    Profile->NormalDropChance = 0.f; Profile->EliteDropChance = 1.f; Profile->BossDropChance = 1.f;
    Profile->NormalExperience = 0;
    TestTrue(TEXT("Zero XP and exact zero/one probabilities support explicit reward tuning"), Profile->IsValidDefinition());
    Profile->MaxLevel = 1;
    TestTrue(TEXT("A capped level-one profile remains valid"), Profile->IsValidDefinition());
    TestEqual(TEXT("A level-one cap cannot advance on large rewards"), Profile->GetLevelForExperience(MAX_int64), 1);
    TestEqual(TEXT("Level-one cap has no next span"), Profile->GetExperienceToNextLevel(1), int64(0));
    Profile->MaxLevel = 1000; Profile->BaseExperienceToLevel = 1000000; Profile->ExperiencePerLevel = 1000000;
    TestTrue(TEXT("Maximum supported curve is valid"), Profile->IsValidDefinition());
    TestEqual(TEXT("Large cumulative XP is retained beyond int32"), Profile->GetExperienceForLevel(1000), int64(499500000000));
    TestEqual(TEXT("Large exact threshold resolves correctly"), Profile->GetLevelForExperience(499500000000LL), 1000);
    for (float InvalidChance : {-0.01f, 1.01f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        Profile->NormalDropChance = InvalidChance;
        TestFalse(TEXT("Out-of-range and nonfinite drop probabilities are rejected"), Profile->IsValidDefinition());
        TestEqual(TEXT("Invalid profile cannot generate a drop chance"), Profile->GetDropChance(EAscendProgressionRewardKind::Boss), 0.f);
    }
    Profile->NormalDropChance = 0.f;
    Profile->BaseExperienceToLevel = 0;
    TestFalse(TEXT("A free level would produce an ambiguous curve and is rejected"), Profile->IsValidDefinition());
    Profile->BaseExperienceToLevel = 100;
    Profile->ExperiencePerLevel = -1;
    TestFalse(TEXT("Decreasing level cost is rejected"), Profile->IsValidDefinition());
    Profile->ExperiencePerLevel = 50;
    Profile->NormalExperience = -1;
    TestFalse(TEXT("Negative rewards are rejected"), Profile->IsValidDefinition());
    Profile->NormalExperience = 20;
    Profile->MaxLevel = MAX_int32;
    TestFalse(TEXT("Unbounded level count is rejected before arithmetic"), Profile->IsValidDefinition());
    TestEqual(TEXT("Invalid curves do not compute overflowing cumulative totals"), Profile->GetExperienceForLevel(MAX_int32), int64(0));
    return true;
}
#endif
