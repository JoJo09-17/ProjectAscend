#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Roguelike/Tests/AscendBuildTestRuntime.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/AscendBuildDefinition.h"
#include "Roguelike/AscendEmberBuild.h"
#include "Roguelike/AscendBuildBurst.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "AscendGameplayTags.h"

namespace AscendBuildTests
{
    struct FWorldScope
    {
        UWorld* World = nullptr;
        FWorldScope()
        {
            FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
            World = UWorld::CreateWorld(EWorldType::Game, false,
                MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("BuildFoundationWorld")), GetTransientPackage());
            Context.SetCurrentWorld(World);
            World->InitializeActorsForPlay(FURL());
        }
        ~FWorldScope()
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        AAscendPlayerCharacter* SpawnHero(float X = 0.f) const
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Hero = World->SpawnActor<AAscendPlayerCharacter>(FVector(X, 0, 300), FRotator::ZeroRotator, Params);
            Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
            auto* ASC = Hero->GetAbilitySystemComponent();
            ASC->InitAbilityActorInfo(Hero, Hero);
            if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
            {
                ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero));
            }
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 100.f);
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 100.f);
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(), 100.f);
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), 0.f);
            Hero->MeleeCombat->Profile = NewObject<UAscendMeleeProfile>(Hero);
            Hero->MeleeCombat->Profile->CombatStyle = EAscendCombatProfileStyle::Saber;
            Hero->Elements->Profile = NewObject<UAscendElementProfile>(Hero);
            Hero->Elements->InitializeAbilitySystem(ASC);
            Hero->Elements->SetElement(EAscendElement::Fire);
            return Hero;
        }

        AAscendBuildTestEnemy* SpawnEnemy(float X, float Y = 0.f) const
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Enemy = World->SpawnActor<AAscendBuildTestEnemy>(FVector(X, Y, 300), FRotator::ZeroRotator, Params);
            auto* ASC = Enemy->GetAbilitySystemComponent();
            ASC->InitAbilityActorInfo(Enemy, Enemy);
            if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
            {
                ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Enemy));
            }
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 10000.f);
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 10000.f);
            Enemy->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
            Enemy->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Enemy->GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Overlap);
            Enemy->GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            return Enemy;
        }
    };

    UAscendBuildComponent* Component(AAscendPlayerCharacter* Hero)
    {
        auto* Build = Hero->FindComponentByClass<UAscendBuildComponent>();
        if (!Build)
        {
            Build = NewObject<UAscendBuildComponent>(Hero);
            Hero->AddInstanceComponent(Build);
            Build->RegisterComponent();
        }
        return Build;
    }

    UAscendBuildUpgrade* Upgrade(UObject* Outer, FName Id, FName Branch, bool bCapstone = false)
    {
        auto* Result = NewObject<UAscendBuildUpgrade>(Outer);
        Result->UpgradeId = Id;
        Result->DisplayName = FText::FromName(Id);
        Result->Description = FText::FromString(TEXT("A transient reward fixture."));
        Result->Branch = Branch;
        Result->MaxRank = bCapstone ? 1 : 2;
        Result->bCapstone = bCapstone;
        Result->Parameters.Add(TEXT("TestEffect"), FVector2D(3.f, 7.f));
        return Result;
    }

    UAscendBuildDefinition* Definition(UObject* Outer, FName Id, TSubclassOf<UAscendBuildRuntime> Runtime = UAscendBuildTestRuntime::StaticClass())
    {
        auto* Result = NewObject<UAscendBuildDefinition>(Outer);
        Result->BuildId = Id;
        Result->DisplayName = FText::FromName(Id);
        Result->Description = FText::FromString(TEXT("Transient Saber/Fire build, not a content asset."));
        Result->CombatStyle = EAscendCombatProfileStyle::Saber;
        Result->Element = EAscendElement::Fire;
        Result->RuntimeClass = Runtime;
        Result->Upgrades.Add(Upgrade(Result, TEXT("Spread.A"), TEXT("Spread")));
        Result->Upgrades.Add(Upgrade(Result, TEXT("Burst.B"), TEXT("Burst")));
        Result->Upgrades.Add(Upgrade(Result, TEXT("Skill.C"), TEXT("Skill")));
        return Result;
    }

    TArray<FName> OfferIds(const TArray<UAscendBuildUpgrade*>& Offers)
    {
        TArray<FName> Result;
        for (const auto* Offer : Offers) { Result.Add(Offer->UpgradeId); }
        return Result;
    }

    UAscendEmberBuildDefinition* EmberDefinition(AAscendPlayerCharacter* Hero)
    {
        auto* Def = NewObject<UAscendEmberBuildDefinition>(Hero);
        Def->BuildId = TEXT("Saber.Fire.EmberCombatFixture");
        Def->DisplayName = FText::FromString(TEXT("Transient Ember Sword"));
        Hero->Elements->SetAffinity(EAscendElement::Fire, 0.f);
        // The burst must not accidentally add the source's authored base damage again.
        Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UAscendAttributeSet::GetDamageAttribute(), 100.f);
        return Def;
    }

    float Health(AAscendCharacterBase* Actor)
    {
        return Actor->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
    }

    FAscendBuildHit DirectHit(UAscendBuildComponent* Build, AAscendCharacterBase* Target, uint64 Attack, uint64 Window,
        bool bHeavy = false, int32 SkillSlot = 0, float Damage = 1.f, bool bFinisher = false)
    {
        auto* Hero = CastChecked<AAscendCharacterBase>(Build->GetOwner());
        auto* SourceASC = Hero->GetAbilitySystemComponent();
        FAscendBuildHit Event;
        Event.Target = Target;
        Event.Point = Target->GetActorLocation();
        Event.HealthBefore = Health(Target);
        Event.AttackId = Attack;
        Event.WindowId = Window;
        Event.bHeavy = bHeavy;
        Event.SkillSlot = SkillSlot;
        Event.bFinisher = bFinisher;
        const FHitResult Hit(Target, Target->GetCapsuleComponent(), Event.Point, FVector(-1, 0, 0));
        auto Context = SourceASC->MakeEffectContext();
        Context.AddInstigator(Hero, Hero);
        Context.AddHitResult(Hit);
        auto Spec = SourceASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, Context);
        Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Damage);
        Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier, 0.f);
        SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target->GetAbilitySystemComponent());
        Event.HealthAfter = Health(Target);
        Build->NotifyDirectHit(Event);
        return Event;
    }

    void AddParameterUpgrade(UAscendEmberBuildDefinition* Def, FName Parameter, float Amount, bool bCapstone = false)
    {
        auto* Item = Upgrade(Def, Parameter, bCapstone ? FName(TEXT("Test.Capstone")) : FName(TEXT("Test")), bCapstone);
        Item->MaxRank = 1;
        Item->Parameters.Reset();
        Item->Parameters.Add(Parameter, FVector2D(Amount, Amount));
        Def->Upgrades.Add(Item);
    }

    bool AcquireAll(UAscendBuildComponent* Build)
    {
        for (int32 I = 0; I < 40; ++I)
        {
            const auto Offers = Build->GenerateOffers(true);
            if (Offers.IsEmpty()) { return true; }
            if (!Build->ChooseUpgrade(Offers[0]->UpgradeId)) { return false; }
        }
        return false;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendBuildMultipleFireBuildsTest,
    "Ascend.Roguelike.Builds.MultipleBuildsPerProfessionAndElement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendBuildMultipleFireBuildsTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* First = Definition(Hero, TEXT("Saber.Fire.EmberFixture"));
    auto* Second = Definition(Hero, TEXT("Saber.Fire.OtherFixture"), UAscendAlternateBuildTestRuntime::StaticClass());
    auto* Catalog = NewObject<UAscendBuildCatalog>(Hero);
    Catalog->Builds = {First, Second};
    TestTrue(TEXT("First independent fire build is valid"), First->IsValidDefinition());
    TestTrue(TEXT("Second independent fire build is valid"), Second->IsValidDefinition());
    const auto Eligible = Catalog->GetEligibleBuilds(Hero);
    TestEqual(TEXT("An element/profession pair offers both builds rather than replacing one"), Eligible.Num(), 2);
    TestTrue(TEXT("Both distinct identities reach selection"), Eligible.Contains(First) && Eligible.Contains(Second));

    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("The first fire build starts"), Build->StartBuild(First, 710))) { return false; }
    auto* OldRuntime = Cast<UAscendBuildTestRuntime>(Build->GetRuntime());
    if (!TestNotNull(TEXT("Selected build owns a concrete runtime"), OldRuntime)) { return false; }
    Build->GenerateOffers(false);
    TestTrue(TEXT("An offered upgrade can be acquired"), Build->ChooseUpgrade(TEXT("Spread.A")));
    TestEqual(TEXT("The first build receives its own acquired rank"), Build->GetRank(TEXT("Spread.A")), 1);
    Build->NotifyDodge();
    Build->NotifySkillCommitted(2);
    TestEqual(TEXT("Dodge routes to the selected runtime"), OldRuntime->DodgeCount, 1);
    TestEqual(TEXT("Successful skill commit routes to the selected runtime"), OldRuntime->SkillCount, 1);

    TestTrue(TEXT("The alternative fire build can be selected"), Build->StartBuild(Second, 711));
    TestTrue(TEXT("Switching shuts down the old implementation"), OldRuntime->bShutdown);
    TestTrue(TEXT("Switching creates the requested alternative implementation"),
        Build->GetRuntime() && Build->GetRuntime()->GetClass() == UAscendAlternateBuildTestRuntime::StaticClass());
    TestEqual(TEXT("Switching cannot carry the first build's upgrades"), Build->GetOwnedRanks().Num(), 0);
    TestTrue(TEXT("The selected identity is the alternative build"), Build->GetActiveDefinition() == Second);
    Build->NotifyDodge();
    TestEqual(TEXT("An obsolete runtime no longer receives events"), OldRuntime->DodgeCount, 1);
    TestEqual(TEXT("Alternative implementation receives its own events"),
        CastChecked<UAscendAlternateBuildTestRuntime>(Build->GetRuntime())->DodgeCount, 1);

    Hero->Elements->SetElement(EAscendElement::Wind);
    TestEqual(TEXT("Other elements do not receive these fire build choices"), Catalog->GetEligibleBuilds(Hero).Num(), 0);
    TestFalse(TEXT("A fire build cannot start under a different main element"), Build->StartBuild(First, 712));
    Build->ResetBuild();
    Hero->Elements->SetElement(EAscendElement::Fire);
    Hero->MeleeCombat->Profile->CombatStyle = EAscendCombatProfileStyle::Fighter;
    TestEqual(TEXT("Other professions do not receive Saber build choices"), Catalog->GetEligibleBuilds(Hero).Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendBuildRewardSafetyTest,
    "Ascend.Roguelike.Builds.RewardEligibilityAndSingleClaim",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendBuildRewardSafetyTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Def = Definition(Hero, TEXT("Saber.Fire.RewardFixture"));
    auto* Cap = Upgrade(Def, TEXT("Spread.Capstone"), TEXT("Spread"), true);
    Cap->RequiredBranchRanks = 2;
    FAscendBuildPrerequisite Prerequisite;
    Prerequisite.UpgradeId = TEXT("Spread.A");
    Prerequisite.Rank = 2;
    Cap->Prerequisites.Add(Prerequisite);
    Def->Upgrades.Add(Cap);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("Reward fixture starts"), Build->StartBuild(Def, 20261020))) { return false; }

    auto Offers = Build->GenerateOffers(true);
    TestEqual(TEXT("A locked capstone does not replace a valid normal reward"), Offers.Num(), 3);
    TestFalse(TEXT("Elite guarantee does not bypass capstone prerequisites"), Offers.Contains(Cap));
    TSet<FName> Unique;
    for (const auto* Offer : Offers) { Unique.Add(Offer->UpgradeId); }
    TestEqual(TEXT("Every choice has a unique reward identity"), Unique.Num(), Offers.Num());
    const auto FirstIds = OfferIds(Offers);
    TestTrue(TEXT("Refreshing an unclaimed offer cannot reroll it"), OfferIds(Build->GenerateOffers(false)) == FirstIds);
    TestFalse(TEXT("An unknown reward cannot be injected"), Build->ChooseUpgrade(TEXT("Not.Offered")));
    TestFalse(TEXT("A locked capstone cannot be injected"), Build->ChooseUpgrade(Cap->UpgradeId));
    TestEqual(TEXT("Invalid input cannot acquire an upgrade"), Build->GetOwnedRanks().Num(), 0);
    TestTrue(TEXT("Invalid input does not discard the legitimate choices"), OfferIds(Build->GetCurrentOffers()) == FirstIds);

    TestTrue(TEXT("First offered rank can be claimed"), Build->ChooseUpgrade(TEXT("Spread.A")));
    TestEqual(TEXT("One click grants exactly one rank"), Build->GetRank(TEXT("Spread.A")), 1);
    TestEqual(TEXT("A claim consumes the whole choice, not just its card"), Build->GetCurrentOffers().Num(), 0);
    TestFalse(TEXT("A double click cannot buy a second rank"), Build->ChooseUpgrade(TEXT("Spread.A")));
    TestFalse(TEXT("A stale second card cannot also be claimed"), Build->ChooseUpgrade(TEXT("Burst.B")));
    TestEqual(TEXT("Rank one uses the authored total value"), Build->GetUpgradeValue(TEXT("TestEffect")), 3.f);

    Offers = Build->GenerateOffers(true);
    TestFalse(TEXT("One branch rank does not satisfy a two-rank capstone"), Offers.Contains(Cap));
    TestTrue(TEXT("The second rank is offered while below maximum"), Build->ChooseUpgrade(TEXT("Spread.A")));
    TestEqual(TEXT("Rank two replaces its prior parameter total"), Build->GetUpgradeValue(TEXT("TestEffect")), 7.f);
    TestEqual(TEXT("Branch progress counts acquired ordinary ranks"), Build->GetBranchProgress(TEXT("Spread")), 2);
    Offers = Build->GenerateOffers(true);
    TestTrue(TEXT("Eligible elite reward guarantees at least one capstone"), Offers.Contains(Cap));
    TestFalse(TEXT("A maximum-rank card is not offered again"), Offers.Contains(Def->Upgrades[0]));
    TestTrue(TEXT("The eligible capstone can be acquired"), Build->ChooseUpgrade(Cap->UpgradeId));
    TestEqual(TEXT("A capstone has one acquired rank"), Build->GetRank(Cap->UpgradeId), 1);
    TestEqual(TEXT("Capstones do not satisfy their own branch prerequisites"), Build->GetBranchProgress(TEXT("Spread")), 2);
    Offers = Build->GenerateOffers(true);
    TestFalse(TEXT("An acquired capstone cannot return"), Offers.Contains(Cap));
    TestEqual(TEXT("Only two real remaining cards are offered, never invalid filler"), Offers.Num(), 2);

    for (int32 I = 0; I < 12 && !Offers.IsEmpty(); ++I)
    {
        if (!Build->ChooseUpgrade(Offers[0]->UpgradeId)) { AddError(TEXT("A valid remaining offer could not be claimed")); break; }
        Offers = Build->GenerateOffers(true);
    }
    TestEqual(TEXT("An exhausted pool returns no fake, full-rank or locked upgrades"), Offers.Num(), 0);
    TestFalse(TEXT("An exhausted pool cannot grant a previously acquired capstone"), Build->ChooseUpgrade(Cap->UpgradeId));
    TestEqual(TEXT("Applying ranks never mutates an asset's maximum"), Def->Upgrades[0]->MaxRank, 2);
    TestTrue(TEXT("Applying ranks never rewrites authored effect values"),
        Def->Upgrades[0]->Parameters.FindRef(TEXT("TestEffect")) == FVector2D(3.f, 7.f));
    TestEqual(TEXT("Applying rewards never removes content from a shared definition"), Def->Upgrades.Num(), 4);

    auto* Runtime = CastChecked<UAscendBuildTestRuntime>(Build->GetRuntime());
    Build->ResetBuild();
    TestTrue(TEXT("Reset shuts down the previous runtime"), Runtime->bShutdown);
    TestNull(TEXT("Reset removes the selected build"), Build->GetActiveDefinition());
    TestNull(TEXT("Reset removes the gameplay runtime"), Build->GetRuntime());
    TestEqual(TEXT("Reset removes all acquired ranks"), Build->GetOwnedRanks().Num(), 0);
    TestEqual(TEXT("Reset removes pending rewards"), Build->GetCurrentOffers().Num(), 0);
    TestEqual(TEXT("Reset removes derived parameter effects"), Build->GetUpgradeValue(TEXT("TestEffect")), 0.f);
    TestTrue(TEXT("The unchanged definition starts another fresh run"), Build->StartBuild(Def, 20261020));
    TestTrue(TEXT("The original seed restores the initial reward sequence"), OfferIds(Build->GenerateOffers(true)) == FirstIds);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendBuildSeedIsolationTest,
    "Ascend.Roguelike.Builds.SeedReproducibilityAndRunIsolation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendBuildSeedIsolationTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* FirstHero = Scope.SpawnHero();
    auto* SecondHero = Scope.SpawnHero(2000.f);
    auto* Def = Definition(FirstHero, TEXT("Saber.Fire.SeedFixture"));
    for (int32 I = 0; I < 6; ++I)
    {
        Def->Upgrades.Add(Upgrade(Def, FName(*FString::Printf(TEXT("Extra.%d"), I)), TEXT("Extra")));
    }
    auto* First = Component(FirstHero);
    auto* Second = Component(SecondHero);
    if (!TestTrue(TEXT("First independent run starts"), First->StartBuild(Def, 19260817)) ||
        !TestTrue(TEXT("Second independent run starts"), Second->StartBuild(Def, 19260817))) { return false; }
    for (int32 Room = 0; Room < 12; ++Room)
    {
        const auto FirstOffers = First->GenerateOffers(Room % 3 == 2);
        const auto SecondOffers = Second->GenerateOffers(Room % 3 == 2);
        TestTrue(FString::Printf(TEXT("Same seed and choices reproduce room %d"), Room), OfferIds(FirstOffers) == OfferIds(SecondOffers));
        if (FirstOffers.IsEmpty()) { break; }
        const FName Pick = FirstOffers.Last()->UpgradeId;
        TestTrue(TEXT("First run can acquire its deterministic pick"), First->ChooseUpgrade(Pick));
        TestTrue(TEXT("Second run can acquire the same deterministic pick"), Second->ChooseUpgrade(Pick));
    }
    TestTrue(TEXT("Independent runs never share a mutable runtime"), First->GetRuntime() != Second->GetRuntime());
    const auto SecondRanks = Second->GetOwnedRanks();
    const auto SecondOffers = OfferIds(Second->GenerateOffers());
    First->ResetBuild();
    TestEqual(TEXT("Resetting one run cannot remove another run's acquired ranks"), Second->GetOwnedRanks().Num(), SecondRanks.Num());
    for (const auto& Pair : SecondRanks)
    {
        TestEqual(TEXT("Another run retains each acquired rank"), Second->GetRank(Pair.Key), Pair.Value);
    }
    TestTrue(TEXT("Resetting one run cannot discard another run's pending choices"), OfferIds(Second->GetCurrentOffers()) == SecondOffers);
    TestTrue(TEXT("Another run's runtime remains active"), Second->GetRuntime() && !CastChecked<UAscendBuildTestRuntime>(Second->GetRuntime())->bShutdown);

    TSet<FString> SeedChoices;
    for (int32 Seed = 1; Seed <= 12; ++Seed)
    {
        if (!First->StartBuild(Def, Seed)) { AddError(TEXT("A fresh seed could not start")); break; }
        FString Signature;
        for (FName Id : OfferIds(First->GenerateOffers())) { Signature += Id.ToString() + TEXT("|"); }
        SeedChoices.Add(Signature);
    }
    TestTrue(TEXT("Different run seeds genuinely vary reward choices"), SeedChoices.Num() > 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendBuildContentSafetyTest,
    "Ascend.Roguelike.Builds.InvalidContentCannotStrandOrReplaceRun",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendBuildContentSafetyTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Valid = Definition(Hero, TEXT("Saber.Fire.ValidFixture"));
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("A valid run starts before checking an invalid replacement"), Build->StartBuild(Valid, 77))) { return false; }
    auto* OriginalRuntime = CastChecked<UAscendBuildTestRuntime>(Build->GetRuntime());

    auto* Invalid = Definition(Hero, TEXT("Saber.Fire.InvalidFixture"));
    Invalid->RuntimeClass = UAscendBuildRuntime::StaticClass();
    TestFalse(TEXT("An abstract runtime is rejected before spawning it"), Invalid->IsValidDefinition());
    TestFalse(TEXT("Invalid content cannot replace a working run"), Build->StartBuild(Invalid, 88));
    TestTrue(TEXT("Failed validation leaves the working runtime alive"), Build->GetRuntime() == OriginalRuntime && !OriginalRuntime->bShutdown);
    TestEqual(TEXT("Failed validation preserves the working seed"), Build->GetRunSeed(), 77);

    Invalid->RuntimeClass = UAscendBuildTestRuntime::StaticClass();
    Invalid->Upgrades[1]->UpgradeId = Invalid->Upgrades[0]->UpgradeId;
    TestFalse(TEXT("Two cards cannot share one upgrade identity"), Invalid->IsValidDefinition());
    Invalid->Upgrades[1]->UpgradeId = TEXT("Burst.B");
    FAscendBuildPrerequisite Requirement;
    Requirement.UpgradeId = TEXT("Missing.Card");
    Requirement.Rank = 1;
    Invalid->Upgrades[0]->Prerequisites = {Requirement};
    TestFalse(TEXT("A missing prerequisite is rejected instead of silently hiding a card forever"), Invalid->IsValidDefinition());
    Requirement.UpgradeId = TEXT("Burst.B");
    Invalid->Upgrades[0]->Prerequisites = {Requirement};
    Requirement.UpgradeId = TEXT("Spread.A");
    Invalid->Upgrades[1]->Prerequisites = {Requirement};
    TestFalse(TEXT("A prerequisite cycle cannot enter the reward pool"), Invalid->IsValidDefinition());
    Invalid->Upgrades[0]->Prerequisites.Reset();
    Invalid->Upgrades[1]->Prerequisites.Reset();
    auto* Cap = Upgrade(Invalid, TEXT("Unreachable.Capstone"), TEXT("No.Ordinary.Cards"), true);
    Cap->RequiredBranchRanks = 1;
    Invalid->Upgrades.Add(Cap);
    TestFalse(TEXT("A capstone with no possible branch progression is rejected"), Invalid->IsValidDefinition());
    Cap->Branch = TEXT("Spread");
    Cap->RequiredBranchRanks = 2;
    TestTrue(TEXT("Correcting the content restores a usable build"), Invalid->IsValidDefinition());

    auto* Catalog = NewObject<UAscendBuildCatalog>(Hero);
    Catalog->Builds = {Valid, nullptr, Invalid, Valid};
    TestEqual(TEXT("Invalid/null/duplicate catalog entries cannot duplicate choices"), Catalog->GetEligibleBuilds(Hero).Num(), 2);
    Invalid->BuildId = Valid->BuildId;
    TestEqual(TEXT("A duplicate build identity is not offered as a second build"), Catalog->GetEligibleBuilds(Hero).Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendBuildEventGuardsTest,
    "Ascend.Roguelike.Builds.ConfirmedEventsAndDeathGuards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendBuildEventGuardsTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnHero(2000.f);
    auto* Build = Component(Hero);
    auto* Def = Definition(Hero, TEXT("Saber.Fire.EventFixture"));
    if (!TestTrue(TEXT("Event fixture starts"), Build->StartBuild(Def, 123))) { return false; }
    auto* Runtime = CastChecked<UAscendBuildTestRuntime>(Build->GetRuntime());
    FAscendBuildHit Hit;
    Hit.Target = Target;
    Hit.HealthBefore = 10.f;
    Hit.HealthAfter = 9.f;
    Hit.AttackId = 1;
    Hit.WindowId = 1;
    Build->NotifyDirectHit(Hit);
    TestEqual(TEXT("A confirmed positive health loss reaches the selected runtime"), Runtime->HitCount, 1);
    Hit.HealthAfter = Hit.HealthBefore;
    Build->NotifyDirectHit(Hit);
    Hit.HealthAfter = 20.f;
    Build->NotifyDirectHit(Hit);
    Hit.HealthAfter = -1.f;
    Build->NotifyDirectHit(Hit);
    Hit.HealthAfter = 9.f;
    Hit.Target = Hero;
    Build->NotifyDirectHit(Hit);
    Hit.Target.Reset();
    Build->NotifyDirectHit(Hit);
    TestEqual(TEXT("No damage, healing, invalid health, self and missing targets do not trigger build effects"), Runtime->HitCount, 1);
    Hit.Target = Target;
    Hit.HealthAfter = 0.f;
    Build->NotifyDirectHit(Hit);
    TestEqual(TEXT("A killing direct hit remains available to on-kill mechanics"), Runtime->HitCount, 2);
    Build->NotifySkillCommitted(0);
    Build->NotifySkillCommitted(4);
    TestEqual(TEXT("Unknown skill slots do not trigger skill synergies"), Runtime->SkillCount, 0);
    Build->NotifySkillCommitted(3);
    Build->NotifyDodge();
    TestEqual(TEXT("An existing ultimate slot is accepted"), Runtime->SkillCount, 1);
    TestEqual(TEXT("A successful dodge is accepted"), Runtime->DodgeCount, 1);

    Hero->Die();
    Build->NotifyDirectHit(Hit);
    Build->NotifySkillCommitted(1);
    Build->NotifyDodge();
    TestEqual(TEXT("A dead owner cannot keep applying on-hit build effects"), Runtime->HitCount, 2);
    TestEqual(TEXT("A dead owner cannot keep activating skill synergies"), Runtime->SkillCount, 1);
    TestEqual(TEXT("A dead owner cannot keep granting dodge synergies"), Runtime->DodgeCount, 1);
    TestEqual(TEXT("A dead owner cannot generate another reward"), Build->GenerateOffers().Num(), 0);
    TestFalse(TEXT("A dead owner cannot start a new build without a real restart"), Build->StartBuild(Def, 456));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberCoreCombatTest,
    "Ascend.Roguelike.Ember.CoreLoopAndRealGASExplosion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberCoreCombatTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    auto* Near = Scope.SpawnEnemy(620.f);
    auto* Far = Scope.SpawnEnemy(1500.f);
    auto* Ally = Scope.SpawnHero(600.f);
    auto* Def = EmberDefinition(Hero);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("The Ember Sword core starts without a lucky reward drop"), Build->StartBuild(Def, 17))) { return false; }
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());

    // Real overlap queries encounter more than one Pawn primitive on this actor.
    // A blast still has to apply one health loss to the actor, as for slime fragment proxies.
    auto* ExtraProxy = NewObject<UBoxComponent>(Near);
    Near->AddInstanceComponent(ExtraProxy);
    ExtraProxy->SetBoxExtent(FVector(25.f));
    ExtraProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ExtraProxy->SetCollisionObjectType(ECC_Pawn);
    ExtraProxy->SetCollisionResponseToAllChannels(ECR_Overlap);
    ExtraProxy->RegisterComponent();
    ExtraProxy->SetWorldLocation(Near->GetActorLocation());

    FAscendBuildHit First = DirectHit(Build, Target, 1, 1);
    TestEqual(TEXT("A committed light hit adds one ember"), Runtime->GetEmberStacks(Target), 1);
    Build->NotifyDirectHit(First);
    TestEqual(TEXT("Repeated sweeps in the same damage window do not multiply stacks"), Runtime->GetEmberStacks(Target), 1);
    DirectHit(Build, Target, 1, 2);
    TestEqual(TEXT("A new valid window in a multi-hit attack can add a stack"), Runtime->GetEmberStacks(Target), 2);
    DirectHit(Build, Target, 2, 3, true);
    TestEqual(TEXT("An early heavy attack preserves sub-threshold embers"), Runtime->GetEmberStacks(Target), 2);
    TestEqual(TEXT("A sub-threshold heavy attack does not detonate"), Runtime->GetDetonationCount(), 0);
    DirectHit(Build, Near, 3, 4, false, 0, 0.f);
    TestEqual(TEXT("A swing with no actual health loss cannot mark a target"), Runtime->GetEmberStacks(Near), 0);

    DirectHit(Build, Target, 4, 5);
    TestEqual(TEXT("Three light windows reach the detonation threshold"), Runtime->GetEmberStacks(Target), 3);
    const float TargetBefore = Health(Target), NearBefore = Health(Near), FarBefore = Health(Far), AllyBefore = Health(Ally);
    DirectHit(Build, Target, 5, 6, true);
    const float ExpectedBurst = Def->DamagePerStack * 3.f;
    TestTrue(TEXT("Primary victim takes its direct hit and exactly one real GAS explosion"),
        FMath::IsNearlyEqual(Health(Target), TargetBefore - 1.f - ExpectedBurst, .01f));
    TestTrue(TEXT("An adjacent hostile receives one blast despite multiple collision components"),
        FMath::IsNearlyEqual(Health(Near), NearBefore - ExpectedBurst, .01f));
    TestEqual(TEXT("A distant enemy is not damaged"), Health(Far), FarBefore);
    TestEqual(TEXT("Nearby friendly actors are not damaged"), Health(Ally), AllyBefore);
    TestEqual(TEXT("One qualifying heavy hit creates one detonation"), Runtime->GetDetonationCount(), 1);
    TestEqual(TEXT("Detonation consumes the primary victim's marks"), Runtime->GetEmberStacks(Target), 0);
    TestEqual(TEXT("Blast damage does not generate another direct-hit mark"), Runtime->GetEmberStacks(Near), 0);
    TestTrue(TEXT("Damage telemetry counts actual committed blast health loss"),
        FMath::IsNearlyEqual(Runtime->GetExplosionDamage(), 2.f * ExpectedBurst, .01f));
    auto* Burst = Cast<AAscendBuildBurst>(Near->LastDamageSource.Get());
    TestNotNull(TEXT("Explosion reaction uses its own non-blade effect causer"), Burst);
    TestTrue(TEXT("The separate explosion causer retains player ownership and instigation"),
        Burst && Burst->GetOwner() == Hero && Burst->GetInstigator() == Hero);
    DirectHit(Build, Target, 6, 7, true);
    TestEqual(TEXT("A second heavy without new setup cannot chain-explode"), Runtime->GetDetonationCount(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberExpiryAndResetTest,
    "Ascend.Roguelike.Ember.ExpiryAndRestartCancelPendingEffects",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberExpiryAndResetTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    auto* Def = EmberDefinition(Hero);
    Def->MarkDuration = .1f;
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("A transient short-expiry ruleset starts"), Build->StartBuild(Def, 18))) { return false; }
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    DirectHit(Build, Target, 1, 1);
    const float AfterDirectDamage = Health(Target);
    Scope.World->Tick(LEVELTICK_All, .2f);
    Runtime->Tick(.2f);
    TestEqual(TEXT("Unrefreshed embers expire using gameplay time"), Runtime->GetEmberStacks(Target), 0);
    TestEqual(TEXT("The base ember mark itself does not deal periodic damage"), Health(Target), AfterDirectDamage);
    TArray<UTextRenderComponent*> Labels;
    Target->GetComponents(Labels);
    TestEqual(TEXT("Expired marks remove their world marker components"), Labels.Num(), 0);

    auto* EchoDef = EmberDefinition(Hero);
    AddParameterUpgrade(EchoDef, TEXT("EchoBlast"), 1.f, true);
    if (!TestTrue(TEXT("A build with an earned delayed-blast mechanic starts"), Build->StartBuild(EchoDef, 19))) { return false; }
    TestTrue(TEXT("The delayed-blast upgrade is acquired through an actual offer"), AcquireAll(Build));
    Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    for (uint64 I = 1; I <= 8; ++I) { DirectHit(Build, Target, 20 + I, 20 + I); }
    TestEqual(TEXT("Repeated valid hits respect the authored stack cap"), Runtime->GetEmberStacks(Target), EchoDef->MaxStacks);
    DirectHit(Build, Target, 40, 40, true);
    TestEqual(TEXT("A full-stack heavy starts the first blast"), Runtime->GetDetonationCount(), 1);
    DirectHit(Build, Target, 41, 41);
    Target->GetComponents(Labels);
    TestTrue(TEXT("An active mark is visible before restart"), Labels.Num() > 0);
    const float BeforeReset = Health(Target);
    Build->ResetBuild();
    Labels.Reset(); Target->GetComponents(Labels);
    TestEqual(TEXT("Restart clears the old run's marker components"), Labels.Num(), 0);
    Scope.World->Tick(LEVELTICK_All, .6f);
    Runtime->Tick(.6f);
    TestEqual(TEXT("A queued delayed blast cannot escape the old run after reset"), Health(Target), BeforeReset);
    TestEqual(TEXT("The old runtime has no surviving marks"), Runtime->GetEmberStacks(Target), 0);
    TestTrue(TEXT("A fresh run can start from the same unchanged content"), Build->StartBuild(EchoDef, 19));
    auto* Fresh = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    TestTrue(TEXT("A fresh run owns a new runtime object"), Fresh != Runtime);
    TestEqual(TEXT("A fresh run has no prior detonations"), Fresh->GetDetonationCount(), 0);
    TestEqual(TEXT("A fresh run has no prior damage telemetry"), Fresh->GetExplosionDamage(), 0.f);
    TestEqual(TEXT("A fresh run has no prior earned echo upgrade"), Build->GetRank(TEXT("EchoBlast")), 0);
    TestEqual(TEXT("A fresh run has no previous enemy marks"), Fresh->GetEmberStacks(Target), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberSpreadAndKillTest,
    "Ascend.Roguelike.Ember.SpreadAndLethalHeavyKeepPlayerOwnership",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberSpreadAndKillTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    auto* Near = Scope.SpawnEnemy(620.f);
    auto* Def = EmberDefinition(Hero);
    AddParameterUpgrade(Def, TEXT("SpreadTargets"), 1.f);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("Spread build starts"), Build->StartBuild(Def, 20))) { return false; }
    TestTrue(TEXT("Spread is acquired through a valid reward"), AcquireAll(Build));
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    const FAscendBuildHit First = DirectHit(Build, Target, 1, 1);
    TestEqual(TEXT("A spreading light hit marks its main victim"), Runtime->GetEmberStacks(Target), 1);
    TestEqual(TEXT("A spreading light hit also sets up a nearby hostile"), Runtime->GetEmberStacks(Near), 1);
    Build->NotifyDirectHit(First);
    TestEqual(TEXT("Repeating the same window cannot spread a second time"), Runtime->GetEmberStacks(Near), 1);
    TestEqual(TEXT("Spreading embers adds no hidden direct damage"), Health(Near), 10000.f);

    auto* KillDef = EmberDefinition(Hero);
    AddParameterUpgrade(KillDef, TEXT("KillTransferTargets"), 1.f);
    if (!TestTrue(TEXT("A separate kill-transfer ruleset starts"), Build->StartBuild(KillDef, 21))) { return false; }
    TestTrue(TEXT("Kill transfer is acquired through a valid reward"), AcquireAll(Build));
    Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    auto* LethalTarget = Scope.SpawnEnemy(2500.f);
    auto* Survivor = Scope.SpawnEnemy(2620.f);
    for (uint64 I = 1; I <= 3; ++I) { DirectHit(Build, LethalTarget, 10 + I, 10 + I); }
    LethalTarget->GetAbilitySystemComponent()->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 1.f);
    const float Before = Health(Survivor);
    DirectHit(Build, LethalTarget, 30, 30, true, 0, 1.f);
    TestTrue(TEXT("The primary direct hit can kill its marked victim"), LethalTarget->IsDead());
    TestEqual(TEXT("A lethal heavy still cashes out the marks before death cleanup loses them"), Runtime->GetDetonationCount(), 1);
    TestTrue(TEXT("A lethal heavy delivers its real explosion to the neighboring survivor"),
        FMath::IsNearlyEqual(Health(Survivor), Before - 3.f * KillDef->DamagePerStack, .01f));
    TestEqual(TEXT("A marked direct kill transfers its setup to the next living target"), Runtime->GetEmberStacks(Survivor), 3);
    TestEqual(TEXT("A dead enemy does not retain a mark"), Runtime->GetEmberStacks(LethalTarget), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberSkillSynergyTest,
    "Ascend.Roguelike.Ember.SkillAndDodgeSynergiesStayBounded",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberSkillSynergyTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    auto* Def = EmberDefinition(Hero);
    AddParameterUpgrade(Def, TEXT("DodgeStacks"), 2.f);
    AddParameterUpgrade(Def, TEXT("IaidoStacks"), 3.f);
    AddParameterUpgrade(Def, TEXT("SpinStacks"), 1.f);
    AddParameterUpgrade(Def, TEXT("UltimateStacks"), 3.f);
    AddParameterUpgrade(Def, TEXT("RetainedStacks"), 1.f);
    AddParameterUpgrade(Def, TEXT("EnergyRefund"), 5.f);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("A skill-combination build starts"), Build->StartBuild(Def, 22))) { return false; }
    TestTrue(TEXT("Every skill modifier is obtained through valid single-claim offers"), AcquireAll(Build));
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    Build->NotifyDodge();
    DirectHit(Build, Target, 1, 1);
    TestEqual(TEXT("A successful dodge empowers the next light hit"), Runtime->GetEmberStacks(Target), 3);
    DirectHit(Build, Target, 1, 2);
    TestEqual(TEXT("The dodge follow-up is consumed rather than applying to every later light"), Runtime->GetEmberStacks(Target), 4);
    DirectHit(Build, Target, 2, 3, true);
    TestEqual(TEXT("An acquired retained-ember modifier preserves its authored residual stack"), Runtime->GetEmberStacks(Target), 1);
    TestEqual(TEXT("A qualifying heavy refunds elemental energy"), Hero->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 5.f);
    const FAscendBuildHit Skill = DirectHit(Build, Target, 3, 4, false, 2);
    TestEqual(TEXT("Iaido has its own stack modifier"), Runtime->GetEmberStacks(Target), 4);
    Build->NotifyDirectHit(Skill);
    TestEqual(TEXT("Repeating a skill's sweep window cannot add its stack burst twice"), Runtime->GetEmberStacks(Target), 4);
    DirectHit(Build, Target, 4, 5, false, 1);
    TestEqual(TEXT("A rotation damage window adds the configured spin stack"), Runtime->GetEmberStacks(Target), 5);
    DirectHit(Build, Target, 5, 6, false, 3);
    TestEqual(TEXT("The upgraded ultimate can set up and detonate embers"), Runtime->GetDetonationCount(), 2);
    TestEqual(TEXT("The ultimate obeys the same residual-ember rule"), Runtime->GetEmberStacks(Target), 1);
    TestEqual(TEXT("Each separate attack refunds energy at most once"), Hero->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 10.f);
    // A second victim detonated by this same ultimate may take damage, but cannot pay a second refund.
    auto* Other = Scope.SpawnEnemy(1600.f);
    DirectHit(Build, Other, 5, 6, false, 3);
    TestEqual(TEXT("One multi-target ultimate can detonate both prepared targets"), Runtime->GetDetonationCount(), 3);
    TestEqual(TEXT("Multi-target hits do not multiply one attack's energy refund"), Hero->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 10.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberEchoAndCoverTest,
    "Ascend.Roguelike.Ember.EchoDealsRealDamageAndRespectsCover",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberEchoAndCoverTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    auto* Near = Scope.SpawnEnemy(620.f);
    auto* Def = EmberDefinition(Hero);
    Def->MaxStacks = 3;
    Def->EchoDelay = .05f;
    AddParameterUpgrade(Def, TEXT("EchoBlast"), 1.f, true);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("Echo build starts"), Build->StartBuild(Def, 23))) { return false; }
    TestTrue(TEXT("Echo is acquired through a legitimate reward"), AcquireAll(Build));
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    for (uint64 I = 1; I <= 3; ++I) { DirectHit(Build, Target, I, I); }
    DirectHit(Build, Target, 4, 4, true);
    const float BeforeEcho = Health(Near);
    Scope.World->Tick(LEVELTICK_All, .2f);
    Runtime->Tick(.2f);
    TestTrue(TEXT("A full-stack detonation delivers the authored delayed half-damage blast"),
        FMath::IsNearlyEqual(Health(Near), BeforeEcho - 3.f * Def->DamagePerStack * Def->EchoDamageScale, .01f));
    TestEqual(TEXT("Echo damage cannot recursively count as another player detonation"), Runtime->GetDetonationCount(), 1);
    TestEqual(TEXT("Echo damage cannot apply a new ember mark"), Runtime->GetEmberStacks(Near), 0);

    Build->ResetBuild();
    auto* CoveredDef = EmberDefinition(Hero);
    TestTrue(TEXT("A fresh core-only build starts for the cover check"), Build->StartBuild(CoveredDef, 24));
    Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    auto* OpenTarget = Scope.SpawnEnemy(2500.f);
    auto* BehindWall = Scope.SpawnEnemy(2620.f);
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Wall = Scope.World->SpawnActor<AActor>(FVector(2560, 0, 300), FRotator::ZeroRotator, Spawn);
    auto* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Wall->AddInstanceComponent(Box);
    Box->SetBoxExtent(FVector(5, 150, 150));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionObjectType(ECC_WorldStatic);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Box->RegisterComponent();
    Box->SetWorldLocation(FVector(2560, 0, 300));
    for (uint64 I = 1; I <= 3; ++I) { DirectHit(Build, OpenTarget, 10 + I, 10 + I); }
    const float CoveredBefore = Health(BehindWall);
    DirectHit(Build, OpenTarget, 14, 14, true);
    TestEqual(TEXT("The open primary target still detonates"), Runtime->GetDetonationCount(), 1);
    TestEqual(TEXT("A nearby enemy behind solid cover is not hit by the blast"), Health(BehindWall), CoveredBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberLethalUltimateAndAttackGuardTest,
    "Ascend.Roguelike.Ember.LethalUltimateAndOneDetonationPerAttack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberLethalUltimateAndAttackGuardTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    auto* Near = Scope.SpawnEnemy(620.f);
    auto* Def = EmberDefinition(Hero);
    AddParameterUpgrade(Def, TEXT("UltimateStacks"), 3.f);
    AddParameterUpgrade(Def, TEXT("RetainedStacks"), 3.f);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("A lethal-ultimate fixture starts"), Build->StartBuild(Def, 25))) { return false; }
    TestTrue(TEXT("The ultimate and residual-stack mechanics are earned"), AcquireAll(Build));
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    Target->GetAbilitySystemComponent()->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 1.f);
    const float Before = Health(Near);
    DirectHit(Build, Target, 1, 1, false, 3, 1.f);
    TestTrue(TEXT("The ultimate's ordinary damage can kill its primary target"), Target->IsDead());
    TestEqual(TEXT("Its newly applied ultimate embers still trigger the promised detonation"), Runtime->GetDetonationCount(), 1);
    TestTrue(TEXT("The lethal ultimate's explosion damages adjacent living enemies"),
        FMath::IsNearlyEqual(Health(Near), Before - 3.f * Def->DamagePerStack, .01f));

    for (uint64 I = 1; I <= 3; ++I) { DirectHit(Build, Near, 10 + I, 10 + I); }
    DirectHit(Build, Near, 20, 20, true);
    TestEqual(TEXT("A valid heavy begins the next detonation"), Runtime->GetDetonationCount(), 2);
    TestEqual(TEXT("Residual stacks can meet the threshold without bypassing attack guards"), Runtime->GetEmberStacks(Near), 3);
    DirectHit(Build, Near, 20, 21, true);
    TestEqual(TEXT("A second flying-blade damage tick in the same attack cannot detonate again"), Runtime->GetDetonationCount(), 2);
    TestEqual(TEXT("A blocked repeated detonation does not consume the remaining setup"), Runtime->GetEmberStacks(Near), 3);
    DirectHit(Build, Near, 21, 22, true);
    TestEqual(TEXT("A genuinely new heavy attack may spend the residual setup"), Runtime->GetDetonationCount(), 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberRemainingUpgradeMechanicsTest,
    "Ascend.Roguelike.Ember.ExpandedStacksDurationRadiusAndSkillCycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberRemainingUpgradeMechanicsTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    // The nearest point of this capsule is 208cm from the blast centre:
    // outside the base 180cm radius, inside the upgraded 270cm radius.
    auto* ExpandedRange = Scope.SpawnEnemy(750.f);
    auto* OutsideRange = Scope.SpawnEnemy(950.f);
    for (AAscendCharacterBase* Actor : TArray<AAscendCharacterBase*>{Hero, Target, ExpandedRange, OutsideRange})
    {
        Actor->SetActorTickEnabled(false);
        Actor->GetCharacterMovement()->SetComponentTickEnabled(false);
    }
    auto* Def = EmberDefinition(Hero);
    AddParameterUpgrade(Def, TEXT("MaxStacksBonus"), 4.f);
    AddParameterUpgrade(Def, TEXT("DurationBonus"), 6.f);
    AddParameterUpgrade(Def, TEXT("FinisherStacks"), 2.f);
    AddParameterUpgrade(Def, TEXT("RadiusBonus"), .5f);
    AddParameterUpgrade(Def, TEXT("SeedBlast"), 1.f, true);
    AddParameterUpgrade(Def, TEXT("SkillCycle"), 1.f, true);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("The remaining-upgrade fixture starts"), Build->StartBuild(Def, 26))) { return false; }
    TestTrue(TEXT("All modifiers are acquired through valid single-claim rewards"), AcquireAll(Build));
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    TestEqual(TEXT("Deep-melt stacks extend the authored cap from five to nine"), Runtime->GetMaxStacks(), 9);
    DirectHit(Build, Target, 1, 1, false, 0, 1.f, true);
    TestEqual(TEXT("A finisher light hit applies its normal stack plus two extra stacks"), Runtime->GetEmberStacks(Target), 3);
    DirectHit(Build, Target, 2, 2);
    TestEqual(TEXT("The finisher modifier does not apply to an ordinary light"), Runtime->GetEmberStacks(Target), 4);
    Build->NotifySkillCommitted(2);
    DirectHit(Build, Target, 3, 3);
    TestEqual(TEXT("Skill-cycle strengthens the next light after a successful skill commit"), Runtime->GetEmberStacks(Target), 7);
    DirectHit(Build, Target, 4, 4);
    TestEqual(TEXT("The skill-cycle follow-up is consumed once"), Runtime->GetEmberStacks(Target), 8);
    DirectHit(Build, Target, 5, 5);
    DirectHit(Build, Target, 6, 6);
    TestEqual(TEXT("Acquired extra capacity still clamps stacks at the new cap"), Runtime->GetEmberStacks(Target), 9);
    const float HealthBeforeWaiting = Health(Target);
    const double StartedWaiting = Scope.World->GetTimeSeconds();
    for (int32 I = 0; I < 70; ++I)
    {
        Scope.World->Tick(LEVELTICK_All, .1f);
        Runtime->Tick(.1f);
    }
    TestTrue(TEXT("The duration check actually passes the base six-second expiry"),
        Scope.World->GetTimeSeconds() - StartedWaiting > Def->MarkDuration);
    TestEqual(TEXT("Long-lasting embers remain after the unmodified expiry time"), Runtime->GetEmberStacks(Target), 9);
    TestEqual(TEXT("Longer ember duration still does not introduce periodic damage"), Health(Target), HealthBeforeWaiting);

    const float ExpandedBefore = Health(ExpandedRange), OutsideBefore = Health(OutsideRange);
    DirectHit(Build, Target, 7, 7, true);
    TestTrue(TEXT("Expanded radius delivers real blast damage outside the unmodified radius"),
        FMath::IsNearlyEqual(Health(ExpandedRange), ExpandedBefore - 9.f * Def->DamagePerStack, .01f));
    TestEqual(TEXT("Radius expansion does not damage an enemy beyond the new boundary"), Health(OutsideRange), OutsideBefore);
    TestEqual(TEXT("Seed-blast fills a nearby survivor to the heavy-detonation threshold"), Runtime->GetEmberStacks(ExpandedRange), Def->DetonationStacks);
    TestEqual(TEXT("Seeding a newly marked neighbor does not automatically chain-explode it"), Runtime->GetDetonationCount(), 1);
    DirectHit(Build, ExpandedRange, 8, 8, true);
    TestEqual(TEXT("The seeded setup is cashed out by a subsequent real heavy hit"), Runtime->GetDetonationCount(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberEchoCannotTransferMarksTest,
    "Ascend.Roguelike.Ember.EchoKillCannotTriggerAnotherUpgrade",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberEchoCannotTransferMarksTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    auto* Near = Scope.SpawnEnemy(620.f);
    auto* OutsideBlast = Scope.SpawnEnemy(950.f);
    for (AAscendCharacterBase* Actor : TArray<AAscendCharacterBase*>{Hero, Target, Near, OutsideBlast})
    {
        Actor->SetActorTickEnabled(false);
        Actor->GetCharacterMovement()->SetComponentTickEnabled(false);
    }
    auto* Def = EmberDefinition(Hero);
    Def->MaxStacks = 3;
    Def->EchoDelay = .4f;
    AddParameterUpgrade(Def, TEXT("EchoBlast"), 1.f, true);
    AddParameterUpgrade(Def, TEXT("KillTransferTargets"), 1.f);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("An echo plus kill-transfer build starts"), Build->StartBuild(Def, 27))) { return false; }
    TestTrue(TEXT("Both mechanics are obtained through real offers"), AcquireAll(Build));
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    DirectHit(Build, Near, 1, 1);
    DirectHit(Build, Near, 2, 2);
    TestEqual(TEXT("The future echo victim has transferable embers before the blast"), Runtime->GetEmberStacks(Near), 2);
    Near->GetAbilitySystemComponent()->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 25.f);
    for (uint64 I = 1; I <= 3; ++I) { DirectHit(Build, Target, 10 + I, 10 + I); }
    DirectHit(Build, Target, 14, 14, true);
    TestEqual(TEXT("The first three-stack blast leaves the marked nearby enemy at one health"), Health(Near), 1.f);
    TestFalse(TEXT("The primary blast itself has not yet killed the nearby enemy"), Near->IsDead());
    TestEqual(TEXT("The first blast does not consume neighboring embers"), Runtime->GetEmberStacks(Near), 2);
    // Remove the primary victim from transfer range so a broken echo-kill callback
    // would unambiguously put marks on OutsideBlast, which remains inside 500cm.
    Target->SetActorLocation(FVector(-1000, 0, 300), false, nullptr, ETeleportType::TeleportPhysics);
    const float OutsideBefore = Health(OutsideBlast);
    Scope.World->Tick(LEVELTICK_All, .5f);
    Runtime->Tick(.5f);
    TestTrue(TEXT("The delayed secondary blast actually kills its one-health victim"), Near->IsDead());
    TestEqual(TEXT("The outer enemy is outside both damage blasts"), Health(OutsideBlast), OutsideBefore);
    TestEqual(TEXT("A delayed secondary kill cannot activate kill-transfer and seed another enemy"), Runtime->GetEmberStacks(OutsideBlast), 0);
    TestEqual(TEXT("A delayed secondary kill also cannot count as another detonation"), Runtime->GetDetonationCount(), 1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberSynchronousResetTest,
    "Ascend.Roguelike.Ember.DamageCallbackCanRetireBuildSafely",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEmberSynchronousResetTest::RunTest(const FString&)
{
    using namespace AscendBuildTests;
    FWorldScope Scope;
    auto* Hero = Scope.SpawnHero();
    auto* Target = Scope.SpawnEnemy(500.f);
    auto* Build = Component(Hero);
    if (!TestTrue(TEXT("Callback-reset fixture starts"),Build->StartBuild(EmberDefinition(Hero),29))) { return false; }
    auto* Runtime = CastChecked<UAscendEmberBuildRuntime>(Build->GetRuntime());
    DirectHit(Build,Target,1,1); DirectHit(Build,Target,2,2); DirectHit(Build,Target,3,3);
    bool bResetObserved = false;
    auto* ASC = Target->GetAbilitySystemComponent();
    const FDelegateHandle Handle = ASC->GetGameplayAttributeValueChangeDelegate(UAscendAttributeSet::GetHealthAttribute()).AddLambda(
        [Build,&bResetObserved](const FOnAttributeChangeData& Data)
        {
            if (Data.OldValue - Data.NewValue >= 20.f) { bResetObserved = true; Build->ResetBuild(); }
        });
    DirectHit(Build,Target,4,4,true);
    ASC->GetGameplayAttributeValueChangeDelegate(UAscendAttributeSet::GetHealthAttribute()).Remove(Handle);
    TestTrue(TEXT("The reset actually ran inside the secondary damage callback"),bResetObserved);
    TestNull(TEXT("A damage callback can synchronously retire this build"),Build->GetRuntime());
    TestEqual(TEXT("Shutdown removed persistent marks"),Runtime->GetEmberStacks(Target),0);
    Runtime->Tick(1.f);
    TestEqual(TEXT("Returning to a retired runtime cannot resume delayed effects"),Runtime->GetDetonationCount(),1);
    return true;
}
#endif
