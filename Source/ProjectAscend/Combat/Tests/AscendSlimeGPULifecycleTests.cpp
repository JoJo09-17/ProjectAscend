#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Combat/Slime/SlimeGPUBackend.h"
#include "AscendSlimeSurfaceComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeGPULifecycleTest,
	"Ascend.Combat.Slime.GPUFreezeResumeAndRelease",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeGPULifecycleTest::RunTest(const FString&)
{
	if (!UAscendSlimeSurfaceComponent::IsGPUBackendSupported())
	{
		AddWarning(TEXT("GPU lifecycle requires an SM6 RHI; run this test in the rendering editor."));
		return true;
	}
	IConsoleVariable* GPUOption = IConsoleManager::Get().FindConsoleVariable(TEXT("ascend.Slime.GPU"));
	const int32 PreviousOption = GPUOption->GetInt();
	GPUOption->Set(1, ECVF_SetByConsole);
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeGPULifecycleWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		GPUOption->Set(PreviousOption, ECVF_SetByConsole);
	};
	const auto Spawn = [World](const FVector& Location)
	{
		AActor* Owner = World->SpawnActor<AActor>();
		USceneComponent* Root = NewObject<USceneComponent>(Owner);
		Owner->SetRootComponent(Root); Root->RegisterComponent();
		Owner->SetActorLocation(Location);
		UProceduralMeshComponent* CPU = NewObject<UProceduralMeshComponent>(Owner);
		CPU->SetupAttachment(Root); CPU->RegisterComponent();
		USlimeSimulationComponent* Body = NewObject<USlimeSimulationComponent>(Owner);
		Body->bUseGPU = true;
		Body->SlimeMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
		Body->SetRenderComponents(CPU); Body->RegisterComponent();
		Owner->DispatchBeginPlay();
		return Body;
	};
	USlimeSimulationComponent* Body = Spawn(FVector(5000, 7000, 500));
	USlimeSimulationComponent* Donor = Spawn(FVector(5090, 7000, 500));
	if (!TestTrue(TEXT("The test selects the real GPU backend"), Body->bGPUActive && Donor->bGPUActive)) { return false; }
	UAscendSlimeSurfaceComponent* DonorSurface = Donor->GPUSurface;
	TestTrue(TEXT("Fusion queues the real GPU particle append"), Body->AbsorbSimulation(Donor));
	TestNull(TEXT("A consumed donor releases its surface instead of freezing a duplicate"), Donor->GPUSurface.Get());
	TestFalse(TEXT("Consumed donor surface is unregistered"), DonorSurface->IsRegistered());
	Donor->Activate();
	TestFalse(TEXT("A consumed donor cannot resume"), Donor->IsActive());

	UAscendSlimeSurfaceComponent* Surface = Body->GPUSurface;
	const auto Backend = Body->GPUBackend;
	const uint64 Revision = Body->GPURevision;
	// Exercise aged moving observations, as produced by asynchronous summaries.
	// Resource lifetime is independent of whether a scene view has rendered yet.
	if (!Body->GPUFragments.IsEmpty()) { Body->GPUFragments[0].Velocity = FVector(180, 0, 40); }
	Body->GPUSnapshotTime = World->GetTimeSeconds() - .03;
	Body->Deactivate();
	TestFalse(TEXT("Deactivation stops component ticking"), Body->IsComponentTickEnabled());
	TestTrue(TEXT("Deactivation retains the registered GPU corpse surface"),
		Body->GPUSurface == Surface && Surface->IsRegistered());
	TestTrue(TEXT("The render source freezes existing buffers rather than rebuilding or clearing them"),
		Backend->IsSurfaceFrozen_RenderThread());
	TestEqual(TEXT("Frozen fused mass is not replaced by the initial CPU particle count"),
		Body->GetSimulationParticleCount(), 2 * SlimePBF::NumParticles);
	const TArray<FSlimeFragmentState> Frozen = Body->GetFragmentStates();
	World->Tick(LEVELTICK_All, .1f);
	const TArray<FSlimeFragmentState> Later = Body->GetFragmentStates();
	TestEqual(TEXT("A frozen body submits no more simulation frames"), Body->GPURevision, Revision);
	TestEqual(TEXT("Frozen geometry remains available"), Later.Num(), Frozen.Num());
	for (int32 Index = 0; Index < FMath::Min(Frozen.Num(), Later.Num()); ++Index)
	{
		TestTrue(TEXT("Frozen fragments do not extrapolate during corpse lifetime"), Frozen[Index].Center.Equals(Later[Index].Center));
	}
	TArray<FBox> HitBounds;
	Body->GetHitProxyWorldBounds(HitBounds);
	TestTrue(TEXT("A frozen corpse has no live hit proxies"), HitBounds.IsEmpty());
	TestEqual(TEXT("A frozen corpse ignores physical hits"), Body->ApplyHitImpulse(FVector::ZeroVector, FVector::ForwardVector, 100, 180), 0);

	Body->Activate();
	TestTrue(TEXT("Resume retains the exact GPU particle owner and surface"),
		Body->IsActive() && Body->GPUBackend == Backend && Body->GPUSurface == Surface);
	TestFalse(TEXT("Resume unfreezes GPU processing"), Backend->IsSurfaceFrozen_RenderThread());
	TestEqual(TEXT("Pre-pause summaries cannot overwrite resumed geometry"), Body->GPUResumeRevision, Revision);
	Body->TickComponent(.02f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Resume submits GPU steps"), Body->GPURevision > Revision);
	TestEqual(TEXT("Resume never executes stale CPU particle simulation"), Body->CPUSolverSteps, uint64(0));

	Body->ResetSimulationToInitial();
	TestTrue(TEXT("Explicit reset creates a fresh backend and surface"),
		Body->GPUBackend != Backend && Body->GPUSurface != Surface && Body->GPUSurface->IsRegistered());
	TestFalse(TEXT("Reset unregisters the previous surface"), Surface->IsRegistered());
	Surface = Body->GPUSurface;
	Body->GetOwner()->Destroy();
	TestNull(TEXT("EndPlay releases the last GPU surface"), Body->GPUSurface.Get());
	TestFalse(TEXT("EndPlay unregisters GPU rendering"), Surface->IsRegistered());
	TestFalse(TEXT("EndPlay releases the component's backend ownership"), Body->GPUBackend.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeGPUControllerParityTest,
	"Ascend.Combat.Slime.GPUControllerMatchesCPU",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeGPUControllerParityTest::RunTest(const FString&)
{
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeControllerParityWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
	AActor* Owner = World->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Owner);
	Owner->SetRootComponent(Root); Root->RegisterComponent();
	Owner->SetActorLocation(FVector(5000, 7000, 500));
	USlimeSimulationComponent* Body = NewObject<USlimeSimulationComponent>(Owner);
	Body->bUseGPU = false;
	Body->SlimeMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
	Body->RegisterComponent(); Owner->DispatchBeginPlay();
	const auto CompareControllers = [this, Body](const TCHAR* Phase)
	{
		Body->BuildControllers();
		// Supply the same physical geometry through the compact GPU observation
		// boundary. This compares independent CPU and GPU controller builders.
		Body->GPUFragments = Body->GetFragmentStates();
		Body->GPUCoreExtent = 2.f; Body->GPUControlledParticleCount = 0;
		for (const SlimePBF::FParticle& Particle : Body->Sim.Particles)
		{
			if (Particle.IsCore()) { Body->GPUCoreExtent = FMath::Max(Body->GPUCoreExtent, (Particle.Position - Body->CoreSimPos).Size()); }
			if (!Particle.IsBallistic() && (Particle.IsCore() || Particle.ID == Body->ControlledComponentIndex)) { ++Body->GPUControlledParticleCount; }
		}
		if (!TestTrue(FString::Printf(TEXT("%s has a controlled CPU body"), Phase), Body->Sim.Controllers.IsValidIndex(Body->ControlledComponentIndex))) { return; }
		const SlimePBF::FController& CPU = Body->Sim.Controllers[Body->ControlledComponentIndex];
		const SlimePBF::FController GPU = Body->BuildGPUMainController();
		TestTrue(FString::Printf(TEXT("%s preserves main radius"), Phase), FMath::IsNearlyEqual(CPU.Radius, GPU.Radius, .0001f));
		TestTrue(FString::Printf(TEXT("%s preserves core grip rather than full mesh bounds"), Phase), FMath::IsNearlyEqual(CPU.GripRadius, GPU.GripRadius, .0001f));
		TestTrue(FString::Printf(TEXT("%s preserves target and driving velocity"), Phase), CPU.Center.Equals(GPU.Center, .0001f) && CPU.Velocity.Equals(GPU.Velocity, .0001f));
		TestTrue(FString::Printf(TEXT("%s preserves concentration and vertical restore"), Phase),
			FMath::IsNearlyEqual(CPU.Concentration, GPU.Concentration, .0001f) && FMath::IsNearlyEqual(CPU.UpwardRestore, GPU.UpwardRestore, .0001f));
		TestEqual(FString::Printf(TEXT("%s preserves hit-response clamp suppression"), Phase), CPU.bUnlimitedSpeed, GPU.bUnlimitedSpeed);
	};
	CompareControllers(TEXT("Intact body"));
	Body->ForceCutSplit(Body->GetControlledCenterWorld(), FVector::ForwardVector, 100.f, 5.f, true);
	TestTrue(TEXT("Parity includes a physically cut body"), Body->GetBlobCount() > 1);
	CompareControllers(TEXT("Freshly wounded body"));
	Body->SetSpread(true);
	CompareControllers(TEXT("Spreading wounded body"));
	return true;
}

#endif
