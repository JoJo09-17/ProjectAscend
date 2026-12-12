#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeFusionSimulationTest,
	"Ascend.Combat.Slime.FusionPreservesParticlesAndMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeFusionSimulationTest::RunTest(const FString&)
{
	const auto CreateTestWorld = []()
	{
		const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeFusionWorld"));
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		UWorld* Result = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
		Context.SetCurrentWorld(Result);
		Result->InitializeActorsForPlay(FURL());
		return Result;
	};
	UWorld* World = CreateTestWorld();
	UWorld* OtherWorld = CreateTestWorld();
	const auto SpawnBody = [](UWorld* InWorld, const FVector& Location, float Scale, bool bCharacter = false)
	{
		AActor* Owner = bCharacter ? InWorld->SpawnActor<ACharacter>() : InWorld->SpawnActor<AActor>();
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			Character->GetCapsuleComponent()->SetCapsuleSize(34.0f, 44.0f);
		}
		if (!Owner->GetRootComponent())
		{
			USceneComponent* Root = NewObject<USceneComponent>(Owner);
			Owner->SetRootComponent(Root);
			Root->RegisterComponent();
		}
		Owner->SetActorLocation(Location);
		UProceduralMeshComponent* Surface = NewObject<UProceduralMeshComponent>(Owner);
		Surface->SetupAttachment(Owner->GetRootComponent());
		Surface->SetAbsolute(true, true, true);
		Surface->SetWorldTransform(FTransform::Identity);
		Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Surface->RegisterComponent();
		USlimeSimulationComponent* Body = NewObject<USlimeSimulationComponent>(Owner);
		Body->SimScale = Scale;
		Body->SlimeMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
		Body->SetRenderComponents(Surface);
		Body->RegisterComponent();
		Owner->DispatchBeginPlay();
		Body->SetCoreState(Location, FVector::ZeroVector);
		return Body;
	};
	const FVector Spawn(25000.0, -17000.0, 1450.0);
	USlimeSimulationComponent* Receiver = SpawnBody(World, Spawn, 12.0f);
	USlimeSimulationComponent* Donor = SpawnBody(World, Spawn + FVector(96.0, 0.0, 20.0), 8.0f);
	USlimeSimulationComponent* Foreign = SpawnBody(OtherWorld, Spawn, 12.0f);
	TestFalse(TEXT("A component cannot absorb itself"), Receiver->AbsorbSimulation(Receiver));
	TestFalse(TEXT("A null donor is rejected"), Receiver->AbsorbSimulation(nullptr));
	TestFalse(TEXT("A donor in another world is rejected"), Receiver->AbsorbSimulation(Foreign));
	Donor->Deactivate();
	TestFalse(TEXT("An inactive visual body cannot be consumed"), Receiver->AbsorbSimulation(Donor));
	Donor->Activate();
	Receiver->MaxFusionParticles = 3000;
	const FVector BeforeBudget = Donor->SimToWorld(Donor->Sim.Particles[0].Position);
	TestFalse(TEXT("A configured particle budget rejects the complete transfer"), Receiver->AbsorbSimulation(Donor));
	TestEqual(TEXT("Budget rejection retains receiver mass"), Receiver->GetSimulationParticleCount(), SlimePBF::NumParticles);
	TestEqual(TEXT("Budget rejection retains donor mass"), Donor->GetSimulationParticleCount(), SlimePBF::NumParticles);
	TestTrue(TEXT("Budget rejection leaves donor position and activation unchanged"),
		Donor->IsActive() && Donor->SimToWorld(Donor->Sim.Particles[0].Position).Equals(BeforeBudget, .001));
	Receiver->MaxFusionParticles = 0;

	struct FWorldParticle
	{
		FVector Position;
		FVector Velocity;
	};
	const auto WorldVelocity = [](const USlimeSimulationComponent* Body, int32 Index)
	{
		const FVector3f V = Body->Sim.Velocity[Index];
		return FVector(V.X, V.Z, V.Y) * Body->SimScale;
	};
	TArray<FWorldParticle> Expected;
	for (USlimeSimulationComponent* Body : {Receiver, Donor})
	{
		for (int32 Index = 0; Index < Body->Sim.Particles.Num(); ++Index)
		{
			// Unique, small velocities identify particles after spatial-hash sorting.
			const FVector Velocity(2.0 + Expected.Num() * .001, -1.0, .5);
			Body->Sim.Velocity[Index] = Body->WorldToSimVector(Velocity);
			Expected.Add({Body->SimToWorld(Body->Sim.Particles[Index].Position), Velocity});
		}
	}
	const double ExpectedVolume = SlimePBF::NumParticles * (FMath::Pow(12.0, 3.0) + FMath::Pow(8.0, 3.0));
	// A pre-existing recall/split must not teleport the transferred body next tick.
	Donor->RecallRemaining = .5f;
	Donor->bRecallHeld = true;
	Donor->Sim.Particles[0].BallisticLife = 2.0f;
	Receiver->SplitCooldownRemaining = .4f;
	TestTrue(TEXT("Two live bodies transfer successfully"), Receiver->AbsorbSimulation(Donor));
	TestEqual(TEXT("Fusion retains every particle from both bodies"), Receiver->GetSimulationParticleCount(), 2 * SlimePBF::NumParticles);
	TestTrue(TEXT("Differently scaled bodies preserve total represented world volume"),
		FMath::Abs(Receiver->GetSimulationParticleCount() * FMath::Pow(static_cast<double>(Receiver->SimScale), 3.0) / ExpectedVolume - 1.0) < .00001);
	TestTrue(TEXT("The exposed geometric size is relative to the receiver's initial body"),
		FMath::IsNearlyEqual(Receiver->GetSimulationVolumeScale(), static_cast<float>(FMath::Pow(ExpectedVolume / (SlimePBF::NumParticles * FMath::Pow(12.0, 3.0)), 1.0 / 3.0)), .0001f));
	TArray<FWorldParticle> Actual;
	for (int32 Index = 0; Index < Receiver->Sim.Particles.Num(); ++Index)
	{
		Actual.Add({Receiver->SimToWorld(Receiver->Sim.Particles[Index].Position), WorldVelocity(Receiver, Index)});
	}
	Actual.Sort([](const FWorldParticle& A, const FWorldParticle& B) { return A.Velocity.X < B.Velocity.X; });
	bool bContinuous = Actual.Num() == Expected.Num();
	for (int32 Index = 0; bContinuous && Index < Expected.Num(); ++Index)
	{
		bContinuous &= Actual[Index].Position.Equals(Expected[Index].Position, .002);
		bContinuous &= Actual[Index].Velocity.Equals(Expected[Index].Velocity, .0001);
	}
	TestTrue(TEXT("All positions AND velocities survive coordinate conversion and hash sorting without a snap"), bContinuous);
	const FProcMeshSection* Section = Receiver->MeshComponent->GetProcMeshSection(0);
	TestTrue(TEXT("Fusion rebuilds a nonempty world-space surface in the same frame"), Section && Section->ProcVertexBuffer.Num() > 0);
	TestFalse(TEXT("The consumed donor no longer ticks"), Donor->IsActive());
	TestEqual(TEXT("The consumed donor retains no duplicate particles"), Donor->GetSimulationParticleCount(), 0);
	TestNull(TEXT("The donor's old surface is removed immediately"), Donor->MeshComponent->GetProcMeshSection(0));
	TestFalse(TEXT("A donor cannot be consumed a second time"), Receiver->AbsorbSimulation(Donor));
	TestFalse(TEXT("Fusion leaves no active hard-snap recall"), Receiver->IsRecalling());
	TestEqual(TEXT("Previously ballistic particles rejoin the combined body"), Receiver->GetBallisticParticleCount(), 0);

	const auto CentroidDistance = [](USlimeSimulationComponent* Body)
	{
		FVector Sum = FVector::ZeroVector;
		for (const SlimePBF::FParticle& P : Body->Sim.Particles)
		{
			Sum += Body->SimToWorld(P.Position);
		}
		return FVector::Dist2D(Sum / Body->Sim.Particles.Num(), Body->GetOwner()->GetActorLocation());
	};
	const double InitialDistance = CentroidDistance(Receiver);
	// Mesh was verified above; omit repeated triangulation while testing the solver.
	Receiver->SetRenderComponents(nullptr);
	for (int32 Step = 0; Step < 250; ++Step)
	{
		Receiver->TickComponent(.02f, LEVELTICK_All, nullptr);
		if (Step > 25 && Receiver->GetBlobCount() == 1) { break; }
	}
	bool bFinite = true;
	for (int32 Index = 0; Index < Receiver->Sim.Particles.Num(); ++Index)
	{
		bFinite &= !Receiver->Sim.Particles[Index].Position.ContainsNaN() && !Receiver->Sim.Velocity[Index].ContainsNaN();
	}
	TestTrue(TEXT("Expanded simulation scratch arrays remain finite through subsequent steps"), bFinite);
	TestTrue(TEXT("The transferred particles physically gather toward the retained owner"), CentroidDistance(Receiver) < InitialDistance);
	TestEqual(TEXT("Two separated bodies settle into one connected body"), Receiver->GetBlobCount(), 1);
	Receiver->SplitCooldownRemaining = 1.0f;
	const TArray<FVector3f> BeforeHit = Receiver->Sim.Velocity;
	TestTrue(TEXT("The larger body still responds to attacks during split cooldown"),
		Receiver->ApplyHitImpulse(Receiver->GetControlledCenterWorld(), FVector::ForwardVector, 150.0f, 180.0f) > 0);
	double AddedForwardMomentum = 0.0;
	for (int32 Index = 0; Index < BeforeHit.Num(); ++Index)
	{
		AddedForwardMomentum += Receiver->Sim.Velocity[Index].X - BeforeHit[Index].X;
	}
	TestTrue(TEXT("A post-fusion hit changes actual particle momentum in the requested direction"), AddedForwardMomentum > 1.0);

	USlimeSimulationComponent* Third = SpawnBody(World, Spawn - FVector(60.0, 0.0, 0.0), 12.0f);
	TestTrue(TEXT("A previously fused body can absorb another live body"), Receiver->AbsorbSimulation(Third));
	TestEqual(TEXT("Repeated fusion retains all three bodies' particles"), Receiver->GetSimulationParticleCount(), 3 * SlimePBF::NumParticles);
	Receiver->ResetSimulationToInitial();
	TestEqual(TEXT("Reinitialization preserves the acquired mass"), Receiver->GetSimulationParticleCount(), 3 * SlimePBF::NumParticles);
	Receiver->TickComponent(.02f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Reinitialized enlarged body has a reconstructed surface"), Receiver->GetBlobCount() > 0);

	// The gameplay capsule remains 44 cm tall after fusion. Check the actual
	// three-body particle trajectory, not only the controller's airborne flag.
	const FVector AirStart = Spawn + FVector(1000.0, 0.0, 500.0);
	USlimeSimulationComponent* AirReceiver = SpawnBody(World, AirStart, 12.0f, true);
	USlimeSimulationComponent* AirDonor = SpawnBody(World, AirStart + FVector(70.0, 0.0, 0.0), 12.0f, true);
	USlimeSimulationComponent* AirThird = SpawnBody(World, AirStart - FVector(70.0, 0.0, 0.0), 12.0f, true);
	ACharacter* AirCharacter = CastChecked<ACharacter>(AirReceiver->GetOwner());
	UCharacterMovementComponent* AirMovement = AirCharacter->GetCharacterMovement();
	AirMovement->SetMovementMode(MOVE_Falling);
	CastChecked<ACharacter>(AirDonor->GetOwner())->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	TestTrue(TEXT("Airborne bodies can fuse"), AirReceiver->AbsorbSimulation(AirDonor));
	TestTrue(TEXT("Airborne fusion uses a shared controller"),
		AirReceiver->Sim.Controllers.Num() == 1 && AirReceiver->Sim.Controllers[0].bAirborne);
	AirDonor->GetOwner()->Destroy();
	TestTrue(TEXT("An airborne fused body accepts a third contributor"), AirReceiver->AbsorbSimulation(AirThird));
	AirThird->GetOwner()->Destroy();
	AirMovement->SetMovementMode(MOVE_Walking);
	UProceduralMeshComponent* AirSurface = AirReceiver->MeshComponent;
	AirReceiver->SetRenderComponents(nullptr);
	for (int32 Step = 0; Step < 80; ++Step) { AirReceiver->TickComponent(.02f, LEVELTICK_All, nullptr); }
	const auto ParticleCenter = [](const USlimeSimulationComponent* Body)
	{
		FVector Sum = FVector::ZeroVector;
		for (const SlimePBF::FParticle& P : Body->Sim.Particles) { Sum += Body->SimToWorld(P.Position); }
		return Sum / Body->Sim.Particles.Num();
	};
	const FVector GroundBodyCenter = ParticleCenter(AirReceiver);
	const float GroundTargetY = AirReceiver->Sim.Controllers[AirReceiver->Sim.PlayerControllerIndex].Center.Y;
	AirReceiver->SetRenderComponents(AirSurface);
	AirReceiver->UpdateSurfaceMesh();
	const double GroundSurfaceZ = AirSurface->GetProcMeshSection(0)->SectionLocalBox.GetCenter().Z;
	AirReceiver->SetRenderComponents(nullptr);
	AirMovement->SetMovementMode(MOVE_Falling);
	double PeakParticleZ = GroundBodyCenter.Z;
	double MaximumParticleOffset = 0.0;
	double MaximumSurfaceOffset = 0.0;
	const auto RecordAnchorOffset = [&]()
	{
		MaximumParticleOffset = FMath::Max(MaximumParticleOffset,
			FVector::Dist2D(ParticleCenter(AirReceiver), AirCharacter->GetActorLocation()));
		MaximumSurfaceOffset = FMath::Max(MaximumSurfaceOffset,
			FVector::Dist2D(AirReceiver->GetControlledCenterWorld(), AirCharacter->GetActorLocation()));
	};
	for (int32 Step = 1; Step <= 20; ++Step)
	{
		const float Time = Step * .02f;
		const FVector Location = AirStart + FVector(280.0f * Time, 0.0f, 360.0f * Time - 490.0f * Time * Time);
		// Simulate an owner which supplied its core state before Movement advanced.
		AirReceiver->SetCoreState(AirStart, FVector::ZeroVector);
		AirCharacter->SetActorLocation(Location);
		AirMovement->Velocity = FVector(280.0f, 0.0f, 360.0f - 980.0f * Time);
		AirReceiver->TickComponent(.02f, LEVELTICK_All, nullptr);
		RecordAnchorOffset();
		PeakParticleZ = FMath::Max(PeakParticleZ, ParticleCenter(AirReceiver).Z);
		if (Step == 1)
		{
			TestTrue(TEXT("The launch step uses current CharacterMovement state"),
				AirReceiver->SimToWorld(AirReceiver->CoreSimPos).Equals(Location, .001));
			TestTrue(TEXT("The enlarged body target does not drop when leaving the floor"),
				AirReceiver->Sim.Controllers[AirReceiver->Sim.PlayerControllerIndex].Center.Y > GroundTargetY);
			TestTrue(TEXT("Particles rise on the first launch step instead of using the stale ground controller"),
				ParticleCenter(AirReceiver).Z > GroundBodyCenter.Z + 2.0);
		}
	}
	TestTrue(TEXT("A three-body slime's real particles leave the ground during its hop"), PeakParticleZ > GroundBodyCenter.Z + 25.0);
	TestTrue(TEXT("The enlarged airborne body follows horizontal travel"), ParticleCenter(AirReceiver).X > GroundBodyCenter.X + 40.0);
	TestTrue(TEXT("Airborne fusion keeps the flat-floor clamp disabled"), AirReceiver->Sim.bDisableFlatFloorClamp);
	AirReceiver->SetRenderComponents(AirSurface);
	AirReceiver->UpdateSurfaceMesh();
	TestTrue(TEXT("The rendered fused surface rises with the moving particles"),
		AirSurface->GetProcMeshSection(0) && AirSurface->GetProcMeshSection(0)->SectionLocalBox.GetCenter().Z > GroundSurfaceZ + 20.0);
	AirReceiver->SetRenderComponents(nullptr);
	// Complete the first descent and a second full hop. The previous assertion
	// only checked that the body moved: a double-speed body also passed it while
	// running ahead of its 86 cm hurtbox near the second landing.
	constexpr float HopFlightTime = 720.0f / 980.0f;
	for (int32 Hop = 0; Hop < 2; ++Hop)
	{
		const FVector HopStart = AirStart + FVector(Hop * 280.0f * HopFlightTime, 0.0f, 0.0f);
		const int32 FirstStep = Hop == 0 ? 21 : 1;
		AirMovement->SetMovementMode(MOVE_Falling);
		for (int32 Step = FirstStep; Step <= 37; ++Step)
		{
			const float Time = FMath::Min(Step * .02f, HopFlightTime);
			AirCharacter->SetActorLocation(HopStart + FVector(280.0f * Time, 0.0f, 360.0f * Time - 490.0f * Time * Time));
			AirMovement->Velocity = FVector(280.0f, 0.0f, 360.0f - 980.0f * Time);
			AirReceiver->TickComponent(.02f, LEVELTICK_All, nullptr);
			RecordAnchorOffset();
		}
		AirMovement->SetMovementMode(MOVE_Walking);
		AirMovement->Velocity = FVector::ZeroVector;
		for (int32 Step = 0; Step < 10; ++Step)
		{
			AirReceiver->TickComponent(.02f, LEVELTICK_All, nullptr);
			RecordAnchorOffset();
		}
	}
	TestTrue(FString::Printf(TEXT("Real particle centroid stays inside the fused hurtbox during two complete hops (max %.2f cm)"), MaximumParticleOffset),
		MaximumParticleOffset <= 60.0);
	TestTrue(FString::Printf(TEXT("Visible controlled body stays inside the fused hurtbox during two complete hops (max %.2f cm)"), MaximumSurfaceOffset),
		MaximumSurfaceOffset <= 60.0);
	TestEqual(TEXT("Airborne following preserves the three contributors' mass"), AirReceiver->GetSimulationParticleCount(), 3 * SlimePBF::NumParticles);
	for (UWorld* TestWorld : {OtherWorld, World})
	{
		TestWorld->DestroyWorld(false);
		GEngine->DestroyWorldContext(TestWorld);
	}
	return true;
}

#endif
