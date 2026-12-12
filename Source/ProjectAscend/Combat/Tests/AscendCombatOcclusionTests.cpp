#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCombatOcclusionTest, "Ascend.Combat.Targeting.VisualOcclusion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendCombatOcclusionTest::RunTest(const FString&)
{
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false,
		MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("VisualOcclusionWorld")), GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	auto AddSurface = [World](float X, ECollisionChannel Type, ECollisionResponse Visibility)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
		Actor->SetRootComponent(Box);
		Box->SetBoxExtent(FVector(10, 100, 100));
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionObjectType(Type);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, Visibility);
		Box->RegisterComponent();
		Actor->SetActorLocation(FVector(X, 0, 0));
		return Actor;
	};
	const FVector Start(0, 0, 0), End(300, 0, 0);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendVisualOcclusionTest), false);
	FCollisionObjectQueryParams Static(ECC_WorldStatic);
	AActor* Effect = AddSurface(100, ECC_WorldStatic, ECR_Ignore);
	FHitResult RawHit;
	TestTrue(TEXT("Object query sees a queryable visual surface"),
		World->LineTraceSingleByObjectType(RawHit, Start, End, Static, Query));
	TestEqual(TEXT("The visual surface is the raw hit"), RawHit.GetActor(), Effect);
	TestFalse(TEXT("Visual surface does not block target selection"),
		FAscendCombatOcclusion::IsBlocked(World, Start, End, Static, Query));
	AddSurface(200, ECC_WorldStatic, ECR_Block);
	TestTrue(TEXT("Wall behind the effect still blocks target selection"),
		FAscendCombatOcclusion::IsBlocked(World, Start, End, Static, Query));
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
