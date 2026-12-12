#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Combat/Slime/AscendSlimeProfile.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeFlashIsolationTest,
	"Ascend.Combat.Enemy.Slime.HitFlashExcludesDetachedBodies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeFlashIsolationTest::RunTest(const FString&)
{
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeFlashIsolationWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
	FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Slime = World->SpawnActor<AAscendSlimeCharacter>(FVector(3000, 3000, 500), FRotator::ZeroRotator, Params);
	auto* Authored = LoadObject<UAscendSlimeProfile>(nullptr, TEXT("/Game/Characters/Enemies/Configuration/DA_Slime.DA_Slime"));
	if (!TestNotNull(TEXT("Authored profile"), Authored)) { return false; }
	auto* Profile = DuplicateObject<UAscendSlimeProfile>(Authored, Slime);
	Profile->bUseGPU = false; Profile->ParticleCount = 512;
	Profile->bCutOnBladeHits = false; Profile->bEnableFusion = false; Profile->HitImpulseSpeed = 0;
	Slime->EnemyProfile = Profile; Slime->DispatchBeginPlay();
	auto* Body = Slime->SlimeSimulation.Get();
	for (auto& Particle : Body->Sim.Particles)
	{
		if (Particle.Position.X > 0.f)
		{
			Particle.Position.X += 500.f / Body->SimScale;
			Particle.SetCore(false);
		}
	}
	Body->Sim.RebuildSpatialLookup();
	Body->Recon.Reconstruct(Body->Sim, Body->bUseAnisotropic);
	Body->Effects.FindConnectedComponents(Body->Recon, Body->Threshold);
	Body->UpdateParticleOwnership();
	Body->UpdateSurfaceMesh();
	const auto Fragments = Body->GetFragmentStates();
	if (!TestTrue(TEXT("Fixture has two actual disconnected surfaces"), Fragments.Num() >= 2)) { return false; }
	FVector MainCenter = Body->GetControlledCenterWorld(), DetachedCenter = MainCenter;
	for (const auto& Fragment : Fragments) { if (!Fragment.bControlled) { DetachedCenter = Fragment.Center; } }
	const auto Hit = [&](FVector Point)
	{
		FHitResult Contact; Contact.ImpactPoint = Point; Contact.ImpactNormal = FVector(-1, 0, 0);
		Contact.Component = Slime->SlimeSurface;
		Slime->HandleDamageReaction(nullptr, &Contact);
		Body->UpdateSurfaceMesh();
	};
	const auto CheckMask = [&](bool bMain)
	{
		const auto* Section = Slime->SlimeSurface->GetProcMeshSection(0);
		const float Token = Slime->SlimeSurface->GetCustomPrimitiveData().Data[0];
		int32 LitMain = 0, LitDetached = 0, MainVertices = 0, DetachedVertices = 0;
		for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
		{
			const bool bDetached = Vertex.Position.X > Slime->GetActorLocation().X + 250.f;
			const bool bLit = FMath::IsNearlyEqual(Vertex.UV0.X, Token, .01f);
			(bDetached ? DetachedVertices : MainVertices)++;
			if (bLit) { (bDetached ? LitDetached : LitMain)++; }
		}
		TestTrue(TEXT("Both visible surfaces were sampled"), MainVertices > 100 && DetachedVertices > 100);
		TestTrue(TEXT("Only the actually struck connected body receives the active token"),
			bMain ? (LitMain == MainVertices && LitDetached == 0) : (LitDetached == DetachedVertices && LitMain == 0));
	};
	Hit(MainCenter);
	CheckMask(true);
	Slime->MaterialController->TickComponent(.05f, LEVELTICK_All, nullptr);
	Body->Sim.RebuildSpatialLookup();
	Body->UpdateSurfaceMesh();
	CheckMask(true);
	Hit(DetachedCenter);
	CheckMask(false);
	TestEqual(TEXT("Local targeting still refreshes one shared flash layer"), Slime->MaterialController->GetActiveControllerCount(), 1);
	return true;
}
#endif
