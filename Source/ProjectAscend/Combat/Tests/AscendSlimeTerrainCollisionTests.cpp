#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeTerrainCollisionTest,
	"Ascend.Combat.Slime.ComplexTerrainCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeTerrainCollisionTest::RunTest(const FString&)
{
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeTerrainWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	const FVector Origin(25000., -18000., 1000.);
	AActor* Floor = World->SpawnActor<AActor>();
	UProceduralMeshComponent* Terrain = NewObject<UProceduralMeshComponent>(Floor);
	Floor->SetRootComponent(Terrain);
	Terrain->bUseComplexAsSimpleCollision = true;
	Terrain->bUseAsyncCooking = false;
	Terrain->SetCollisionProfileName(TEXT("BlockAll"));
	TArray<FVector> Vertices;
	TArray<int32> Indices;
	auto AddPatch = [&](double X, double Z, bool bReverse)
	{
		const int32 Start = Vertices.Num();
		Vertices.Append({FVector(X - 160., -160., Z), FVector(X + 160., -160., Z),
			FVector(X + 160., 160., Z), FVector(X - 160., 160., Z)});
		if (bReverse) { Indices.Append({Start, Start + 2, Start + 1, Start, Start + 3, Start + 2}); }
		else { Indices.Append({Start, Start + 1, Start + 2, Start, Start + 2, Start + 3}); }
	};
	// Combined bounds span Z=0..100, while the body stands at Z=40:
	// the former solid-AABB fallback chose the wrong (bottom) face.
	AddPatch(-650., 0., false);
	AddPatch(0., 40., false);
	AddPatch(650., 100., true);
	Terrain->CreateMeshSection_LinearColor(0, Vertices, Indices, {}, {}, {}, {}, true);
	Terrain->RegisterComponent();
	Floor->SetActorLocation(Origin);

	AActor* Owner = World->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Owner);
	Owner->SetRootComponent(Root); Root->RegisterComponent();
	Owner->SetActorLocation(Origin + FVector(0, 0, 84));
	USlimeSimulationComponent* Body = NewObject<USlimeSimulationComponent>(Owner);
	Body->bUseGPU = false;
	Body->SimScale = 12.f;
	Body->SimOrigin = Origin;
	Body->SetCoreState(Owner->GetActorLocation(), FVector::ZeroVector);
	Body->FloorComponent = Terrain;
	Body->Recon.MinPos = Body->CoreSimPos - FVector3f(6);
	Body->Recon.MaxPos = Body->CoreSimPos + FVector3f(6);
	Body->MaxWorldColliders = 1;
	Body->GatherWorldColliders();
	TestTrue(TEXT("Procedural floor produces bounded surface colliders"), !Body->Sim.Colliders.IsEmpty());
	TestFalse(TEXT("Complex floor never becomes its whole AABB"), Body->Sim.Colliders.ContainsByPredicate(
		[](const SlimePBF::FSimCollider& Collider) { return !Collider.bSurfaceOnly; }));

	TArray<FBox> Queries = {
		FBox(Origin + FVector(-80, -80, 10), Origin + FVector(80, 80, 100)),
		FBox(Origin + FVector(570, -80, 50), Origin + FVector(730, 80, 150))};
	auto GatherPatches = [&]()
	{
		Body->Sim.Colliders.Reset(); Body->Sim.ConvexPlanes.Reset();
		Body->AddProceduralTerrainColliders(Terrain, Queries);
	};
	GatherPatches();
	TestEqual(TEXT("Both disconnected body regions covered despite primitive budget one"), Body->Sim.Colliders.Num(), 4);
	TestEqual(TEXT("Static terrain was built only once"), Body->TerrainCacheBuildCount, 1u);

	auto Resolve = [&](FVector WorldPosition, FVector WorldVelocity)
	{
		FVector3f Position = Body->WorldToSim(WorldPosition);
		FVector3f Velocity = Body->WorldToSimVector(WorldVelocity);
		for (const SlimePBF::FSimCollider& Collider : Body->Sim.Colliders)
		{
			Body->Sim.ResolveCollider(Collider, Position, Velocity);
		}
		return Body->SimToWorld(Position);
	};
	for (double Offset : {0., -.001, .001})
	{
		const FVector Start = Origin + FVector(0, Offset, 35);
		const FVector End = Resolve(Start, FVector(0, 0, -300));
		TestTrue(TEXT("Shared diagonal raises penetrated particle to actual top"), End.Z >= Origin.Z + 40. && End.Z < Origin.Z + 42.);
		TestTrue(TEXT("Internal edges cannot impart a sideways displacement"), FVector::Dist2D(Start, End) < .001);
	}
	const FVector Detached = Resolve(Origin + FVector(650, 0, 72), FVector(0, 0, -960));
	TestTrue(TEXT("Remote fragment survives maximum-speed penetration on opposite winding"), Detached.Z >= Origin.Z + 100. && Detached.Z < Origin.Z + 102.);
	const FVector Gap = Origin + FVector(325, 0, 20);
	TestTrue(TEXT("Empty space between patches stays empty"), Resolve(Gap, FVector(0, 0, -300)).Equals(Gap, .001));
	const FVector BelowSlab = Origin + FVector(0, 0, -200);
	TestTrue(TEXT("Finite terrain never lifts particles from a different distant floor"), Resolve(BelowSlab, FVector(0, 0, -300)).Equals(BelowSlab, .001));
	GatherPatches();
	TestEqual(TEXT("Repeated query reuses spatial index"), Body->TerrainCacheBuildCount, 1u);
	Floor->SetActorLocation(Origin + FVector(0, 0, 10));
	GatherPatches();
	TestEqual(TEXT("Changed terrain transform invalidates world-space index"), Body->TerrainCacheBuildCount, 2u);
	TestTrue(TEXT("Moved terrain resolves at updated height"), Resolve(Origin + FVector(0, 0, 45), FVector(0, 0, -300)).Z > Origin.Z + 50.);
	USlimeSimulationComponent::InvalidateProceduralTerrainCache(Terrain);
	GatherPatches();
	TestEqual(TEXT("In-place terrain edits can explicitly invalidate cached topology"), Body->TerrainCacheBuildCount, 3u);

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
