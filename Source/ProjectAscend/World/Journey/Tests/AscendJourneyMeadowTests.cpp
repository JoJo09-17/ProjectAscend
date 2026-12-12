#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/Journey/AscendJourneyTerrain.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyMeadowCoverageTest,"Ascend.World.Journey.MeadowCoverageAndRootPlacement",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyMeadowCoverageTest::RunTest(const FString&)
{
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("JourneyMeadowCoverage")),GetTransientPackage(),true,ERHIFeatureLevel::Num,&Init);
    Context.SetCurrentWorld(World);
    AAscendJourneyTerrain* Terrain=World->SpawnActor<AAscendJourneyTerrain>();
    UAscendJourneyTerrainDefinition* Definition=NewObject<UAscendJourneyTerrainDefinition>(Terrain);
    Definition->TreeBudget=Definition->RockBudget=0;
    Definition->GrassBudget=100000;
    Definition->GrassSpacing=125.f;
    Definition->Palette.GrassMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/UltraStylizedGrass/Meshes/GeometryBased/sm_grass_03.sm_grass_03"));
    Terrain->Definition=Definition;
    bool bValid=TestNotNull(TEXT("Meadow uses actual geometry grass asset"),Definition->Palette.GrassMesh.Get()) &&
        TestTrue(TEXT("Complete fixed chapter can build its meadow"),Terrain->BuildPreview());
    TArray<UHierarchicalInstancedStaticMeshComponent*> Groups; Terrain->GetComponents(Groups);
    UHierarchicalInstancedStaticMeshComponent* Grass=nullptr;
    for(auto* Group:Groups) { if(Group->GetName()==TEXT("Grass")) { Grass=Group; break; } }
    if(bValid && TestNotNull(TEXT("Meadow shares one spatially culled instance batch"),Grass))
    {
        const int32 Count=Grass->GetInstanceCount();
        TestTrue(TEXT("The kilometre-long chapter has a continuous meadow population within its authored cap"),Count>30000 && Count<=Definition->GrassBudget);
        TestFalse(TEXT("Dense grass does not enter distance-field lighting"),Grass->bAffectDistanceFieldLighting);
        TestEqual(TEXT("Decorative grass does not block movement or attacks"),Grass->GetCollisionEnabled(),ECollisionEnabled::NoCollision);
        TArray<int32> LocalCoverage; LocalCoverage.Init(0,Definition->MainPath.Num());
        const auto Bounds=Grass->GetStaticMesh()->GetBounds();
        const FVector NativeRoot(Bounds.Origin.X,Bounds.Origin.Y,Bounds.Origin.Z-Bounds.BoxExtent.Z);
        for(int32 I=0;I<Count;++I)
        {
            FTransform Instance; Grass->GetInstanceTransform(I,Instance,true);
            const FVector Root=Instance.TransformPosition(NativeRoot);
            for(int32 K=0;K<Definition->MainPath.Num();++K)
            { if(FVector::DistSquared2D(Root,Definition->MainPath[K])<FMath::Square(2500.f)) { ++LocalCoverage[K]; } }
            if(I%FMath::Max(1,Count/160)==0)
            {
                FVector Ground;
                if(TestTrue(TEXT("Sampled grass root has real highland support"),Terrain->FindGroundLocation(Root,Ground)))
                { TestTrue(TEXT("Grass roots follow the terrain instead of floating or sinking"),FMath::Abs(Root.Z-Ground.Z+3.f)<1.f); }
                TestTrue(TEXT("Geometry clumps preserve their broad footprint"),Instance.GetScale3D().X*Bounds.BoxExtent.X*2.f>=209.f);
            }
        }
        for(int32 K=0;K<LocalCoverage.Num();++K)
        { TestTrue(FString::Printf(TEXT("Visible meadow exists around route landmark %d, including the far end"),K),LocalCoverage[K]>80); }
    }
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return bValid;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyFullMeadowCoverageTest,"Ascend.World.Journey.FullTerrainMeadowCoverage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyFullMeadowCoverageTest::RunTest(const FString&)
{
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("JourneyFullMeadowCoverage")),GetTransientPackage(),true,ERHIFeatureLevel::Num,&Init);
    Context.SetCurrentWorld(World);
    auto* Terrain=World->SpawnActor<AAscendJourneyTerrain>();
    auto* Definition=NewObject<UAscendJourneyTerrainDefinition>(Terrain);
    TestFalse(TEXT("Existing maps retain their authored coverage mode"),Definition->bFullTerrainGrassCoverage);
    Definition->bFullTerrainGrassCoverage=true;
    Definition->TreeBudget=Definition->RockBudget=0;
    Definition->GrassSpacing=80.f;
    Definition->GrassCoverageWidth=1000.f;
    Definition->MainPath={FVector(-4000,0,0),FVector(4000,0,0)};
    Definition->Branches.Reset(); Definition->Bridges.Reset(); Definition->LandPatches.Reset();
    FAscendJourneyLandPatch Patch; Patch.HalfSize=FVector2D(5000,5000); Patch.Relief=650.f;
    Definition->LandPatches.Add(Patch);
    Definition->DescentWellCenter=FVector2D(2500,-1900); Definition->DescentWellRadius=800.f;
    Definition->GrassBudget=2500000;
    TestTrue(TEXT("Full-terrain budget permits the two-and-a-half-million upper limit"),Definition->IsValidDefinition());
    Definition->GrassBudget=2500001;
    TestFalse(TEXT("The foliage budget remains bounded"),Definition->IsValidDefinition());
    Definition->GrassBudget=100000;
    Definition->Palette.GrassMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/UltraStylizedGrass/Meshes/GeometryBased/sm_grass_03.sm_grass_03"));
    Terrain->Definition=Definition;
    // A real authored footprint crosses a broad-phase cell boundary and lies at negative X.
    auto* Prop=World->SpawnActor<AStaticMeshActor>();
    Prop->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Prop->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Prop->SetActorLocation(FVector(-2200,2400,100)); Prop->SetActorScale3D(FVector(6,6,2));
    Prop->Tags.Add(TEXT("TianqiongProps.v1"));
    bool bValid=TestNotNull(TEXT("Full meadow uses the production grass mesh"),Definition->Palette.GrassMesh.Get()) &&
        TestTrue(TEXT("Small full-coverage terrain builds"),Terrain->BuildPreview());
    TArray<UHierarchicalInstancedStaticMeshComponent*> Groups; Terrain->GetComponents(Groups);
    UHierarchicalInstancedStaticMeshComponent* Grass=nullptr;
    for(auto* Group:Groups) { if(Group->GetName()==TEXT("Grass")) { Grass=Group; break; } }
    if(bValid && TestNotNull(TEXT("Full coverage uses the existing instance batch"),Grass))
    {
        const int32 FullCount=Grass->GetInstanceCount();
        const auto Bounds=Grass->GetStaticMesh()->GetBounds();
        const FVector NativeRoot(Bounds.Origin.X,Bounds.Origin.Y,Bounds.Origin.Z-Bounds.BoxExtent.Z);
        int32 FarWindowCount=0,BlockedFootprintCount=0,DescentWellCount=0,RoadCenterCount=0;
        for(int32 I=0;I<FullCount;++I)
        {
            FTransform Instance; Grass->GetInstanceTransform(I,Instance,true);
            const FVector Root=Instance.TransformPosition(NativeRoot);
            // This unobstructed 24 x 8 m rectangle is well beyond the 10 m route band.
            // At 80 cm spacing all 30 x 10 cells must contain a rooted grass instance.
            if(Root.X>=-1200 && Root.X<1200 && Root.Y>=2400 && Root.Y<3200) { ++FarWindowCount; }
            if(FMath::Abs(Root.X+2200)<360 && FMath::Abs(Root.Y-2400)<360) { ++BlockedFootprintCount; }
            if(FVector2D::DistSquared(FVector2D(Root),Definition->DescentWellCenter)<FMath::Square(800.f)) { ++DescentWellCount; }
            if(FMath::Abs(Root.Y)<150.f && FMath::Abs(Root.X)<3900.f) { ++RoadCenterCount; }
            if(I%FMath::Max(1,FullCount/80)==0)
            {
                FVector Ground;
                if(TestTrue(TEXT("Full-terrain grass has actual ground support"),Terrain->FindGroundLocation(Root,Ground)))
                { TestTrue(TEXT("Full-terrain roots follow the rendered terrain triangles"),FMath::Abs(Root.Z-Ground.Z+3.f)<1.f); }
            }
        }
        TestTrue(TEXT("Full meadow fills the available small terrain without forcing the entire budget"),FullCount>8000 && FullCount<Definition->GrassBudget);
        TestEqual(TEXT("Every far-from-road cell is planted without patch thinning"),FarWindowCount,300);
        TestEqual(TEXT("Spatially indexed authored prop footprint stays empty"),BlockedFootprintCount,0);
        TestEqual(TEXT("The descent opening stays empty"),DescentWellCount,0);
        TestEqual(TEXT("The playable road center stays empty"),RoadCenterCount,0);
        FTransform First; Grass->GetInstanceTransform(0,First,true);
        Terrain->ClearPreview();
        TestEqual(TEXT("Clear releases the whole meadow"),Grass->GetInstanceCount(),0);
        Definition->GrassCoverageWidth=12000.f;
        TestTrue(TEXT("Full meadow rebuilds after clearing"),Terrain->BuildPreview());
        TestEqual(TEXT("The route coverage width does not alter full-terrain population"),Grass->GetInstanceCount(),FullCount);
        FTransform RebuiltFirst; Grass->GetInstanceTransform(0,RebuiltFirst,true);
        TestTrue(TEXT("Seeded rebuilding preserves the grass placement"),First.Equals(RebuiltFirst,.01f));
        Definition->GrassBudget=512;
        TestTrue(TEXT("A deliberately small budget still builds"),Terrain->BuildPreview());
        TestEqual(TEXT("Limited full-terrain coverage respects the budget"),Grass->GetInstanceCount(),512);
        int32 Quadrants[4]={0,0,0,0},FarCount=0;
        for(int32 I=0;I<Grass->GetInstanceCount();++I)
        {
            FTransform Instance; Grass->GetInstanceTransform(I,Instance,true);
            const FVector Root=Instance.TransformPosition(NativeRoot);
            ++Quadrants[(Root.X>=0 ? 1:0)+(Root.Y>=0 ? 2:0)];
            if(FMath::Abs(Root.Y)>2000.f) { ++FarCount; }
        }
        for(int32 I=0;I<4;++I)
        { TestTrue(FString::Printf(TEXT("Limited budget covers terrain quadrant %d"),I),Quadrants[I]>60 && Quadrants[I]<200); }
        TestTrue(TEXT("Limited budget still populates distant hills"),FarCount>120);
    }
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return bValid;
}
#endif
