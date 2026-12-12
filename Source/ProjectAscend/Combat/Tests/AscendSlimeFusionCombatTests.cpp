#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/Slime/AscendSlimeProfile.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Energy/AscendEnergyComponent.h"
#include "Energy/AscendEnergyOrb.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Spawning/AscendMonsterSpawner.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeFusionCombatTest, "Ascend.Combat.Enemy.Slime.Fusion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeFusionCombatTest::RunTest(const FString&)
{
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeFusionWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage(), true, ERHIFeatureLevel::Num, &Init);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const auto SpawnSlime = [&](const FVector& Position)
	{
		auto* Slime = World->SpawnActor<AAscendSlimeCharacter>(Position, FRotator::ZeroRotator, Spawn);
		Slime->DispatchBeginPlay();
		Slime->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		return Slime;
	};
	const auto Health = [](AAscendSlimeCharacter* Slime)
	{
		return Slime->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
	};
	const auto MaxHealth = [](AAscendSlimeCharacter* Slime)
	{
		return Slime->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute());
	};
	const auto OrbCount = [&]()
	{
		int32 Count = 0;
		for (TActorIterator<AAscendEnergyOrb> It(World); It; ++It) { ++Count; }
		return Count;
	};
	const auto OrderPair = [](AAscendSlimeCharacter*& A, AAscendSlimeCharacter*& B)
	{
		if (A->GetUniqueID() > B->GetUniqueID()) { Swap(A, B); }
	};

	auto* Survivor = SpawnSlime(FVector(5000, 5000, 500));
	auto* Donor = SpawnSlime(FVector(5100, 5000, 500));
	OrderPair(Survivor, Donor);
	const FVector Origin = Survivor->GetActorLocation();
	Donor->SetActorLocation(Origin + FVector(100, 0, 0), false);
	Donor->SlimeSimulation->ResetSimulationToInitial();
	auto* Settings = NewObject<UAscendSlimeProfile>(Survivor);
	Survivor->EnemyProfile = Settings;
	Survivor->GetAbilitySystemComponent()->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 30.f);
	Donor->GetAbilitySystemComponent()->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 120.f);
	Donor->GetAbilitySystemComponent()->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 55.f);
	const int32 InitialParticles = Survivor->SlimeSimulation->GetSimulationParticleCount();
	const int32 DonorParticles = Donor->SlimeSimulation->GetSimulationParticleCount();
	TestTrue(TEXT("Both fusion participants contain real particles"), InitialParticles > 0 && DonorParticles > 0);
	TestFalse(TEXT("A slime cannot absorb itself"), Survivor->TryFuseWith(Survivor));
	Settings->bEnableFusion = false;
	TestFalse(TEXT("Either profile can disable automatic/manual fusion"), Donor->TryFuseWith(Survivor));
	Settings->bEnableFusion = true;
	Donor->SetActorLocation(Origin + FVector(100.1, 0, 0), false);
	TestFalse(TEXT("More than 100 cm between centers does not fuse"), Survivor->TryFuseWith(Donor));
	Donor->SetActorLocation(Origin + FVector(80, 0, 61), false);
	TestFalse(TEXT("Fusion uses full 3D distance, not horizontal distance"), Survivor->TryFuseWith(Donor));
	Donor->SetActorLocation(Origin + FVector(100, 0, 0), false);

	auto* Wall = World->SpawnActor<AActor>();
	auto* WallBox = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(WallBox);
	WallBox->SetBoxExtent(FVector(5, 100, 100));
	WallBox->SetCollisionProfileName(TEXT("BlockAll"));
	WallBox->RegisterComponent();
	Wall->SetActorLocation(Origin + FVector(50, 0, 0));
	TestFalse(TEXT("A wall between close slime centers prevents fusion"), Donor->TryFuseWith(Survivor));
	Wall->Destroy();
	Survivor->SlimeSimulation->MaxFusionParticles = InitialParticles + DonorParticles - 1;
	TestFalse(TEXT("Simulation budget rejection does not consume an enemy"), Survivor->TryFuseWith(Donor));
	TestEqual(TEXT("Rejected fusion preserves wounded health"), Health(Survivor), 30.f);
	TestTrue(TEXT("Rejected donor remains alive and simulated"), IsValid(Donor) && Donor->SlimeSimulation->IsActive());
	Survivor->SlimeSimulation->MaxFusionParticles = 0;

	TestTrue(TEXT("Survivor can have a pending attack before fusion"), Survivor->StartSlimeAttack(Donor));
	TestTrue(TEXT("Donor can have a pending attack before fusion"), Donor->StartSlimeAttack(Survivor));
	Donor->Energy->bDropsEnergyOnDeath = true;
	const int32 BeforeOrbs = OrbCount();
	// Tick the higher-ID participant first: broadphase scanning still chooses the
	// same survivor, and the exact 100 cm boundary is inclusive.
	Donor->NextFusionScanAt = 0.;
	Donor->Tick(0.f);
	TestTrue(TEXT("Automatic scan absorbs the neighbour at exactly 100 cm"), Donor->IsActorBeingDestroyed());
	TestFalse(TEXT("Absorption never enters enemy death"), Donor->IsDead());
	TestTrue(TEXT("Stable lower-ID survivor remains alive"), IsValid(Survivor) && !Survivor->IsDead());
	TestEqual(TEXT("Wounded current health is conserved without healing"), Health(Survivor), 85.f);
	TestEqual(TEXT("Different maximum health values add together"), MaxHealth(Survivor), 200.f);
	TestEqual(TEXT("All particles transfer to the surviving enemy"), Survivor->SlimeSimulation->GetSimulationParticleCount(), InitialParticles + DonorParticles);
	TestEqual(TEXT("Absorption awards no death energy"), OrbCount(), BeforeOrbs);
	TestFalse(TEXT("Both pending attacks are cancelled"), Survivor->IsSlimeAttacking() || Donor->IsSlimeAttacking());
	TestFalse(TEXT("Both attack movement locks are released"), Survivor->MeleeCombat->IsAttackMovementLocked() || Donor->MeleeCombat->IsAttackMovementLocked());
	TestFalse(TEXT("An absorbed donor cannot be counted twice"), Survivor->TryFuseWith(Donor));
	TestEqual(TEXT("Movement capsule keeps its established hop dimensions"), Survivor->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 44.f);
	TestTrue(TEXT("Merged hurtbox grows by the linear volume ratio"),
		FMath::IsNearlyEqual(Survivor->SlimeHurtbox->GetUnscaledCapsuleRadius(), Settings->HurtboxRadius * FMath::Pow(2.f, 1.f / 3.f), .01f));
	World->Tick(LEVELTICK_TimeOnly, .4f);
	Survivor->UpdateSlimeAttack();
	TestEqual(TEXT("Cancelled pre-fusion windups cannot damage the survivor later"), Health(Survivor), 85.f);

	auto* Third = SpawnSlime(Survivor->GetActorLocation() + FVector(0, 80, 0));
	auto* ChainSurvivor = Survivor;
	auto* ChainDonor = Third;
	OrderPair(ChainSurvivor, ChainDonor);
	ChainDonor->NextHopAt = 0.;
	ChainDonor->UpdateSlimeHop(ChainSurvivor);
	TestTrue(TEXT("A participant may have a queued hop anticipation"), ChainDonor->IsSlimeHopWindingUp());
	const FVector FlightVelocity(70, 0, 180);
	ChainSurvivor->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	ChainSurvivor->GetCharacterMovement()->Velocity = FlightVelocity;
	ChainSurvivor->bHopInFlight = true;
	TestTrue(TEXT("Either participant can request a three-slime chain fusion"), ChainDonor->TryFuseWith(ChainSurvivor));
	TestEqual(TEXT("Three slimes preserve current health exactly once"), Health(ChainSurvivor), 165.f);
	TestEqual(TEXT("Three slimes preserve maximum health exactly once"), MaxHealth(ChainSurvivor), 280.f);
	TestEqual(TEXT("Three slimes retain all their particles"), ChainSurvivor->SlimeSimulation->GetSimulationParticleCount(), InitialParticles * 3);
	TestFalse(TEXT("Fusion clears pending hop anticipation"), ChainDonor->IsSlimeHopWindingUp() || ChainSurvivor->IsSlimeHopWindingUp());
	TestTrue(TEXT("An already airborne hop retains its normal landing identity"), ChainSurvivor->IsSlimeHopAirborne());
	TestTrue(TEXT("Fusion preserves an existing airborne arc"), ChainSurvivor->GetVelocity().Equals(FlightVelocity, .001));
	TestFalse(TEXT("The chain donor cannot be fused again in the same frame"), ChainSurvivor->TryFuseWith(ChainDonor));
	UAbilitySystemComponent* FusedASC = ChainSurvivor->GetAbilitySystemComponent();
	FGameplayEffectContextHandle DamageContext = FusedASC->MakeEffectContext();
	DamageContext.AddInstigator(ChainSurvivor, ChainSurvivor);
	auto DamageSpec = FusedASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, DamageContext);
	DamageSpec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, 5.f);
	FusedASC->ApplyGameplayEffectSpecToSelf(*DamageSpec.Data);
	TestEqual(TEXT("Fused slime still receives ordinary GAS damage"), Health(ChainSurvivor), 160.f);
	TestTrue(TEXT("Fused slime retains its soft-body hit reaction"), ChainSurvivor->IsHitReacting() && ChainSurvivor->SlimeSimulation->IsActive());
	auto* Corpse = SpawnSlime(ChainSurvivor->GetActorLocation() + FVector(0, -80, 0));
	Corpse->Die();
	TestFalse(TEXT("A corpse still showing its fatal impact cannot fuse"), ChainSurvivor->TryFuseWith(Corpse));
	ChainSurvivor->Destroy(); Corpse->Destroy();

	// The existing encounter API filters destroyed donors without a fake death.
	auto* Floor = World->SpawnActor<AActor>();
	auto* FloorBox = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(FloorBox);
	FloorBox->SetBoxExtent(FVector(1000, 1000, 20));
	FloorBox->SetCollisionProfileName(TEXT("BlockAll"));
	FloorBox->RegisterComponent();
	Floor->SetActorLocation(FVector(10000, 10000, 0));
	auto* Spawner = World->SpawnActor<AAscendMonsterSpawner>(FVector(10000, 10000, 100), FRotator::ZeroRotator, Spawn);
	FAscendMonsterSpawnEntry FirstEntry;
	FirstEntry.MonsterClass = AAscendSlimeCharacter::StaticClass(); FirstEntry.SpawnRadius = 0.f; FirstEntry.MinimumSpacing = 0.f;
	FAscendMonsterSpawnEntry SecondEntry = FirstEntry;
	SecondEntry.LocalOffset = FVector(80, 0, 0);
	Spawner->ConfigureEncounter({FirstEntry, SecondEntry}, 1, false);
	Spawner->SpawnConfiguredMonsters();
	TArray<AAscendSlimeCharacter*> EncounterSlimes;
	for (TActorIterator<AAscendSlimeCharacter> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("SpawnedByLevelSpawner"))) { EncounterSlimes.Add(*It); }
	}
	TestEqual(TEXT("Encounter starts with two living slime enemies"), Spawner->GetAliveMonsterCount(), 2);
	if (EncounterSlimes.Num() == 2)
	{
		auto* A = EncounterSlimes[0];
		auto* B = EncounterSlimes[1];
		A->DispatchBeginPlay(); B->DispatchBeginPlay();
		OrderPair(A, B);
		TestTrue(TEXT("Existing spawner enemies can fuse"), B->TryFuseWith(A));
		TestEqual(TEXT("Two full-health slimes become 160 current health"), Health(A), 160.f);
		TestEqual(TEXT("Two full-health slimes become 160 maximum health"), MaxHealth(A), 160.f);
		TestEqual(TEXT("Encounter automatically excludes the destroyed donor"), Spawner->GetAliveMonsterCount(), 1);
		TestFalse(TEXT("Spawner fusion does not fake a donor death"), B->IsDead());
		A->Die();
		TestEqual(TEXT("Killing the final fused enemy completes encounter accounting"), Spawner->GetAliveMonsterCount(), 0);
	}
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
