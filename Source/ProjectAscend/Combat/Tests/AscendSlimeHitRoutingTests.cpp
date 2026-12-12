#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Combat/AscendFlyingBladeProfile.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendMeleeProfile.h"
#include "Combat/AscendMeleeWindow.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/Slime/AscendSlimeProfile.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeHitRoutingTest, "Ascend.Combat.Enemy.Slime.HitRouting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeHitRoutingTest::RunTest(const FString&)
{
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeHitRoutingWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage(), true, ERHIFeatureLevel::Num, &Init);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Origin(3000, 3000, 200);
	auto* Slime = World->SpawnActor<AAscendSlimeCharacter>(Origin, FRotator::ZeroRotator, Spawn);
	Slime->DispatchBeginPlay();
	auto* Settings = NewObject<UAscendSlimeProfile>(Slime);
	Settings->bEnableFusion = false;
	Settings->bCutOnBladeHits = false; // First isolate target routing/impulse from the cut itself.
	Slime->EnemyProfile = Settings;
	auto* Simulation = Slime->SlimeSimulation.Get();
	auto* Source = World->SpawnActor<AAscendCharacterBase>(Origin + FVector(350, -100, 0), FRotator::ZeroRotator, Spawn);
	auto* PlayerState = World->SpawnActor<AAscendPlayerState>();
	Source->SetPlayerState(PlayerState);
	Source->DispatchBeginPlay();
	auto* SourceASC = Source->GetAbilitySystemComponent();
	SourceASC->InitAbilityActorInfo(PlayerState, Source);
	auto* Combat = Source->MeleeCombat.Get();
	Combat->Character = Source;
	Combat->Profile = NewObject<UAscendMeleeProfile>(Source);
	Combat->Profile->CombatStyle = EAscendCombatProfileStyle::Saber;
	Combat->ActiveAbility = NewObject<UAscendMeleeAbility>(Source);
	Combat->WindowToken = NewObject<UAscendMeleeWindow>(Source);
	Combat->CurrentAttack.Damage = 5.f;
	Combat->CurrentAttack.DamageMultiplier = 1.f;
	const auto Health = [&]() { return Slime->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()); };
	const auto Rebuild = [&]()
	{
		Simulation->Sim.RebuildSpatialLookup();
		Simulation->Recon.Reconstruct(Simulation->Sim, Simulation->bUseAnisotropic);
		Simulation->Effects.FindConnectedComponents(Simulation->Recon, Simulation->Threshold);
		Simulation->UpdateParticleOwnership();
		Simulation->BuildControllers();
		Simulation->UpdateSurfaceMesh(); // Broadcasts the same proxy update used during play.
	};
	// Separate half of the actual soft body, leaving a visible fragment well
	// beyond the character's fixed capsule/hurtbox. No synthetic hit is supplied.
	const FVector3f Separation = Simulation->WorldToSimVector(FVector(350, 0, 0));
	for (SlimePBF::FParticle& Particle : Simulation->Sim.Particles)
	{
		if (Particle.Position.X > 0.f)
		{
			Particle.Position += Separation;
			Particle.SetCore(false);
		}
	}
	Rebuild();
	const auto Fragments = Simulation->GetFragmentStates();
	TestTrue(TEXT("Fixture has two separate visible particle bodies"), Fragments.Num() >= 2);
	FVector FarCenter = Origin;
	for (const auto& Fragment : Fragments)
	{
		if (Fragment.Center.X > FarCenter.X) { FarCenter = Fragment.Center; }
	}
	TestTrue(TEXT("Fragment lies outside the actor hurtbox"), FarCenter.X > Origin.X + 250.f);
	TestTrue(TEXT("Each visible body receives a query proxy"), Slime->BodyHitProxies.Num() >= Fragments.Num());
	for (UBoxComponent* Proxy : Slime->BodyHitProxies)
	{
		TestEqual(TEXT("Fragment proxies never obstruct movement or particles"), Proxy->GetCollisionResponseToChannel(ECC_Pawn), ECR_Overlap);
		TestFalse(TEXT("Fragment proxies never generate overlap gameplay events"), Proxy->GetGenerateOverlapEvents());
	}
	FVector ResolvedPoint;
	TestTrue(TEXT("A remote blade contact resolves onto its actual fragment"),
		Simulation->ResolveHitPoint(FarCenter, ResolvedPoint) && FVector::Dist(ResolvedPoint, FarCenter) < 1.f);
	Source->SetActorLocation(FarCenter + FVector(0, -100, 0), false);
	const auto SweepAt = [&](const FVector& Center, const FVector& Direction = FVector::RightVector)
	{
		TArray<FHitResult> Hits;
		UAscendMeleeCombatComponent::SweepBlade(World, FTransform(FQuat::Identity, Center),
			FTransform(FQuat::Identity, Center + Direction * 10.f), FVector(25, 5, 5), Source, Hits);
		return Hits;
	};
	const auto MeanYVelocity = [&](bool bFar)
	{
		double Sum = 0.; int32 Count = 0;
		for (int32 Index = 0; Index < Simulation->Sim.Particles.Num(); ++Index)
		{
			const bool bInFarFragment = Simulation->SimToWorld(Simulation->Sim.Particles[Index].Position).X > Origin.X + 175.f;
			if (bInFarFragment == bFar) { Sum += Simulation->Sim.Velocity[Index].Z; ++Count; }
		}
		return Sum / FMath::Max(Count, 1);
	};
	const auto SpawnWall = [&](const FVector& Position, const FVector& Extent)
	{
		auto* Wall = World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(Wall);
		Wall->SetRootComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->RegisterComponent();
		Wall->SetActorLocation(Position);
		return Wall;
	};
	auto* RootWall = SpawnWall(Origin + FVector(175, 0, 0), FVector(5, 300, 300));
	TArray<FHitResult> FarHits = SweepAt(FarCenter);
	TestTrue(TEXT("Real blade sweep finds the detached proxy as an initial overlap"), FarHits.ContainsByPredicate([Slime](const FHitResult& Hit)
	{
		return Hit.GetActor() == Slime && Hit.bStartPenetrating && Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("SlimeBodyHitProxy"));
	}));
	const float BeforeFarHit = Health();
	const double MainMomentum = MeanYVelocity(false);
	Combat->ApplyMeleeHits(FarHits, FarCenter);
	TestEqual(TEXT("A fragment beside the player is hittable even when its actor root is behind a wall"), Health(), BeforeFarHit - 5.f);
	TestTrue(TEXT("That hit applies real momentum to the remote particles"), MeanYVelocity(true) > .1);
	TestTrue(TEXT("A remote fragment hit does not redirect its impulse into the main body"), FMath::IsNearlyEqual(MeanYVelocity(false), MainMomentum, .001));
	TestEqual(TEXT("One sweep damages its owning slime only once"), Combat->GetHitCount(), 1);
	Combat->ApplyMeleeHits(FarHits, FarCenter);
	TestEqual(TEXT("Repeated subdivisions in the same damage window do not multiply damage"), Health(), BeforeFarHit - 5.f);

	auto* Flight = NewObject<UAscendFlyingBladeProfile>(Source);
	Flight->TickDamageScale = 1.f; Flight->KnockbackSpeed = 0.f;
	Combat->CurrentAttack.FlyingBlade = Flight;
	Combat->bBladeInFlight = true;
	const float BeforeFlight = Health();
	TestTrue(TEXT("Flying blade also reaches a same-side fragment across the root's wall"), Combat->ApplyFlyingBladeHits(FarHits, FarCenter, .2f));
	TestEqual(TEXT("Flying blade fragment contact applies its damage"), Health(), BeforeFlight - 5.f);
	auto* ActualCover = SpawnWall(FarCenter + FVector(0, -50, 0), FVector(80, 5, 100));
	const float BeforeBlocked = Health();
	Combat->HitActors.Reset();
	Combat->ApplyMeleeHits(FarHits, FarCenter);
	TestEqual(TEXT("A real wall between attacker and fragment blocks melee damage"), Health(), BeforeBlocked);
	Combat->FlyingBladeNextDamageAt.Reset();
	TestFalse(TEXT("The same real wall blocks flying-blade fragment damage"), Combat->ApplyFlyingBladeHits(FarHits, FarCenter, .4f));
	TestEqual(TEXT("Blocked flying blades leave health unchanged"), Health(), BeforeBlocked);
	ActualCover->Destroy(); RootWall->Destroy();
	Combat->CurrentAttack.FlyingBlade = nullptr; Combat->bBladeInFlight = false;

	Simulation->ResetSimulationToInitial();
	FVector MainCenter = Simulation->GetControlledCenterWorld();
	Source->SetActorLocation(MainCenter + FVector(0, -100, 0), false);
	TArray<FHitResult> MainHits = SweepAt(MainCenter);
	TSet<UPrimitiveComponent*> HitComponents;
	for (const FHitResult& Hit : MainHits) { if (Hit.GetActor() == Slime) { HitComponents.Add(Hit.GetComponent()); } }
	TestTrue(TEXT("Main body can overlap the legacy hurtbox and a real body proxy"), HitComponents.Num() >= 2);
	const float BeforeMultiProxy = Health();
	Combat->HitActors.Reset(); Combat->ApplyMeleeHits(MainHits, MainCenter);
	TestEqual(TEXT("Multiple proxies belonging to one slime still produce one damage event"), Health(), BeforeMultiProxy - 5.f);

	// A projectile owned by an actively swinging saber still is not a blade.
	Simulation->ResetSimulationToInitial();
	MainCenter = Simulation->GetControlledCenterWorld();
	MainHits = SweepAt(MainCenter);
	Settings->bCutOnBladeHits = true;
	auto* Projectile = World->SpawnActor<AAscendRangedProjectile>(Source->GetActorLocation(), FRotator::ZeroRotator, Spawn);
	const FHitResult* Contact = MainHits.FindByPredicate([Slime](const FHitResult& Hit) { return Hit.GetActor() == Slime; });
	if (TestNotNull(TEXT("A real contact is available for the projectile-source regression"), Contact))
	{
		auto DamageContext = SourceASC->MakeEffectContext();
		DamageContext.AddInstigator(Source, Projectile); DamageContext.AddHitResult(*Contact);
		auto DamageSpec = SourceASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, DamageContext);
		DamageSpec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, 5.f);
		SourceASC->ApplyGameplayEffectSpecToTarget(*DamageSpec.Data, Slime->GetAbilitySystemComponent());
		TestTrue(TEXT("A non-blade projectile still physically pushes particles"), MeanYVelocity(false) > .1);
		TestEqual(TEXT("Saber ownership cannot turn a projectile into a cut"), Simulation->SplitCooldownRemaining, 0.f);
	}
	Projectile->Destroy();

	Simulation->ResetSimulationToInitial();
	Simulation->ViscosityStrength = 100.f;
	Simulation->MaxSplitPieces = 12;
	const int32 ParticleCount = Simulation->GetSimulationParticleCount();
	MainCenter = Simulation->GetControlledCenterWorld();
	Combat->HitActors.Reset(); Combat->ApplyMeleeHits(SweepAt(MainCenter), MainCenter);
	const int32 AfterFirstCut = Simulation->GetFragmentStates().Num();
	TestTrue(TEXT("A confirmed saber hit opens an actual visible cut under high viscosity"), AfterFirstCut > 1);
	TestTrue(TEXT("First cut has armed the legacy split cooldown"), Simulation->SplitCooldownRemaining > 0.f);
	MainCenter = Simulation->GetControlledCenterWorld();
	// Cross the retained half on the next swing. Another parallel cut can push
	// a new half back into the first fragment; fragment count then need not grow.
	// With no solver step in between, new X separation can only come from a cut,
	// not the ordinary every-hit velocity impulse.
	const auto XSpread = [&]()
	{
		double Sum = 0.;
		for (const auto& Particle : Simulation->Sim.Particles)
		{
			Sum += FMath::Square(Simulation->SimToWorld(Particle.Position).X - MainCenter.X);
		}
		return Sum / Simulation->Sim.Particles.Num();
	};
	const double BeforeSecondSpread = XSpread();
	const float BeforeSecondHealth = Health();
	Combat->HitActors.Reset(); Combat->ApplyMeleeHits(SweepAt(MainCenter, FVector::ForwardVector), MainCenter);
	TestEqual(TEXT("The consecutive real blade sweep delivers a new damage event"), Health(), BeforeSecondHealth - 5.f);
	TestTrue(TEXT("The second strike physically opens a fresh cut, not just a velocity impulse"), XSpread() > BeforeSecondSpread + 1.);
	TestTrue(TEXT("The next confirmed blade strike can cut again during legacy cooldown"), Simulation->GetFragmentStates().Num() > AfterFirstCut);
	TestEqual(TEXT("Repeated blade cuts conserve every particle"), Simulation->GetSimulationParticleCount(), ParticleCount);

	Simulation->SetActive(false);
	TestFalse(TEXT("Disabling simulation immediately disables every fragment proxy"), Slime->BodyHitProxies.ContainsByPredicate([](const UBoxComponent* Proxy)
	{
		return Proxy && Proxy->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
	}));
	Simulation->SetActive(true);
	Simulation->ResetSimulationToInitial();
	Slime->Die();
	TestTrue(TEXT("Death immediately disables all fragment damage proxies"), Slime->BodyHitProxies.ContainsByPredicate([](const UBoxComponent* Proxy)
	{
		return Proxy && Proxy->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
	}));
	TestFalse(TEXT("A dead slime has no remaining enabled fragment hit proxy"), Slime->BodyHitProxies.ContainsByPredicate([](const UBoxComponent* Proxy)
	{
		return Proxy && Proxy->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
	}));
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
