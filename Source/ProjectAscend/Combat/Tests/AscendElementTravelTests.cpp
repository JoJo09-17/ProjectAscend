#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "Combat/Elements/AscendElementTravelSubsystem.h"

namespace
{
	struct FElementTravelTestWorld
	{
		UWorld* World;
		FElementTravelTestWorld()
		{
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			World = UWorld::CreateWorld(EWorldType::Game, false,
				MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("ElementTravelWorld")), GetTransientPackage());
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
		}
		~FElementTravelTestWorld()
		{
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendElementTravelSnapshotTest, "Ascend.Combat.Elements.Travel.Snapshot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendElementTravelSnapshotTest::RunTest(const FString&)
{
	// Do not Init/Shutdown a temporary GameInstance inside a running editor: the engine binds
	// and unbinds process-wide network delegates there. Test isolated storage objects here;
	// the actual registered subsystem and OpenLevel restoration are covered by PIE round trips.
	TStrongObjectPtr<UGameInstance> FirstSession(NewObject<UGameInstance>(GEngine));
	TStrongObjectPtr<UGameInstance> SecondSession(NewObject<UGameInstance>(GEngine));
	TStrongObjectPtr<UAscendElementTravelSubsystem> First(NewObject<UAscendElementTravelSubsystem>(FirstSession.Get()));
	TStrongObjectPtr<UAscendElementTravelSubsystem> Second(NewObject<UAscendElementTravelSubsystem>(SecondSession.Get()));
	EAscendElement RestoredElement = EAscendElement::None;
	TMap<EAscendElement, float> RestoredAffinities;
	TestFalse(TEXT("A new session has no travel snapshot"), First->GetState(RestoredElement, RestoredAffinities));
	TestFalse(TEXT("Another new session also has no snapshot"), Second->GetState(RestoredElement, RestoredAffinities));
	TestTrue(TEXT("The snapshot belongs to its own GameInstance"), First->GetGameInstance() == FirstSession.Get());

	TMap<EAscendElement, float> Learned;
	Learned.Add(EAscendElement::Wind, 35.f);
	Learned.Add(EAscendElement::Thunder, 13.f);
	Learned.Add(EAscendElement::Water, 44.f);
	Learned.Add(EAscendElement::Fire, 76.f);
	Learned.Add(EAscendElement::Earth, 0.f);
	First->SaveState(EAscendElement::Wind, Learned);
	TestTrue(TEXT("Selecting an element produces a readable travel snapshot"), First->GetState(RestoredElement, RestoredAffinities));
	TestEqual(TEXT("The selected element survives the snapshot"), RestoredElement, EAscendElement::Wind);
	TestEqual(TEXT("All five learned affinities survive, including zero"), RestoredAffinities.Num(), Learned.Num());
	for (const auto& Pair : Learned)
	{
		const float* Actual = RestoredAffinities.Find(Pair.Key);
		TestTrue(FString::Printf(TEXT("Affinity %d is preserved exactly"), static_cast<int32>(Pair.Key)),
			Actual && FMath::IsNearlyEqual(*Actual, Pair.Value));
	}

	Learned.Add(EAscendElement::Fire, 2.f);
	RestoredAffinities.Add(EAscendElement::Wind, 99.f);
	TestTrue(TEXT("A snapshot can be read more than once"), First->GetState(RestoredElement, RestoredAffinities));
	TestEqual(TEXT("Saving copies the input instead of sharing mutable state"), RestoredAffinities.FindRef(EAscendElement::Fire), 76.f);
	TestEqual(TEXT("Reading copies the output instead of exposing stored state"), RestoredAffinities.FindRef(EAscendElement::Wind), 35.f);
	TestFalse(TEXT("Saving one GameInstance cannot populate another"), Second->GetState(RestoredElement, RestoredAffinities));

	Learned.Add(EAscendElement::Fire, 76.f);
	First->SaveState(EAscendElement::None, Learned);
	TestTrue(TEXT("Explicit None remains a valid snapshot, not an absent snapshot"), First->GetState(RestoredElement, RestoredAffinities));
	TestEqual(TEXT("None replaces the previously selected Wind element"), RestoredElement, EAscendElement::None);
	TestEqual(TEXT("Clearing the selected element retains learned affinities"), RestoredAffinities.FindRef(EAscendElement::Fire), 76.f);
	TestEqual(TEXT("Clearing selection retains all learned elements"), RestoredAffinities.Num(), 5);

	TMap<EAscendElement, float> OtherLearned;
	OtherLearned.Add(EAscendElement::Earth, 60.f);
	Second->SaveState(EAscendElement::Earth, OtherLearned);
	TestTrue(TEXT("A different session can keep its independent selection"), Second->GetState(RestoredElement, RestoredAffinities));
	TestEqual(TEXT("The second session restores Earth"), RestoredElement, EAscendElement::Earth);
	TestEqual(TEXT("The second session restores its own affinities only"), RestoredAffinities.Num(), 1);
	First->GetState(RestoredElement, RestoredAffinities);
	TestEqual(TEXT("The second session cannot overwrite the first selection"), RestoredElement, EAscendElement::None);
	TestEqual(TEXT("The second session cannot overwrite the first affinities"), RestoredAffinities.FindRef(EAscendElement::Earth), 0.f);

	First->SaveState(EAscendElement::None, TMap<EAscendElement, float>());
	TestTrue(TEXT("An empty neutral snapshot remains readable"), First->GetState(RestoredElement, RestoredAffinities));
	TestEqual(TEXT("Replacing a snapshot does not merge stale affinities"), RestoredAffinities.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendElementTravelComponentGuardsTest, "Ascend.Combat.Elements.Travel.ComponentGuards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendElementTravelComponentGuardsTest::RunTest(const FString&)
{
	FElementTravelTestWorld Scope;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Hero = Scope.World->SpawnActor<AAscendPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("A player can be created for lifecycle checks"), Hero)) { return false; }
	TestFalse(TEXT("An uninitialized player cannot save a travel snapshot"), Hero->Elements->SaveForLevelTravel());
	Hero->SetPlayerState(Scope.World->SpawnActor<AAscendPlayerState>());
	auto Prepare = [](AAscendCharacterBase* Character)
	{
		auto* ASC = Character->GetAbilitySystemComponent();
		ASC->InitAbilityActorInfo(Character, Character);
		if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
		{
			ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Character));
		}
		Character->Elements->Profile = NewObject<UAscendElementProfile>(Character);
		Character->Elements->InitializeAbilitySystem(ASC);
		return ASC;
	};
	Hero->Elements->InitialElement = EAscendElement::Fire;
	auto* ASC = Prepare(Hero);
	TestEqual(TEXT("Without a session snapshot a player still starts neutral"), Hero->Elements->GetElement(), EAscendElement::None);
	TestEqual(TEXT("A fresh player has no learned Fire affinity"), Hero->Elements->GetAffinity(EAscendElement::Fire), 0.f);
	TestFalse(TEXT("An initialized player without a GameInstance cannot save"), Hero->Elements->SaveForLevelTravel());

	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetAttackSpeedAttribute(), 1.3f);
	TestTrue(TEXT("The player can select Wind after normal initialization"), Hero->Elements->SetElement(EAscendElement::Wind));
	TestTrue(TEXT("Learned Wind affinity can change"), Hero->Elements->SetAffinity(EAscendElement::Wind, 35.f));
	for (int32 Index = 0; Index < 3; ++Index) { Hero->Elements->InitializeAbilitySystem(ASC); }
	TestEqual(TEXT("Repeated initialization retains the active choice"), Hero->Elements->GetElement(), EAscendElement::Wind);
	TestTrue(TEXT("Repeated initialization applies Wind once, without stacking"), FMath::IsNearlyEqual(Hero->GetCombatAttackSpeed(), 1.755f, .001f));
	TestTrue(TEXT("Switching to Water remains possible"), Hero->Elements->SetElement(EAscendElement::Water));
	Hero->Elements->SetAffinity(EAscendElement::Water, 44.f);
	for (int32 Index = 0; Index < 3; ++Index) { Hero->Elements->InitializeAbilitySystem(ASC); }
	TestTrue(TEXT("Repeated initialization applies Water capacity once"), FMath::IsNearlyEqual(ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute()), 144.f, .001f));
	TestTrue(TEXT("Changing away from Wind removes its modifier"), FMath::IsNearlyEqual(Hero->GetCombatAttackSpeed(), 1.3f, .001f));

	auto* Enemy = Scope.World->SpawnActor<AAscendEnemyCharacter>(FVector(1000, 0, 0), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("An enemy can be created for ownership checks"), Enemy)) { return false; }
	Enemy->Elements->InitialElement = EAscendElement::Earth;
	Prepare(Enemy);
	TestEqual(TEXT("Enemy authored element initialization is unchanged"), Enemy->Elements->GetElement(), EAscendElement::Earth);
	TestFalse(TEXT("An enemy does not save player travel state"), Enemy->Elements->SaveForLevelTravel());
	// This fixture deliberately has no registered GameInstance. Enemy exclusion in a world
	// with a saved player snapshot, actual restoration, and presentation are PIE checks.
	return true;
}
#endif
