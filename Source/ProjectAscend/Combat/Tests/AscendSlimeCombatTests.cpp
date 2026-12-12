#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "AI/AscendEnemyAIController.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/Slime/AscendSlimeProfile.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Spawning/AscendMonsterSpawner.h"
#include "CoreGlobals.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeCombatTest, "Ascend.Combat.Enemy.Slime.CombatLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeCombatTest::RunTest(const FString&)
{
	TGuardValue<uint64> RestoreFrameCounter(GFrameCounter, GFrameCounter);
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeCombatWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage(), true, ERHIFeatureLevel::Num, &Init);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Slime = World->SpawnActor<AAscendSlimeCharacter>(FVector(0, 0, 200), FRotator::ZeroRotator, Spawn);
	auto* Target = World->SpawnActor<AAscendSlimeCharacter>(FVector(120, 0, 200), FRotator::ZeroRotator, Spawn);
	Slime->DispatchBeginPlay(); Target->DispatchBeginPlay();
	// This stationary TimeOnly fixture has no floor simulation. Explicitly model
	// grounded actors now that slime attacks require a landing before they start.
	Slime->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Target->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	UAbilitySystemComponent* ASC = Slime->GetAbilitySystemComponent();
	UAbilitySystemComponent* TargetASC = Target->GetAbilitySystemComponent();
	const auto Health = [](UAbilitySystemComponent* Component) { return Component->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()); };
	const auto Advance = [&](float Seconds)
	{
		// Stay below the world's frame delta clamp, even for cooldown-length advances.
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, .05f);
			// TimeOnly deliberately keeps fixture actors stationary, but UWorld
			// skips its timer manager in that mode. Emulate distinct engine frames
			// so the manager's once-per-GFrameCounter guard does not discard ticks.
			++GFrameCounter;
			World->Tick(LEVELTICK_TimeOnly, Step);
			Slime->CrowdControl->TickComponent(Step, LEVELTICK_TimeOnly, nullptr);
			Slime->UpdateSlimeAttack();
			World->GetTimerManager().Tick(Step);
			Seconds -= Step;
		}
	};
	const auto Damage = [&](float Amount)
	{
		FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
		EffectContext.AddInstigator(Target, Target);
		auto Spec = ASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, EffectContext);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Amount);
		ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	};
	TestTrue(TEXT("Slime uses the shared perception controller"), Slime->GetController() && Slime->GetController()->IsA<AAscendEnemyAIController>());
	TestTrue(TEXT("Native enemy is recognized as slime"), Slime->ActorHasTag(TEXT("slime")));
	TestNull(TEXT("Slime needs no skeletal mesh"), Slime->GetMesh()->GetSkeletalMeshAsset());
	TestNull(TEXT("Slime needs no melee animation profile"), Slime->MeleeCombat->Profile.Get());
	TestEqual(TEXT("Spawn initializes profile health"), Health(ASC), Slime->GetSlimeProfile()->MaxHealth);
	TestEqual(TEXT("Movement capsule remains compact"), Slime->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 44.f);
	TestEqual(TEXT("Combat hurtbox cannot block movement"), Slime->SlimeHurtbox->GetCollisionResponseToChannel(ECC_Pawn), ECR_Overlap);
	TestFalse(TEXT("Combat hurtbox emits no overlap events"), Slime->SlimeHurtbox->GetGenerateOverlapEvents());
	const float SwordHeight = Slime->GetActorLocation().Z - Slime->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 110.f;
	const auto SweepHorizontalSlash = [&](float Height, float YOffset = 0.f)
	{
		TArray<FHitResult> Hits;
		UAscendMeleeCombatComponent::SweepBlade(World,
			FTransform(FQuat::Identity, FVector(0, YOffset - 120, Height)),
			FTransform(FQuat::Identity, FVector(0, YOffset + 120, Height)),
			FVector(80, 5, 5), Target, Hits);
		return Hits.ContainsByPredicate([Slime](const FHitResult& Hit) { return Hit.GetActor() == Slime; });
	};
	TestTrue(TEXT("Real waist-high blade sweep hits the low slime"), SweepHorizontalSlash(SwordHeight));
	TestFalse(TEXT("Hurtbox does not extend an out-of-range slash"), SweepHorizontalSlash(SwordHeight, 400.f));
	TestFalse(TEXT("A slash above the entire hurtbox still misses"), SweepHorizontalSlash(SwordHeight + 150.f));
	Damage(5.f);
	const float DamagedHealth = Health(ASC);
	Slime->InitializeGAS();
	TestEqual(TEXT("Reinitialization never heals the slime"), Health(ASC), DamagedHealth);
	TestTrue(TEXT("GAS damage starts soft-body hit reaction without a montage"), Slime->IsHitReacting());
	TestTrue(TEXT("Hit reaction blocks movement through crowd control"), Slime->IsStaggered());
	TestFalse(TEXT("Cannot attack while reacting"), Slime->StartSlimeAttack(Target));
	Advance(.3f);

	const float InitialTargetHealth = Health(TargetASC);
	TestTrue(TEXT("Slime starts an attack without animations"), Slime->StartSlimeAttack(Target));
	TestTrue(TEXT("Attack windup locks movement"), Slime->MeleeCombat->IsAttackMovementLocked());
	Advance(.1f);
	TestEqual(TEXT("Windup cannot damage early"), Health(TargetASC), InitialTargetHealth);
	Advance(.3f);
	TestEqual(TEXT("The attack applies GAS damage once"), Health(TargetASC), InitialTargetHealth - Slime->GetSlimeProfile()->AttackDamage);
	const float AfterHit = Health(TargetASC);
	Slime->UpdateSlimeAttack(); Slime->UpdateSlimeAttack();
	TestEqual(TEXT("Repeated updates cannot repeat a hit"), Health(TargetASC), AfterHit);
	Advance(.5f);
	TestFalse(TEXT("Recovery completes attack"), Slime->IsSlimeAttacking());
	TestFalse(TEXT("Recovery releases movement"), Slime->MeleeCombat->IsAttackMovementLocked());
	TestFalse(TEXT("Cooldown prevents immediately repeating an attack"), Slime->StartSlimeAttack(Target));
	Advance(1.f);

	TestTrue(TEXT("Next attack can start after cooldown"), Slime->StartSlimeAttack(Target));
	Damage(1.f);
	TestFalse(TEXT("Nonlethal GAS damage cancels windup immediately"), Slime->IsSlimeAttacking());
	TestFalse(TEXT("Cancellation clears the attack movement lock"), Slime->MeleeCombat->IsAttackMovementLocked());
	Advance(2.f);
	TestEqual(TEXT("Cancelled windup cannot damage later"), Health(TargetASC), AfterHit);
	TestTrue(TEXT("Attack restarts after hit recovery"), Slime->StartSlimeAttack(Target));
	Slime->CrowdControl->ApplyStagger(.5f, FVector::ZeroVector);
	TestFalse(TEXT("Stagger immediately cancels the pending hit"), Slime->IsSlimeAttacking());
	TestFalse(TEXT("Stagger blocks a new attack"), Slime->StartSlimeAttack(Target));
	Advance(2.f);
	TestEqual(TEXT("Staggered attack leaves no delayed damage"), Health(TargetASC), AfterHit);

	TestTrue(TEXT("An attack can start before the player leaves its volume"), Slime->StartSlimeAttack(Target));
	Target->SetActorLocation(FVector(700, 0, 200), false);
	// TimeOnly does not advance particles. This fixture teleports the whole
	// target; leaving its real body behind would correctly leave hittable flesh.
	Target->SlimeSimulation->ResetSimulationToInitial();
	TestTrue(TEXT("Escaping target's actual soft body has left the attack volume"),
		Target->SlimeSimulation->GetControlledCenterWorld().X > 600.f);
	Advance(.4f);
	TestEqual(TEXT("A target escaping during windup is not hit"), Health(TargetASC), AfterHit);
	Advance(2.f);
	Target->SetActorLocation(FVector(120, 0, 200), false);
	Target->SlimeSimulation->ResetSimulationToInitial();
	Slime->NextHopAt = 0.;
	Slime->UpdateSlimeHop(Target);
	TestTrue(TEXT("Pursuit begins with a grounded windup"), Slime->IsSlimeHopWindingUp());
	Slime->SlimeSimulation->BuildControllers();
	TestFalse(TEXT("Hop anticipation does not use the spreading puddle state"), Slime->SlimeSimulation->bSpread);
	TestTrue(TEXT("Hop anticipation keeps compact body cohesion"), Slime->SlimeSimulation->Sim.Controllers.ContainsByPredicate(
		[](const auto& Controller) { return Controller.bIsPlayer && !Controller.bPuddle && Controller.Concentration > 20.f; }));
	TestFalse(TEXT("Windup does not launch early"), Slime->IsSlimeHopAirborne());
	Slime->InterruptCombatForStagger();
	TestFalse(TEXT("Stagger cancels a pending hop"), Slime->IsSlimeHopWindingUp());
	Slime->UpdateSlimeHop(Target);
	Slime->HopLaunchAt = 0.;
	Slime->UpdateSlimeHop(Target);
	TestTrue(TEXT("Windup expiry queues a hop"), Slime->IsSlimeHopAirborne());
	TestFalse(TEXT("Cannot attack in a pending hop"), Slime->StartSlimeAttack(Target));
	Slime->CancelSlimeHop();
	TestFalse(TEXT("Cancellation clears an unconsumed launch"), Slime->IsSlimeHopAirborne());
	Slime->bHopInFlight = true;
	Slime->LastVelocity = FVector(0, 0, -Slime->GetSlimeProfile()->HopVerticalSpeed);
	Slime->SlimeSimulation->LandingSettleRemaining = 0.f;
	Slime->Landed(FHitResult());
	TestEqual(TEXT("Normal hop landing does not trigger the prolonged fall splat"), Slime->SlimeSimulation->LandingSettleRemaining, 0.f);
	Slime->LastVelocity = FVector(0, 0, -700.f);
	Slime->Landed(FHitResult());
	TestTrue(TEXT("Heavy falls retain the landing squash"), Slime->SlimeSimulation->LandingSettleRemaining > 0.f);
	Slime->LaunchCharacter(FVector(120, 0, 150), true, true);
	Slime->CancelSlimeHop();
	TestTrue(TEXT("Hop cancellation preserves unrelated knockback"), Slime->GetCharacterMovement()->HandlePendingLaunch());
	TestTrue(TEXT("Knockback retains upward velocity"), Slime->GetVelocity().Z > 100.f);
	Slime->SlimeSimulation->LandingSettleRemaining = 2.f;
	Slime->SlimeSimulation->SpreadRecoverRemaining = 1.f;
	Slime->SlimeSimulation->SetCoreState(Slime->GetActorLocation(), Slime->GetVelocity());
	Slime->SlimeSimulation->BuildControllers();
	TestTrue(TEXT("Airborne body never uses ground recovery velocity clamps"), Slime->SlimeSimulation->Sim.Controllers.ContainsByPredicate(
		[](const auto& Controller) { return Controller.bIsPlayer && Controller.bAirborne && !Controller.bGentleRecover; }));
	Slime->SlimeSimulation->TickComponent(.02f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Takeoff clears lingering landing settle"), Slime->SlimeSimulation->LandingSettleRemaining, 0.f);
	TestEqual(TEXT("Takeoff clears lingering puddle recovery"), Slime->SlimeSimulation->SpreadRecoverRemaining, 0.f);
	Slime->GetCharacterMovement()->StopMovementImmediately();
	Slime->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	TestTrue(TEXT("Final attack starts before a lethal hit"), Slime->StartSlimeAttack(Target));
	// Isolate the ordinary hit impulse from the optional split. Compare actual
	// particle motion with an identical state that did not receive fatal damage.
	auto* ImpactProfile = NewObject<UAscendSlimeProfile>(Slime);
	ImpactProfile->HitSplitStrength = 0.f;
	ImpactProfile->DeathLifetime = .1f;
	Slime->EnemyProfile = ImpactProfile;
	Slime->SlimeSimulation->ResetSimulationToInitial();
	FSlimeSimulation WithoutFatalImpact = Slime->SlimeSimulation->Sim;
	const auto MeanX = [](const TArray<FVector3f>& Values)
	{
		float Sum = 0.f;
		for (const FVector3f& Value : Values) { Sum += Value.X; }
		return Sum / FMath::Max(Values.Num(), 1);
	};
	Damage(1000.f);
	TestTrue(TEXT("Lethal GAS damage enters normal enemy death"), Slime->IsDead());
	TestFalse(TEXT("Death cancels the active attack"), Slime->IsSlimeAttacking());
	TestFalse(TEXT("Death releases movement lock"), Slime->MeleeCombat->IsAttackMovementLocked());
	TestTrue(TEXT("Fatal damage adds particle momentum away from its causer"),
		MeanX(Slime->SlimeSimulation->Sim.Velocity) < MeanX(WithoutFatalImpact.Velocity) - .1f);
	TestTrue(TEXT("Fatal hit keeps the visual simulation active briefly"), Slime->SlimeSimulation->IsActive());
	TestTrue(TEXT("Fatal hit can animate before its settle deadline"), Slime->SlimeSimulation->IsComponentTickEnabled());
	WithoutFatalImpact.Step();
	Slime->SlimeSimulation->Sim.Step();
	float PositionDelta = 0.f;
	for (int32 Index = 0; Index < WithoutFatalImpact.Particles.Num(); ++Index)
	{
		PositionDelta += Slime->SlimeSimulation->Sim.Particles[Index].Position.X - WithoutFatalImpact.Particles[Index].Position.X;
	}
	TestTrue(TEXT("Fatal hit changes the subsequent physical trajectory"), PositionDelta < -.001f);
	TestFalse(TEXT("Death stops character gameplay tick immediately"), Slime->IsActorTickEnabled());
	TestFalse(TEXT("Death hides world health bar"), Slime->WorldHealthBar->IsVisible());
	TestEqual(TEXT("Corpse cannot block actors"), Slime->GetCapsuleComponent()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	TestEqual(TEXT("Death disables the separate hurtbox"), Slime->SlimeHurtbox->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	TestFalse(TEXT("The same real blade sweep cannot hit a corpse"), SweepHorizontalSlash(SwordHeight));
	TestFalse(TEXT("A procedural corpse never ragdolls a missing skeleton"), Slime->GetMesh()->IsSimulatingPhysics());
	TestTrue(TEXT("Corpse lifetime preserves the configured fatal-impact duration"),
		Slime->GetLifeSpan() >= ImpactProfile->DeathImpactDuration + .1f);
	Advance(ImpactProfile->DeathImpactDuration * .5f);
	TestTrue(TEXT("Visual simulation survives until the settle deadline"), Slime->SlimeSimulation->IsActive());
	Advance(ImpactProfile->DeathImpactDuration * .5f + .05f);
	TestFalse(TEXT("Settled corpse deactivates expensive simulation"), Slime->SlimeSimulation->IsActive());
	TestFalse(TEXT("Settled corpse disables simulation tick"), Slime->SlimeSimulation->IsComponentTickEnabled());
	TestFalse(TEXT("Settled corpse cannot split"), Slime->SlimeSimulation->CanSplit());
	TestEqual(TEXT("Death leaves no stale attack damage"), Health(TargetASC), AfterHit);

	// Exercise the actual encounter API, including death accounting, rather than only inheritance.
	Slime->Destroy(); Target->Destroy();
	auto* Floor = World->SpawnActor<AActor>();
	auto* Box = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(2000, 2000, 20));
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->RegisterComponent();
	auto* Spawner = World->SpawnActor<AAscendMonsterSpawner>(FVector(600, 0, 100), FRotator::ZeroRotator, Spawn);
	FAscendMonsterSpawnEntry Entry;
	Entry.MonsterClass = AAscendSlimeCharacter::StaticClass(); Entry.SpawnRadius = 0.f;
	Spawner->ConfigureEncounter({Entry}, 1, false);
	Spawner->SpawnConfiguredMonsters();
	TestEqual(TEXT("Existing monster spawner creates a slime"), Spawner->GetAliveMonsterCount(), 1);
	bool bFoundSpawnedSlime = false;
	for (TActorIterator<AAscendSlimeCharacter> It(World); It; ++It)
	{
		// Possession transfers Pawn ownership to its AI controller after spawning.
		if (It->ActorHasTag(TEXT("SpawnedByLevelSpawner"))) { bFoundSpawnedSlime = true; It->Die(); }
	}
	TestTrue(TEXT("Encounter slime remains identifiable after AI possession"), bFoundSpawnedSlime);
	TestEqual(TEXT("Slime death updates encounter accounting"), Spawner->GetAliveMonsterCount(), 0);
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
