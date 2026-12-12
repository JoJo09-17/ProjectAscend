#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Progression/AscendCharacterProgressionDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicCatalogTest, "Ascend.Magic.Catalog.FiveElementsFourteenScrollsEach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicCatalogTest::RunTest(const FString&)
{
    auto* Catalog = LoadObject<UAscendMagicScrollCatalog>(nullptr, TEXT("/Game/Combat/Magic/DA_MagicScrollCatalog.DA_MagicScrollCatalog"));
    if (!TestNotNull(TEXT("Authored catalog exists"), Catalog)) { return false; }
    TestTrue(TEXT("Every authored definition and reward reference validates"), Catalog->IsValidCatalog());
    TestEqual(TEXT("Element scrolls and three shared Archer passives"), Catalog->Scrolls.Num(), 73);
    TestTrue(TEXT("Production scrolls require level-eligible actual drops"), Catalog->bUnlockByLevelDrops);
    TestFalse(TEXT("Completed runs cannot also grant the whole collection"), Catalog->bUnlockByDungeonCompletions);
    auto* Progression = LoadObject<UAscendCharacterProgressionDefinition>(nullptr,
        TEXT("/Game/Combat/Magic/DA_CharacterProgression.DA_CharacterProgression"));
    if (!TestNotNull(TEXT("Authored character progression profile exists"), Progression)) { return false; }
    TestEqual(TEXT("Catalog references the generated experience/drop profile"), Catalog->ProgressionProfile.Get(), Progression);
    TestTrue(TEXT("Authored experience curve and probabilities are valid"), Progression->IsValidDefinition());
    TestEqual(TEXT("New collection starts with five active scrolls"), Catalog->StarterSpells.Num(), 5);
    TestTrue(TEXT("Catalog leaves per-element initial equipment to the spellbook"), Catalog->StarterSlots.IsEmpty());
    TestEqual(TEXT("The four old completion tiers remain available for save migration"), Catalog->CompletionRewards.Num(), 4);
    TSet<FName> Reachable;
    for (FName Id : Catalog->StarterSpells) { Reachable.Add(Id); }
    for (const auto& Reward : Catalog->CompletionRewards)
        for (FName Id : Reward.ScrollIds) { Reachable.Add(Id); }
    const int32 ExpectedEligible[] = {5, 15, 20, 30, 35, 45, 50, 55, 55, 60, 60, 65};
    for (int32 Level = 1; Level <= 12; ++Level)
    {
        int32 Eligible = 0;
        for (const auto& Scroll : Catalog->Scrolls)
        {
            const int32 Required = Scroll ? Catalog->GetRequiredLevel(Scroll->SpellId) : INDEX_NONE;
            if (Required >= 1 && Required <= Level && !Catalog->IsStarterScroll(Scroll->SpellId)) { ++Eligible; }
        }
        TestEqual(FString::Printf(TEXT("Level %d admits the expected non-starter pool without teaching it"), Level), Eligible, ExpectedEligible[Level - 1] + 3);
    }
    const EAscendElement Elements[] = {EAscendElement::Wind, EAscendElement::Water, EAscendElement::Earth, EAscendElement::Thunder, EAscendElement::Fire};
    for (EAscendElement Element : Elements)
    {
        int32 Active = 0, Passive = 0, StarterActive = 0, StarterPassive = 0, Fan = 0, ForwardPulse = 0;
        for (const auto& Scroll : Catalog->Scrolls)
        {
            if (!Scroll || Scroll->Element != Element) { continue; }
            if (Scroll->IsPassive()) { ++Passive; } else { ++Active; }
            if (!Scroll->IsPassive())
            {
                TestTrue(Scroll->SpellId.ToString() + TEXT(" consumes element energy"), Scroll->EnergyCost > 0.f);
                if (Scroll->Execution == EAscendScrollExecution::Projectile && Scroll->ProjectileCount > 1)
                {
                    ++Fan;
                    TestTrue(Scroll->SpellId.ToString() + TEXT(" spreads its volley"), Scroll->ProjectileSpreadDegrees > 0.f);
                    TestEqual(Scroll->SpellId.ToString() + TEXT(" cannot enter the drop pool before level six"), Catalog->GetRequiredLevel(Scroll->SpellId), 6);
                }
                if (Scroll->Execution == EAscendScrollExecution::Pulse && Scroll->PulseForwardOffset > 0.f)
                {
                    ++ForwardPulse;
                    TestTrue(Scroll->SpellId.ToString() + TEXT(" has a reachable authored distance"), Scroll->PulseForwardOffset <= Scroll->Range);
                    TestEqual(Scroll->SpellId.ToString() + TEXT(" cannot enter the drop pool before level eight"), FMath::Min(Catalog->GetRequiredLevel(Scroll->SpellId), 8), 8);
                }
            }
            if (Catalog->StarterSpells.Contains(Scroll->SpellId))
            {
                if (Scroll->IsPassive()) { ++StarterPassive; } else { ++StarterActive; }
                TestEqual(Scroll->SpellId.ToString() + TEXT(" is usable at level one"), Scroll->RequiredLevel, 1);
            }
            TestTrue(Scroll->SpellId.ToString() + TEXT(" retains its legacy migration assignment"), Reachable.Contains(Scroll->SpellId) == (Scroll->RequiredLevel <= 8));
            TestTrue(Scroll->SpellId.ToString() + TEXT(" has a reachable level"), Scroll->RequiredLevel >= 1 && Scroll->RequiredLevel <= Progression->MaxLevel);
            TestTrue(Scroll->SpellId.ToString() + TEXT(" has a positive finite drop weight"), FMath::IsFinite(Scroll->DropWeight) && Scroll->DropWeight > 0.f);
            TestFalse(Scroll->SpellId.ToString() + TEXT(" has an icon"), Scroll->Icon.IsNull());
            TestFalse(Scroll->SpellId.ToString() + TEXT(" explains its actual effect"), Scroll->Description.IsEmpty());
        }
        TestEqual(FString::Printf(TEXT("Element %d has seven active scrolls"), int32(Element)), Active, 7);
        TestEqual(FString::Printf(TEXT("Element %d has seven passive scrolls"), int32(Element)), Passive, 7);
        TestEqual(FString::Printf(TEXT("Element %d has one fan volley"), int32(Element)), Fan, 1);
        for (auto Profession : {EAscendScrollProfession::Saber,EAscendScrollProfession::Fighter,EAscendScrollProfession::Archer})
            TestTrue(TEXT("Every element offers an exclusive active for each profession"),Catalog->Scrolls.ContainsByPredicate([&](const UAscendMagicScrollDefinition* Scroll)
                { return Scroll && Scroll->Element==Element && !Scroll->IsPassive() && Scroll->Profession==Profession; }));
        TestEqual(FString::Printf(TEXT("Element %d starts with exactly one active scroll"), int32(Element)), StarterActive, 1);
        TestEqual(FString::Printf(TEXT("Element %d starts without passive scrolls"), int32(Element)), StarterPassive, 0);
        for (int32 Level = 1; Level <= 12; ++Level)
        {
            int32 LevelActives = 0, LevelPassives = 0;
            for (const auto& Scroll : Catalog->Scrolls)
                if (Scroll && Scroll->Element == Element && Scroll->RequiredLevel == Level)
                { if (Scroll->IsPassive()) { ++LevelPassives; } else { ++LevelActives; } }
            TestEqual(FString::Printf(TEXT("Element %d level %d active eligibility"), int32(Element), Level), LevelActives, Level == 1 || Level % 2 == 0 ? 1 : 0);
            TestEqual(FString::Printf(TEXT("Element %d level %d passive eligibility"), int32(Element), Level), LevelPassives, Level < 8 ? 1 : 0);
        }
    }
    return true;
}
#endif
