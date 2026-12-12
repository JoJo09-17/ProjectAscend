#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeFragmentTest,
	"Ascend.Combat.Slime.CutFragmentsKeepIndependentMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeFragmentTest::RunTest(const FString&)
{
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeFragmentWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	const FVector Start(21000.0, -14000.0, 1044.0);
	AActor* Floor = World->SpawnActor<AActor>();
	UBoxComponent* FloorBox = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(FloorBox);
	FloorBox->SetBoxExtent(FVector(1000.0, 1000.0, 20.0));
	FloorBox->SetCollisionProfileName(TEXT("BlockAll"));
	FloorBox->RegisterComponent();
	Floor->SetActorLocation(Start - FVector(0.0, 0.0, 64.0));
	ACharacter* Owner = World->SpawnActor<ACharacter>();
	Owner->GetCapsuleComponent()->SetCapsuleSize(34.0f, 44.0f);
	Owner->SetActorLocation(Start);
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Owner);
	Mesh->SetupAttachment(Owner->GetRootComponent());
	Mesh->SetAbsolute(true, true, true);
	Mesh->SetWorldTransform(FTransform::Identity);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->RegisterComponent();
	USlimeSimulationComponent* Body = NewObject<USlimeSimulationComponent>(Owner);
	Body->SlimeMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
	Body->ViscosityStrength = 18.0f;
	Body->Concentration = 42.0f;
	Body->SplitStunTime = .2f;
	Body->SetRenderComponents(Mesh);
	Body->RegisterComponent();
	Owner->DispatchBeginPlay();
	Owner->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Body->SetRenderComponents(nullptr);
	const auto MeanPosition = [](const FSlimeSimulation& Sim, uint8 Flag = 0)
	{
		FVector3f Sum = FVector3f::ZeroVector;
		int32 Count = 0;
		for (const SlimePBF::FParticle& P : Sim.Particles)
		{
			if (Flag != 0 && !(P.Flags & Flag)) { continue; }
			Sum += P.Position;
			++Count;
		}
		return Sum / FMath::Max(Count, 1);
	};
	const auto MeanVelocity = [](const FSlimeSimulation& Sim)
	{
		FVector3f Sum = FVector3f::ZeroVector;
		for (const FVector3f& V : Sim.Velocity) { Sum += V; }
		return Sum / FMath::Max(Sim.Velocity.Num(), 1);
	};
	for (int32 Step = 0; Step < 40; ++Step) { Body->TickComponent(.02f, LEVELTICK_All, nullptr); }
	FSlimeSimulation Unhit = Body->Sim;
	const FVector Hit = Body->GetControlledCenterWorld();
	TestTrue(TEXT("A real hit affects this high-viscosity body"), Body->ApplyHitImpulse(Hit, FVector::ForwardVector, 100.0f, 180.0f) > 0);
	for (int32 Step = 0; Step < 12; ++Step)
	{
		Body->TickComponent(.02f, LEVELTICK_All, nullptr);
		Unhit.Step(); Unhit.Step();
	}
	const float Travel = (MeanPosition(Body->Sim).X - MeanPosition(Unhit).X) * Body->SimScale;
	TestTrue(FString::Printf(TEXT("Hit momentum produces sustained visible displacement after .24 s (%.2f cm)"), Travel), Travel > 8.0f);
	TestTrue(TEXT("The hit's forward momentum survives the old .12 s response window"), MeanVelocity(Body->Sim).X > .15f);
	FSlimeSimulation WithoutSecond = Body->Sim;
	Body->ApplyHitImpulse(Body->GetControlledCenterWorld(), -FVector::ForwardVector, 100.0f, 180.0f);
	for (int32 Step = 0; Step < 6; ++Step) { Body->Sim.Step(); WithoutSecond.Step(); }
	TestTrue(TEXT("A following opposite hit changes the evolved trajectory"), MeanPosition(Body->Sim).X < MeanPosition(WithoutSecond).X - .1f);

	Body->ResetSimulationToInitial();
	for (int32 Step = 0; Step < 40; ++Step) { Body->TickComponent(.02f, LEVELTICK_All, nullptr); }
	FVector CutPoint;
	TestTrue(TEXT("A high hurtbox hit resolves onto the actual body"), Body->ResolveHitPoint(Start + FVector(0.0, 0.0, 90.0), CutPoint));
	const int32 OriginalParticles = Body->GetSimulationParticleCount();
	Body->ApplyHitImpulse(CutPoint, FVector::ForwardVector, 100.0f, 180.0f);
	Body->ForceCutSplit(CutPoint, FVector::ForwardVector, 100.0f, 5.0f, true);
	Body->SetRenderComponents(Mesh);
	Body->UpdateSurfaceMesh();
	TArray<FSlimeFragmentState> Pieces = Body->GetFragmentStates();
	int32 SubstantialPieces = 0;
	FSlimeFragmentState Detached;
	for (const FSlimeFragmentState& State : Pieces)
	{
		if (State.ParticleCount >= 64) { ++SubstantialPieces; }
		if (!State.bControlled && State.ParticleCount > Detached.ParticleCount) { Detached = State; }
	}
	TestTrue(TEXT("A strength-five blade creates multiple visible connected surface pieces"), SubstantialPieces >= 2);
	TestTrue(TEXT("The cut still renders triangle geometry"), Mesh->GetProcMeshSection(0) && Mesh->GetProcMeshSection(0)->ProcVertexBuffer.Num() > 0);
	TestEqual(TEXT("Opening the cut seam conserves every particle"), Body->GetSimulationParticleCount(), OriginalParticles);
	TArray<FBox> HitBounds;
	Body->GetHitProxyWorldBounds(HitBounds);
	bool bAllSurfaceVerticesCovered = true;
	if (const FProcMeshSection* Section = Mesh->GetProcMeshSection(0))
	{
		for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
		{
			bool bCovered = false;
			for (const FBox& Bounds : HitBounds)
			{
				bCovered |= Bounds.ExpandBy(.01).IsInsideOrOn(Vertex.Position);
			}
			bAllSurfaceVerticesCovered &= bCovered;
		}
	}
	TestTrue(TEXT("Fragment proxies contain every rendered surface vertex, including negative interpolation edges"), bAllSurfaceVerticesCovered);
	// Fusion and recall intentionally share one solver controller while their
	// surfaces are still separate. Their query geometry must remain complete.
	for (SlimePBF::FParticle& Particle : Body->Sim.Particles) { Particle.ID = 0; }
	const TArray<FSlimeFragmentState> SharedControllerPieces = Body->GetFragmentStates();
	TestEqual(TEXT("Shared fusion controller IDs do not hide a visible piece"), SharedControllerPieces.Num(), Pieces.Num());
	for (const FSlimeFragmentState& Before : Pieces)
	{
		const FSlimeFragmentState* After = SharedControllerPieces.FindByPredicate(
			[&Before](const FSlimeFragmentState& State) { return State.Id == Before.Id; });
		TestTrue(TEXT("Visible ownership and retained-core identity survive shared controller IDs"),
			After && After->ParticleCount == Before.ParticleCount && After->bControlled == Before.bControlled);
	}
	Body->GetHitProxyWorldBounds(HitBounds);
	TestEqual(TEXT("Each separated surface retains a hit proxy during gathering"), HitBounds.Num(), Pieces.Num());
	Body->UpdateParticleOwnership();
	if (Detached.ParticleCount == 0)
	{
		World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
		return false;
	}
	bool bNoDetachedCore = true;
	constexpr uint8 DetachedTestFlag = 1 << 7;
	constexpr uint8 MainTestFlag = 1 << 6;
	for (int32 Index = 0; Index < Body->Sim.Particles.Num(); ++Index)
	{
		SlimePBF::FParticle& Particle = Body->Sim.Particles[Index];
		if (Particle.ID == Detached.Id)
		{
			bNoDetachedCore &= !Particle.IsCore();
			Particle.Flags |= DetachedTestFlag;
		}
		else if (Particle.ID == Body->ControlledComponentIndex) { Particle.Flags |= MainTestFlag; }
		// Isolate jump coupling after the impact response: preserve the actual cut
		// geometry and ownership, start both comparison states at rest.
		Body->Sim.Velocity[Index] = FVector3f::ZeroVector;
		Body->Sim.HitResponseTime[Index] = 0.0f;
	}
	TestTrue(TEXT("Detached material no longer retains a permanent core binding"), bNoDetachedCore);
	const int32 MainId = Body->ControlledComponentIndex;
	Body->SetCoreState(Detached.Center, FVector::ZeroVector);
	Body->BuildControllers();
	TestEqual(TEXT("Moving the capsule near a fragment does not steal the retained core's identity"), Body->ControlledComponentIndex, MainId);
	Body->HitImpulseRemaining = 0.0f;
	Body->StunRemaining = 0.0f;
	Owner->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	Body->SetCoreState(Start + FVector(0.0, 0.0, 25.0), FVector(280.0, 0.0, 360.0));
	Body->BuildControllers();
	FSlimeSimulation WithLaunch = Body->Sim;
	FSlimeSimulation WithoutLaunch = Body->Sim;
	WithoutLaunch.Controllers[MainId].Velocity = FVector3f::ZeroVector;
	WithoutLaunch.Controllers[MainId].Center = Body->WorldToSim(Start);
	WithoutLaunch.Controllers[MainId].bAirborne = false;
	const FVector3f BeforeMain = MeanPosition(WithLaunch, MainTestFlag);
	for (int32 Step = 0; Step < 6; ++Step) { WithLaunch.Step(); WithoutLaunch.Step(); }
	TestTrue(TEXT("The retained core physically rises in response to the launch"), (MeanPosition(WithLaunch, MainTestFlag).Y - BeforeMain.Y) * Body->SimScale > 8.0f);
	TestTrue(TEXT("The detached piece follows the same trajectory with or without the main body's jump"),
		MeanPosition(WithLaunch, DetachedTestFlag).Equals(MeanPosition(WithoutLaunch, DetachedTestFlag), .1f));
	Body->Sim = WithLaunch;
	const TArray<FVector3f> BeforeLanding = Body->Sim.Velocity;
	Body->ApplyLandingSquash(1000.0f);
	Body->SetSpread(true); Body->SetSpread(false);
	bool bDetachedUntouched = true;
	for (int32 Index = 0; Index < Body->Sim.Particles.Num(); ++Index)
	{
		if (Body->Sim.Particles[Index].Flags & DetachedTestFlag)
		{
			bDetachedUntouched &= Body->Sim.Velocity[Index].Equals(BeforeLanding[Index], .0001f);
		}
	}
	TestTrue(TEXT("Main-body landing and squash leave detached momentum unchanged"), bDetachedUntouched);
	FSlimeSimulation DifferentPlatform = WithoutLaunch;
	DifferentPlatform.FloorY += 30.0f;
	DifferentPlatform.BodyCeilingY = -30.0f;
	DifferentPlatform.Colliders.Reset();
	WithoutLaunch.Colliders.Reset();
	DifferentPlatform.Step(); WithoutLaunch.Step();
	TestTrue(TEXT("Detached particles ignore the main body's artificial floor and ceiling"),
		MeanPosition(DifferentPlatform, DetachedTestFlag).Equals(MeanPosition(WithoutLaunch, DetachedTestFlag), .1f));
	Body->Deactivate();
	TestTrue(TEXT("Deactivation clears every per-particle response timer"), !Body->Sim.HitResponseTime.ContainsByPredicate([](float Time) { return Time > 0.0f; }));
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

#endif
