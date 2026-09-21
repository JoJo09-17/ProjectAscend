#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Energy/AscendEnergyComponent.h"
#include "Energy/AscendEnergyOrb.h"
#include "Energy/AscendEnergyProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Player/AscendPlayerController.h"

namespace
{
	const TCHAR* EnergyProfilePath = TEXT("/Game/Combat/Energy/DA_EnergyDrop.DA_EnergyDrop");

	UWorld* CreateEnergyWorld(const TCHAR* Label, FWorldContext*& OutContext)
	{
		const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), FName(Label), EUniqueObjectNameOptions::GloballyUnique);
		OutContext = &GEngine->CreateNewWorldContext(EWorldType::Game);
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
		OutContext->SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		return World;
	}

	void DestroyEnergyWorld(UWorld* World, FWorldContext* Context)
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		Context->SetCurrentWorld(nullptr);
	}

	int32 CountOrbs(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AAscendEnergyOrb> It(World); It; ++It) { ++Count; }
		return Count;
	}

	AAscendEnemyCharacter* SpawnEnergyHolder(UWorld* World, const FVector& Location)
	{
		AAscendEnemyCharacter* Holder = World->SpawnActor<AAscendEnemyCharacter>(Location, FRotator::ZeroRotator);
		UAbilitySystemComponent* ASC = Holder->GetAbilitySystemComponent();
		ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Holder));
		Holder->DispatchBeginPlay();
		ASC->InitAbilityActorInfo(Holder, Holder);
		Holder->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		return Holder;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnergyDefaultsTest, "Ascend.Energy.Defaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEnergyDefaultsTest::RunTest(const FString&)
{
	// Mana is the elemental energy gauge behind the blue HUD bar: it has to start empty, otherwise
	// the first skill is free and the kill-absorb loop has nothing to fill.
	const UAscendAttributeSet* Defaults = GetDefault<UAscendAttributeSet>();
	TestEqual(TEXT("The energy gauge starts empty"), Defaults->GetMana(), 0.f);
	TestEqual(TEXT("The energy gauge keeps its authored maximum"), Defaults->GetMaxMana(), 100.f);

	const UAscendEnergyProfile* Profile = LoadObject<UAscendEnergyProfile>(nullptr, EnergyProfilePath);
	TestNotNull(TEXT("The energy profile asset exists"), Profile);
	if (Profile)
	{
		TestTrue(TEXT("A kill drops at least one orb"), Profile->OrbsPerKill >= 1);
		TestTrue(TEXT("An orb carries energy"), Profile->EnergyPerOrb > 0.f);
		TestTrue(TEXT("The absorb reaches further than the drop scatter"), Profile->AbsorbRadius > Profile->DropScatterRadius);
		TestTrue(TEXT("An orb counts as absorbed well inside the radius"), Profile->AbsorbArriveDistance < Profile->AbsorbRadius);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnergyDropTest, "Ascend.Energy.Drop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEnergyDropTest::RunTest(const FString&)
{
	UAscendEnergyProfile* Profile = LoadObject<UAscendEnergyProfile>(nullptr, EnergyProfilePath);
	TestNotNull(TEXT("The energy profile asset exists"), Profile);
	if (!Profile) { return false; }
	Profile = DuplicateObject<UAscendEnergyProfile>(Profile, GetTransientPackage());
	Profile->OrbsPerKill = 6;

	FWorldContext* Context = nullptr;
	UWorld* World = CreateEnergyWorld(TEXT("EnergyDropWorld"), Context);
	AAscendEnemyCharacter* Enemy = SpawnEnergyHolder(World, FVector::ZeroVector);
	Enemy->Energy->EnergyProfile = Profile;
	TestFalse(TEXT("An enemy does not drop energy until the component says so"), Enemy->Energy->bDropsEnergyOnDeath);
	TestEqual(TEXT("A disarmed dropper spawns nothing"), Enemy->Energy->DropEnergy(), 0);
	TestEqual(TEXT("Nothing was spawned"), CountOrbs(World), 0);

	Enemy->Energy->bDropsEnergyOnDeath = true;
	Profile->OrbsPerKill = 0;
	TestEqual(TEXT("Zero particles disables the drop"), Enemy->Energy->DropEnergy(), 0);
	Profile->OrbsPerKill = -1;
	TestEqual(TEXT("Negative particle counts disable the drop"), Enemy->Energy->DropEnergy(), 0);
	TestEqual(TEXT("Disabled counts create no actors"), CountOrbs(World), 0);
	Profile->OrbsPerKill = 6;
	Enemy->Die();
	TestEqual(TEXT("Six orb particles use exactly one pickup actor"), CountOrbs(World), 1);
	for (TActorIterator<AAscendEnergyOrb> It(World); It; ++It)
	{
		TestEqual(TEXT("The pickup preserves the whole kill's energy"), It->GetEnergy(), Profile->OrbsPerKill * Profile->EnergyPerOrb);
		UNiagaraComponent* FX = It->FindComponentByClass<UNiagaraComponent>();
		TestNotNull(TEXT("The pickup has a Niagara component"), FX);
		if (FX && TestNotNull(TEXT("The pickup has its configured system"), FX->GetAsset()))
		{
			const FName ParameterName(TEXT("User.spawncount"));
			bool bValid = false;
			const bool bFloat = FX->GetAsset()->GetExposedParameters().IndexOf(FNiagaraVariable(
				FNiagaraTypeDefinition::GetFloatDef(), ParameterName)) != INDEX_NONE;
			TestTrue(TEXT("The effect exposes a numeric spawncount parameter"), bFloat ||
				FX->GetAsset()->GetExposedParameters().IndexOf(FNiagaraVariable(
					FNiagaraTypeDefinition::GetIntDef(), ParameterName)) != INDEX_NONE);
			const float Count = bFloat ? FX->GetVariableFloat(ParameterName, bValid)
				: static_cast<float>(FX->GetVariableInt(ParameterName, bValid));
			TestTrue(TEXT("The spawncount override is readable"), bValid);
			TestEqual(TEXT("Niagara receives the DA's six particles"), Count, 6.f);
		}
		TestTrue(TEXT("A dropped orb lands near the corpse"),
			FVector::Dist2D(It->GetActorLocation(), Enemy->GetActorLocation()) <= Profile->DropScatterRadius + 1.f);
	}
	// Dying twice must not duplicate the drop.
	const int32 AfterFirstDeath = CountOrbs(World);
	Enemy->Die();
	TestEqual(TEXT("A second death does not drop again"), CountOrbs(World), AfterFirstDeath);

	DestroyEnergyWorld(World, Context);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnergyAbsorbTest, "Ascend.Energy.Absorb",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendEnergyAbsorbTest::RunTest(const FString&)
{
	UAscendEnergyProfile* Profile = LoadObject<UAscendEnergyProfile>(nullptr, EnergyProfilePath);
	TestNotNull(TEXT("The energy profile asset exists"), Profile);
	if (!Profile) { return false; }

	FWorldContext* Context = nullptr;
	UWorld* World = CreateEnergyWorld(TEXT("EnergyAbsorbWorld"), Context);
	AAscendEnemyCharacter* Absorber = SpawnEnergyHolder(World, FVector::ZeroVector);
	Absorber->Energy->EnergyProfile = Profile;
	Absorber->Energy->bCanAbsorbEnergy = true;
	UAbilitySystemComponent* ASC = Absorber->GetAbilitySystemComponent();
	const FGameplayAttribute ManaAttribute = UAscendAttributeSet::GetManaAttribute();
	TestEqual(TEXT("The absorber starts with an empty gauge"), ASC->GetNumericAttribute(ManaAttribute), 0.f);

	auto SpawnOrbAt = [&](const FVector& Location)
	{
		AAscendEnergyOrb* Orb = World->SpawnActor<AAscendEnergyOrb>(Location, FRotator::ZeroRotator);
		Orb->InitializeOrb(Profile->EnergyPerOrb, Profile);
		return Orb;
	};
	AAscendEnergyOrb* NearOrb = SpawnOrbAt(FVector(Profile->AbsorbRadius * .5f, 0.f, 0.f));
	// One pickup now bundles a kill's particles; absorption must pay the whole amount only once.
	const float BundledEnergy = 60.f;
	NearOrb->InitializeOrb(BundledEnergy, Profile);
	AAscendEnergyOrb* FarOrb = SpawnOrbAt(FVector(Profile->AbsorbRadius * 2.f, 0.f, 0.f));

	TestFalse(TEXT("Nothing is pulled while the input is released"), Absorber->Energy->IsAbsorbing());
	Absorber->Energy->TickComponent(.1f, LEVELTICK_TimeOnly, nullptr);
	TestEqual(TEXT("A released input leaves the gauge alone"), ASC->GetNumericAttribute(ManaAttribute), 0.f);

	Absorber->Energy->SetAbsorbing(true);
	TestTrue(TEXT("Holding the input starts the absorb"), Absorber->Energy->IsAbsorbing());
	const FVector FarOrbStart = FarOrb->GetActorLocation();
	// Pull speed is cm/s, so this covers the 800 cm radius in well under the loop below.
	for (int32 Step = 0; Step < 12; ++Step) { Absorber->Energy->TickComponent(.1f, LEVELTICK_TimeOnly, nullptr); }

	// A consumed orb keeps its effect tail alive for a moment, so "consumed" is the state that
	// matters here, not "destroyed": the component must not pay it out twice.
	TestTrue(TEXT("An absorbed orb is consumed"), !IsValid(NearOrb) || NearOrb->IsConsumed());
	TestEqual(TEXT("The bundled pickup grants all its energy once"), ASC->GetNumericAttribute(ManaAttribute), BundledEnergy);
	TestEqual(TEXT("One orb was counted as absorbed"), Absorber->Energy->GetAbsorbedOrbCount(), 1);
	TestTrue(TEXT("An orb outside the radius is untouched"),
		IsValid(FarOrb) && FarOrb->GetActorLocation().Equals(FarOrbStart, 1.f));

	// The gauge stops at its maximum even when more orbs arrive: the attribute set clamps Mana.
	const float MaxMana = ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute());
	TestTrue(TEXT("The gauge has a maximum to clamp to"), MaxMana > 0.f);
	ASC->SetNumericAttributeBase(ManaAttribute, MaxMana - Profile->EnergyPerOrb * .5f);
	SpawnOrbAt(FVector(Profile->AbsorbRadius * .25f, 0.f, 0.f));
	for (int32 Step = 0; Step < 12; ++Step) { Absorber->Energy->TickComponent(.1f, LEVELTICK_TimeOnly, nullptr); }
	TestEqual(TEXT("The gauge stops at its maximum"), ASC->GetNumericAttribute(ManaAttribute), MaxMana);

	Absorber->Energy->SetAbsorbing(false);
	TestFalse(TEXT("Releasing the input stops the absorb"), Absorber->Energy->IsAbsorbing());

	// Regression: a player keeps its ability system on the PlayerState, so granting has to go through
	// the interface instead of looking for a component on the pawn. Missing that ate the orb and
	// granted nothing, which the component-level assertions above could not see (found in PIE).
	AAscendPlayerController* PlayerController = World->SpawnActor<AAscendPlayerController>();
	AAscendPlayerState* PlayerState = World->SpawnActor<AAscendPlayerState>();
	PlayerController->SetPlayerState(PlayerState);
	AAscendEnemyCharacter* PlayerAvatar = SpawnEnergyHolder(World, FVector(4000.f, 0.f, 0.f));
	PlayerController->Possess(PlayerAvatar);
	UAscendAbilitySystemComponent* PlayerASC = Cast<UAscendAbilitySystemComponent>(PlayerAvatar->GetAbilitySystemComponent());
	TestNotNull(TEXT("A possessed avatar resolves the PlayerState ability system"), PlayerASC);
	if (PlayerASC)
	{
		PlayerASC->GetOrCreateSpawnedAttributeSet(UAscendAttributeSet::StaticClass());
		PlayerAvatar->Energy->EnergyProfile = Profile;
		PlayerAvatar->Energy->bCanAbsorbEnergy = true;
		SpawnOrbAt(PlayerAvatar->GetActorLocation() + FVector(200.f, 0.f, 0.f));
		PlayerAvatar->Energy->SetAbsorbing(true);
		for (int32 Step = 0; Step < 12; ++Step) { PlayerAvatar->Energy->TickComponent(.1f, LEVELTICK_TimeOnly, nullptr); }
		TestEqual(TEXT("A PlayerState-held gauge still receives the energy"),
			PlayerASC->GetNumericAttribute(ManaAttribute), Profile->EnergyPerOrb);
		PlayerAvatar->Energy->SetAbsorbing(false);
	}

	DestroyEnergyWorld(World, Context);
	return true;
}
#endif
