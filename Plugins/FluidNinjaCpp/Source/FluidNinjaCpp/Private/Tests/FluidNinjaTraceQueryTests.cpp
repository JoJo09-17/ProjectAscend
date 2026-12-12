#include "FluidNinjaTraceQuery.h"
#include "FluidNinjaCppComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFluidNinjaTraceQueryTest, "FluidNinja.Optimization.TraceQueryLifetime", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFluidNinjaTraceQueryTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("NinjaQueryTest")));
    UWorld* OtherWorld = UWorld::CreateWorld(EWorldType::Game, false, MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("NinjaQueryOther")));
    AActor* Owner = World->SpawnActor<AActor>();
    auto* Component = NewObject<UFluidNinjaCppComponent>(Owner);
    AActor* Neighbor = World->SpawnActor<AActor>();
    auto* NeighborComponent = NewObject<UFluidNinjaCppComponent>(Neighbor);
    AActor* OrdinaryActor = World->SpawnActor<AActor>();
    auto* OtherComponent = NewObject<UFluidNinjaCppComponent>(OtherWorld->SpawnActor<AActor>());
    IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("FluidNinja.OptimizeTraceQueries"));
    const int32 Original = CVar->GetInt();
    auto Query = [&](UFluidNinjaCppComponent* C, bool Surface, int32 Mode)
    {
        CVar->Set(Mode, ECVF_SetByCode);
        FCollisionQueryParams Q;
        FFluidNinjaTraceQueryScope::AddIgnoredContainers(C, Surface, Q);
        return Q.GetIgnoredSourceObjects();
    };
    auto Legacy = Query(Component, false, 0);
    TestEqual(TEXT("Legacy finds unregistered owned fluid component, not ordinary actors or other worlds"), Legacy.Num(), 1);
    TestTrue(TEXT("Unscoped optimized calls retain original exclusions"), Legacy == Query(Component, false, 1));
    {
        FFluidNinjaTraceQueryScope Scope(Component);
        TestTrue(TEXT("First query matches legacy"), Legacy == Query(Component, false, 1));
        TestTrue(TEXT("Repeated sample query matches legacy"), Legacy == Query(Component, false, 1));
        TestEqual(TEXT("Surface-only query needs no world exclusions"), Query(Component, true, 1).Num(), 0);
        TestTrue(TEXT("Legacy surface path preserved for A/B"), Legacy == Query(Component, true, 0));
        {
            FFluidNinjaTraceQueryScope Nested(OtherComponent);
            TestEqual(TEXT("Nested world isolated"), Query(OtherComponent, false, 1).Num(), 0);
            TestTrue(TEXT("Different component inside scope falls back safely"), Legacy == Query(Component, false, 1));
        }
        TestTrue(TEXT("Outer scope restored"), Legacy == Query(Component, false, 1));
    }
    auto* AddedComponent = NewObject<UFluidNinjaCppComponent>(OrdinaryActor);
    {
        FFluidNinjaTraceQueryScope NextSample(Component);
        const auto Expected = Query(Component, false, 0);
        TestEqual(TEXT("Dynamic attachment visible in next sample in same frame"), Expected.Num(), 2);
        TestTrue(TEXT("No frame-level stale cache after attachment"), Expected == Query(Component, false, 1));
    }
    AddedComponent->DestroyComponent();
    NeighborComponent->DestroyComponent();
    {
        FFluidNinjaTraceQueryScope NextSample(Component);
        TestEqual(TEXT("Removed components disappear without waiting a frame"), Query(Component, false, 1).Num(), 0);
    }
    AActor* Spawned = World->SpawnActor<AActor>();
    NewObject<UFluidNinjaCppComponent>(Spawned);
    TestEqual(TEXT("External unscoped injection sees spawn immediately"), Query(Component, false, 1).Num(), 1);
    Spawned->Destroy();
    TestEqual(TEXT("External unscoped injection sees destruction immediately"), Query(Component, false, 1).Num(), 0);
    CVar->Set(Original, ECVF_SetByCode);
    OtherWorld->DestroyWorld(false);
    World->DestroyWorld(false);
    return true;
}
#endif
