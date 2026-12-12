#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/Slime/SlimeMarchingCubes.h"
#include "Combat/Slime/SlimeReconstruction.h"
#include "Combat/Slime/SlimeSimulation.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeSimulationResetTest,
	"Ascend.Combat.Slime.SimulationResetAndSurface",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeSimulationResetTest::RunTest(const FString&)
{
	FSlimeSimulation Simulation;
	Simulation.Init(32.0f);
	for (int32 Step = 0; Step < 8; ++Step)
	{
		Simulation.Step();
	}
	bool bFinite = true;
	for (int32 Index = 0; Index < Simulation.Particles.Num(); ++Index)
	{
		bFinite &= !Simulation.Particles[Index].Position.ContainsNaN();
		bFinite &= !Simulation.Velocity[Index].ContainsNaN();
	}
	TestTrue(TEXT("Fixed steps keep every migrated particle and velocity finite"), bFinite);

	FSlimeReconstruction Reconstruction;
	Reconstruction.Reconstruct(Simulation, true);
	FSlimeMarchingCubes MarchingCubes;
	TArray<FVector3f> Vertices;
	TArray<FVector3f> Normals;
	MarchingCubes.Triangulate(Reconstruction.Keys, Reconstruction.GridLut,
		Reconstruction.GridBlurred, 1.0f, Vertices, Normals);
	TestTrue(TEXT("The migrated density reconstruction creates surface triangles"), Vertices.Num() > 0);
	TestEqual(TEXT("Every triangle vertex has a normal"), Normals.Num(), Vertices.Num());
	TestEqual(TEXT("Surface vertices form complete triangles"), Vertices.Num() % 3, 0);

	// SetNumZeroed does not clear an already-sized array. Resetting an existing
	// enemy must remove its previous hit/launch momentum, not just reset positions.
	for (FVector3f& Velocity : Simulation.Velocity)
	{
		Velocity = FVector3f(50.0f, -20.0f, 10.0f);
	}
	Simulation.Init(32.0f);
	bool bAllResting = true;
	for (const FVector3f& Velocity : Simulation.Velocity)
	{
		bAllResting &= Velocity.IsNearlyZero();
	}
	TestTrue(TEXT("Reinitializing an existing slime clears all previous particle momentum"), bAllResting);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeComponentPlacementTest,
	"Ascend.Combat.Slime.WorldPlacementAndDeactivate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeComponentPlacementTest::RunTest(const FString&)
{
	const FName WorldName = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimePlacementWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, WorldName, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	const FVector SpawnLocation(25000.0, -18000.0, 900.0);
	AActor* Floor = World->SpawnActor<AActor>();
	UBoxComponent* FloorBox = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(FloorBox);
	FloorBox->SetBoxExtent(FVector(500.0, 500.0, 10.0));
	FloorBox->SetCollisionProfileName(TEXT("BlockAll"));
	FloorBox->RegisterComponent();
	Floor->SetActorLocation(SpawnLocation - FVector(0.0, 0.0, 60.0));

	AActor* Owner = World->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Owner);
	Owner->SetRootComponent(Root);
	Root->RegisterComponent();
	Owner->SetActorLocation(SpawnLocation);
	UProceduralMeshComponent* Surface = NewObject<UProceduralMeshComponent>(Owner);
	Surface->SetupAttachment(Root);
	Surface->SetAbsolute(true, true, true);
	Surface->SetWorldTransform(FTransform::Identity);
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->RegisterComponent();
	USlimeSimulationComponent* Simulation = NewObject<USlimeSimulationComponent>(Owner);
	Simulation->SlimeMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
	Simulation->SetRenderComponents(Surface);
	Simulation->RegisterComponent();
	Owner->DispatchBeginPlay();
	Simulation->SetCoreState(SpawnLocation, FVector::ZeroVector);
	Simulation->TickComponent(0.02f, LEVELTICK_All, nullptr);

	const FProcMeshSection* Section = Surface->GetProcMeshSection(0);
	if (TestNotNull(TEXT("Component creates its surface section at an arbitrary world spawn"), Section))
	{
		TestTrue(TEXT("Surface section contains vertices"), Section->ProcVertexBuffer.Num() > 0);
		const FVector Center = Section->SectionLocalBox.GetCenter();
		TestTrue(TEXT("Surface follows world spawn XY instead of appearing at the origin"),
			FVector::Dist2D(Center, SpawnLocation) < 100.0);
		TestTrue(TEXT("Surface starts on the elevated world floor"),
			Center.Z > SpawnLocation.Z - 75.0 && Center.Z < SpawnLocation.Z + 100.0);

		// A neighbouring enemy's damage capsule must remain targetable without
		// becoming an invisible solid for this slime's particle simulation.
		const FBox BaselineBounds = Section->SectionLocalBox;
		AActor* Trigger = World->SpawnActor<AActor>();
		UBoxComponent* TriggerBox = NewObject<UBoxComponent>(Trigger);
		Trigger->SetRootComponent(TriggerBox);
		TriggerBox->SetBoxExtent(FVector(200.0));
		TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		TriggerBox->SetCollisionObjectType(ECC_Pawn);
		TriggerBox->SetCollisionResponseToAllChannels(ECR_Overlap);
		TriggerBox->RegisterComponent();
		Trigger->SetActorLocation(SpawnLocation - FVector(0.0, 0.0, 20.0));
		Simulation->ResetSimulationToInitial();
		Simulation->SetCoreState(SpawnLocation, FVector::ZeroVector);
		Simulation->TickComponent(0.02f, LEVELTICK_All, nullptr);
		Section = Surface->GetProcMeshSection(0);
		TestTrue(TEXT("Overlapping Pawn hurtboxes do not displace the soft body"),
			Section && Section->SectionLocalBox.Min.Equals(BaselineBounds.Min, 0.1)
			&& Section->SectionLocalBox.Max.Equals(BaselineBounds.Max, 0.1));
		TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Simulation->ResetSimulationToInitial();
		Simulation->SetCoreState(SpawnLocation, FVector::ZeroVector);
		Simulation->TickComponent(0.02f, LEVELTICK_All, nullptr);
		Section = Surface->GetProcMeshSection(0);
		TestTrue(TEXT("The same query-only shape still displaces particles when it blocks Pawn"),
			Section && (!Section->SectionLocalBox.Min.Equals(BaselineBounds.Min, 0.1)
				|| !Section->SectionLocalBox.Max.Equals(BaselineBounds.Max, 0.1)));
		if (!Section)
		{
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
			return false;
		}

		const FBox FrozenBounds = Section->SectionLocalBox;
		const int32 FrozenVertices = Section->ProcVertexBuffer.Num();
		Simulation->Deactivate();
		Simulation->SetCoreState(SpawnLocation + FVector(500.0, 0.0, 100.0), FVector(500.0, 0.0, 100.0));
		Simulation->TickComponent(0.2f, LEVELTICK_All, nullptr);
		Section = Surface->GetProcMeshSection(0);
		TestFalse(TEXT("A deactivated corpse has no scheduled simulation tick"), Simulation->IsComponentTickEnabled());
		TestFalse(TEXT("A deactivated corpse cannot split"), Simulation->CanSplit());
		TestTrue(TEXT("Even an explicit tick leaves a deactivated surface unchanged"),
			Section && Section->ProcVertexBuffer.Num() == FrozenVertices
			&& Section->SectionLocalBox.Min.Equals(FrozenBounds.Min, 0.001)
			&& Section->SectionLocalBox.Max.Equals(FrozenBounds.Max, 0.001));
	}

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeHitImpulseTest,
	"Ascend.Combat.Slime.EveryHitAffectsParticles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeHitImpulseTest::RunTest(const FString&)
{
	const FName WorldName = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeHitImpulseWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, WorldName, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	AActor* Owner = World->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Owner);
	Owner->SetRootComponent(Root);
	Root->RegisterComponent();
	Owner->SetActorLocation(FVector(1200.0, 500.0, 100.0));
	USlimeSimulationComponent* Simulation = NewObject<USlimeSimulationComponent>(Owner);
	Simulation->SlimeMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
	Simulation->RegisterComponent();
	Owner->DispatchBeginPlay();
	const FVector OwnerLocation = Owner->GetActorLocation();

	auto MeanVelocity = [](const FSlimeSimulation& State)
	{
		FVector3f Sum = FVector3f::ZeroVector;
		for (const FVector3f& Velocity : State.Velocity) { Sum += Velocity; }
		return Sum / FMath::Max(State.Velocity.Num(), 1);
	};
	auto MeanPosition = [](const FSlimeSimulation& State)
	{
		FVector3f Sum = FVector3f::ZeroVector;
		for (const SlimePBF::FParticle& Particle : State.Particles) { Sum += Particle.Position; }
		return Sum / FMath::Max(State.Particles.Num(), 1);
	};

	FVector HitPoint = Simulation->GetControlledCenterWorld();
	Simulation->ForceCutSplit(HitPoint, FVector::ForwardVector, 100.f, 8.f, true);
	TestTrue(TEXT("The first split starts its independent cooldown"), Simulation->SplitCooldownRemaining > 0.f);
	const FVector3f BeforeFirst = MeanVelocity(Simulation->Sim);
	TestTrue(TEXT("A hit still reaches particles while splitting is on cooldown"),
		Simulation->ApplyHitImpulse(HitPoint, FVector::ForwardVector, 100.f, 180.f) > 0);
	TestTrue(TEXT("The first hit adds actual directional momentum"), MeanVelocity(Simulation->Sim).X > BeforeFirst.X + .1f);
	Simulation->TickComponent(.02f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("A quick following hit occurs before split cooldown expires"), Simulation->SplitCooldownRemaining > 0.f);

	// Preserve an identical physical state without the second hit, then compare
	// the evolved particles rather than a hit counter or a visual-event flag.
	FSlimeSimulation WithoutSecondHit = Simulation->Sim;
	const float CooldownBeforeSecond = Simulation->SplitCooldownRemaining;
	const FVector3f BeforeSecond = MeanVelocity(Simulation->Sim);
	HitPoint = Simulation->GetControlledCenterWorld();
	TestTrue(TEXT("The second hit affects particles even though CanSplit is false"),
		!Simulation->CanSplit() && Simulation->ApplyHitImpulse(HitPoint, FVector::ForwardVector, 100.f, 180.f) > 0);
	TestTrue(TEXT("The second hit independently increases particle momentum"), MeanVelocity(Simulation->Sim).X > BeforeSecond.X + .1f);
	TestEqual(TEXT("Ordinary hit impulses do not restart the split cooldown"), Simulation->SplitCooldownRemaining, CooldownBeforeSecond);
	WithoutSecondHit.Step();
	Simulation->Sim.Step();
	TestTrue(TEXT("The second hit changes the subsequent physical trajectory"),
		MeanPosition(Simulation->Sim).X > MeanPosition(WithoutSecondHit).X + .001f);
	TestTrue(TEXT("Particle impulses leave the character collision anchor in place"), Owner->GetActorLocation().Equals(OwnerLocation));

	Simulation->ResetSimulationToInitial();
	HitPoint = Simulation->GetControlledCenterWorld();
	Simulation->ApplyHitImpulse(HitPoint, FVector::ForwardVector, 100.f, 180.f);
	const float ForwardMomentum = MeanVelocity(Simulation->Sim).X;
	Simulation->Sim.Step();
	const float ForwardPosition = MeanPosition(Simulation->Sim).X;
	Simulation->ResetSimulationToInitial();
	HitPoint = Simulation->GetControlledCenterWorld();
	Simulation->ApplyHitImpulse(HitPoint, -FVector::ForwardVector, 100.f, 180.f);
	TestTrue(TEXT("Opposite impact directions produce opposite particle momentum"),
		ForwardMomentum > .1f && MeanVelocity(Simulation->Sim).X < -.1f);
	Simulation->Sim.Step();
	TestTrue(TEXT("Opposite impacts produce distinct soft-body motion"), MeanPosition(Simulation->Sim).X < ForwardPosition - .001f);

	// Recall and the fragment budget only gate deliberate splitting; neither
	// may swallow a real hit that has already dealt damage to this enemy.
	Simulation->RecallRemaining = 1.f;
	Simulation->MaxSplitPieces = FMath::Max(Simulation->GetBlobCount(), 1);
	const FVector3f BeforeLimitedHit = MeanVelocity(Simulation->Sim);
	TestTrue(TEXT("Recall and a full split budget still allow physical hit response"),
		Simulation->ApplyHitImpulse(Simulation->GetControlledCenterWorld(), FVector::ForwardVector, 100.f, 180.f) > 0);
	TestTrue(TEXT("A hit under split/recall limits changes real velocities"), MeanVelocity(Simulation->Sim).X > BeforeLimitedHit.X + .1f);

	Simulation->Deactivate();
	const TArray<FVector3f> FrozenVelocities = Simulation->Sim.Velocity;
	TestEqual(TEXT("An inactive corpse rejects physical hit impulses"),
		Simulation->ApplyHitImpulse(Simulation->GetControlledCenterWorld(), FVector::ForwardVector, 100.f, 180.f), 0);
	bool bUnchanged = FrozenVelocities.Num() == Simulation->Sim.Velocity.Num();
	for (int32 Index = 0; bUnchanged && Index < FrozenVelocities.Num(); ++Index)
	{
		bUnchanged &= FrozenVelocities[Index].Equals(Simulation->Sim.Velocity[Index], 0.f);
	}
	TestTrue(TEXT("An inactive corpse retains every particle velocity unchanged"), bUnchanged);

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

#endif
