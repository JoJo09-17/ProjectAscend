#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/Journey/AscendJourneyTerrain.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"

namespace JourneyTerrainTests
{
struct FScope
{
    UWorld* World=nullptr;
    AAscendJourneyTerrain* Terrain=nullptr;
    UAscendJourneyTerrainDefinition* Definition=nullptr;
    FScope()
    {
        FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("FixedJourneyTerrain")),GetTransientPackage(),true,ERHIFeatureLevel::Num,&Init);
        Context.SetCurrentWorld(World);
        Terrain=World->SpawnActor<AAscendJourneyTerrain>();
        Definition=NewObject<UAscendJourneyTerrainDefinition>(Terrain);
        Definition->TreeBudget=Definition->GrassBudget=Definition->RockBudget=0;
        Terrain->Definition=Definition;
    }
    ~FScope() { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
    bool Ray(FVector Point,FHitResult& Hit) const
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(JourneyActualFloor),true);
        return World->LineTraceSingleByChannel(Hit,Point+FVector(0,0,200),Point-FVector(0,0,15000),ECC_Visibility,Query);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyRouteTest,"Ascend.World.Journey.ContinuousFixedRouteAndActualGround",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyRouteTest::RunTest(const FString&)
{
    using namespace JourneyTerrainTests;
    FScope S;
    if(!TestTrue(TEXT("Default terrain definition is valid"),S.Definition->IsValidDefinition()) || !TestTrue(TEXT("Fixed highlands build"),S.Terrain->BuildPreview())) { return false; }
    const float Length=S.Definition->GetMainPathLength();
    TestTrue(TEXT("Authored main road is approximately 105000 centimeters"),Length>100000.f && Length<110000.f);
    TestTrue(TEXT("Walking at Saber speed 550 takes three to five minutes"),Length/550.f>180.f && Length/550.f<300.f);
    const auto Path=S.Terrain->GetMainPathWorld();
    TestEqual(TEXT("All seven ordered chapter landmarks remain in the main route"),Path.Num(),7);
    int32 Checked=0;
    const auto CheckTrail=[&](const TArray<FVector>& Points)
    {
        for(int32 I=1;I<Points.Num();++I)
        {
            const int32 Steps=FMath::CeilToInt(FVector::Distance(Points[I-1],Points[I])/200.f);
            for(int32 K=0;K<=Steps;++K)
            {
                const FVector P=FMath::Lerp(Points[I-1],Points[I],K/static_cast<float>(Steps)); FVector Floor;
                if(!TestTrue(FString::Printf(TEXT("Continuous walkable trail at %s"),*P.ToString()),S.Terrain->FindGroundLocation(P,Floor))) { return false; }
                if(K%8==0 || K==Steps)
                {
                    FHitResult Hit;
                    if(!TestTrue(FString::Printf(TEXT("Actual visible terrain/bridge collision beneath %s"),*Floor.ToString()),S.Ray(Floor,Hit))) { return false; }
                    if(!TestTrue(TEXT("Ground query agrees with the real physics surface"),FMath::Abs(Hit.ImpactPoint.Z-Floor.Z)<12.f)) { return false; }
                    ++Checked;
                }
            }
        }
        return true;
    };
    if(!CheckTrail(Path)) { return false; }
    for(const auto& Branch:S.Definition->Branches) { if(!CheckTrail(Branch.Points)) { return false; } }
    TestTrue(TEXT("Ground validation sampled actual collision along the full chapter and side roads"),Checked>70);
    TestFalse(TEXT("Descent well is a real opening, not a painted solid floor"),S.Terrain->IsWalkableLocation(FVector(S.Definition->DescentWellCenter,0)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyBridgeTest,"Ascend.World.Journey.BridgeDecksRailsAndCloudGaps",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyBridgeTest::RunTest(const FString&)
{
    using namespace JourneyTerrainTests;
    FScope S; if(!TestTrue(TEXT("Bridge scene builds"),S.Terrain->BuildPreview())) { return false; }
    TArray<UProceduralMeshComponent*> BridgeComponents; S.Terrain->GetComponents(BridgeComponents);
    UProceduralMeshComponent* Highland=nullptr;
    for(UProceduralMeshComponent* Component:BridgeComponents)
    { if(Component->GetName()==TEXT("WalkableHighlands")) { Highland=Component; break; } }
    if(!TestNotNull(TEXT("Bridge banks use actual highland geometry"),Highland)) { return false; }
    for(UProceduralMeshComponent* Component:BridgeComponents) if(Component->GetName().Contains(TEXT("PhysicalBridge")))
    {
        const FProcMeshSection* DeckSection=Component->GetProcMeshSection(0),*RailSection=Component->GetProcMeshSection(1);
        TestTrue(TEXT("Collision deck does not cover the actual bridge art"),DeckSection && !DeckSection->bSectionVisible && DeckSection->bEnableCollision);
        TestTrue(TEXT("Bridge rails remain visible and physical"),RailSection && RailSection->bSectionVisible && RailSection->bEnableCollision);
    }
    for(const auto& Bridge:S.Definition->Bridges)
    {
        const FVector Forward=(Bridge.End-Bridge.Start).GetSafeNormal2D();
        for(const FVector Approach:{Bridge.Start+Forward*500.f,Bridge.End-Forward*500.f})
        {
            FVector Bank; FHitResult BankHit;
            if(!TestTrue(TEXT("Both bridge bank overlaps have a ground query"),S.Terrain->FindGroundLocation(Approach,Bank)) ||
                !TestTrue(TEXT("Both bridge bank overlaps have actual collision"),S.Ray(Bank,BankHit))) { return false; }
            if(!TestTrue(TEXT("Bridge bank query selects the upper land/deck surface"),FMath::Abs(Bank.Z-BankHit.ImpactPoint.Z)<12.f)) { return false; }
        }
        for(const bool bAtStart:{true,false})
        {
            float PreviousHeight=0.f; bool bPrevious=false;
            // Sweep across the actual 700 cm land/deck boundary in both directions.
            // Matching an isolated floor query is insufficient if the bank itself is a tall step.
            for(int32 Distance=450;Distance<=950;Distance+=25)
            {
                const FVector Point=bAtStart ? Bridge.Start+Forward*Distance:Bridge.End-Forward*Distance;
                FVector Surface; FHitResult SurfaceHit;
                if(!TestTrue(TEXT("Bank transition has a walkable surface"),S.Terrain->FindGroundLocation(Point,Surface)) ||
                    !TestTrue(TEXT("Bank transition has actual physics"),S.Ray(Surface,SurfaceHit))) { return false; }
                if(bPrevious && !TestTrue(TEXT("The bank/deck seam has no step that blocks normal walking"),
                    FMath::Abs(SurfaceHit.ImpactPoint.Z-PreviousHeight)<12.f)) { return false; }
                FHitResult BankHit;
                FCollisionQueryParams BankQuery(SCENE_QUERY_STAT(JourneyBridgeBankClearance),true);
                if(Highland->LineTraceComponent(BankHit,Surface+FVector(0,0,100),Surface-FVector(0,0,300),BankQuery))
                {
                    float T=Distance/FVector::Dist2D(Bridge.Start,Bridge.End);
                    if(!bAtStart) { T=1.f-T; }
                    const float DeckHeight=FMath::Lerp(Bridge.Start.Z,Bridge.End.Z,T)-Bridge.Sag*FMath::Sin(T*PI);
                    if(!TestTrue(TEXT("The underlying meadow stays visibly below the bridge deck"),BankHit.ImpactPoint.Z<DeckHeight-8.f)) { return false; }
                }
                PreviousHeight=SurfaceHit.ImpactPoint.Z; bPrevious=true;
            }
        }
        const FVector Mid=(Bridge.Start+Bridge.End)*.5;
        const FVector Side=FVector::CrossProduct(FVector::UpVector,(Bridge.End-Bridge.Start).GetSafeNormal2D());
        FVector Deck;
        TestTrue(TEXT("Bridge middle has an explicit walkable deck"),S.Terrain->FindGroundLocation(Mid,Deck));
        FHitResult Hit;
        if(TestTrue(TEXT("Bridge deck has real physics collision"),S.Ray(Deck,Hit)))
        { TestTrue(TEXT("Deck collision belongs to bridge geometry, not an invisible ground plane"),Hit.GetComponent()->GetName().Contains(TEXT("PhysicalBridge"))); }
        const FVector Gap=Mid+Side*(Bridge.Width*.5f+1600.f);
        TestFalse(TEXT("Cloud beside the bridge is not walkable"),S.Terrain->IsWalkableLocation(Gap));
        TestFalse(TEXT("No hidden full-map collision plane spans the cloud gap"),S.Ray(Gap,Hit));
        const FVector Rail=Deck+Side*(Bridge.Width*.5f-12.f)+FVector(0,0,Bridge.RailHeight);
        if(TestTrue(TEXT("A physical railing exists beside the bridge approach"),S.Ray(Rail,Hit)))
        { TestTrue(TEXT("The railing blocks above the deck, not merely the deck underneath"),Hit.ImpactPoint.Z>Deck.Z+80.f); }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyBudgetTest,"Ascend.World.Journey.RebuildAndInstancingStayBounded",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyBudgetTest::RunTest(const FString&)
{
    using namespace JourneyTerrainTests;
    FScope S;
    S.Definition->TreeBudget=3; S.Definition->GrassBudget=12; S.Definition->RockBudget=4;
    S.Definition->Palette.TreeMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/ArtAsset/Scene/Foliage/SM_SkyCity_Tree.SM_SkyCity_Tree"));
    S.Definition->Palette.GrassMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/ArtAsset/Scene/Foliage/SM_SkyCity_Grass.SM_SkyCity_Grass"));
    TestTrue(TEXT("Instanced scene builds"),S.Terrain->BuildPreview());
    const int32 Instances=S.Terrain->GetVegetationInstanceCount(),Triangles=S.Terrain->GetTerrainTriangleCount();
    TArray<UProceduralMeshComponent*> Before; S.Terrain->GetComponents(Before);
    for(UProceduralMeshComponent* Component:Before)
    {
        if(Component->GetName()!=TEXT("WalkableHighlands") && Component->GetName()!=TEXT("JourneyTrails")) { continue; }
        const FProcMeshSection* Surface=Component->GetProcMeshSection(0);
        if(!TestNotNull(TEXT("Highland and road surfaces contain renderable geometry"),Surface)) { return false; }
        for(int32 I=0;I+2<Surface->ProcIndexBuffer.Num();I+=3)
        {
            const FProcMeshVertex& A=Surface->ProcVertexBuffer[Surface->ProcIndexBuffer[I]];
            const FProcMeshVertex& B=Surface->ProcVertexBuffer[Surface->ProcIndexBuffer[I+1]];
            const FProcMeshVertex& C=Surface->ProcVertexBuffer[Surface->ProcIndexBuffer[I+2]];
            if(!TestTrue(TEXT("Terrain and roads face upward with clockwise render winding"),
                A.Normal.Z>0.f && FVector::DotProduct(FVector::CrossProduct(B.Position-A.Position,C.Position-A.Position),A.Normal)<0.f)) { return false; }
        }
    }
    TestTrue(TEXT("Actual vegetation assets populate finite HISM instances"),Instances>0 && Instances<=15);
    TestEqual(TEXT("Only six procedural components serve the complete terrain"),Before.Num(),6);
    TestTrue(TEXT("Terrain geometry has a finite triangle budget"),Triangles>1000 && Triangles<160000);
    TestTrue(TEXT("Repeat preview builds succeed"),S.Terrain->BuildPreview());
    TArray<UProceduralMeshComponent*> After; S.Terrain->GetComponents(After);
    TestEqual(TEXT("Rebuilding does not accumulate procedural components"),After.Num(),Before.Num());
    TestEqual(TEXT("Rebuilding does not accumulate grass or trees"),S.Terrain->GetVegetationInstanceCount(),Instances);
    TestEqual(TEXT("Fixed seed rebuild retains geometry"),S.Terrain->GetTerrainTriangleCount(),Triangles);
    S.Definition->GrassBudget=150001;
    TestFalse(TEXT("Over-budget authored terrain is rejected"),S.Definition->IsValidDefinition());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyMeadowTest,"Ascend.World.Journey.ClippedMeadowSurfaceAndSoftTrailEdges",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyMeadowTest::RunTest(const FString&)
{
    using namespace JourneyTerrainTests;
    FScope S;
    if(!TestTrue(TEXT("Refined meadow builds"),S.Terrain->BuildPreview())) { return false; }
    TArray<UProceduralMeshComponent*> Components; S.Terrain->GetComponents(Components);
    int32 Checked=0; bool bRoadCenter=false,bRoadBlend=false,bClearingFade=false;
    float MinHeight=MAX_flt,MaxHeight=-MAX_flt;
    for(UProceduralMeshComponent* Component:Components)
    {
        const FProcMeshSection* Section=Component->GetProcMeshSection(0);
        if(!Section) { continue; }
        if(Component->GetName()==TEXT("WalkableHighlands"))
        {
            // Sample across the entire rendered surface, including clipped outer cells, instead
            // of validating only a separately computed ideal centerline.
            for(int32 I=0;I+2<Section->ProcIndexBuffer.Num();I+=291)
            {
                const FVector A=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I]].Position;
                const FVector B=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I+1]].Position;
                const FVector C=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I+2]].Position;
                const FVector Point=(A+B+C)/3.f;
                FVector Ground;
                if(!TestTrue(TEXT("Rendered meadow triangle has a matching query cell"),S.Terrain->FindGroundLocation(Point,Ground))) { return false; }
                // A bridge may overlap a bank and correctly take precedence in public queries.
                if(FMath::Abs(Point.Z-Ground.Z)>12.f) { continue; }
                FHitResult Hit;
                if(!TestTrue(TEXT("Meadow triangle has real collision"),S.Ray(Point,Hit))) { return false; }
                if(!TestTrue(TEXT("Clipped heightfield query and physical triangle agree"),FMath::Abs(Point.Z-Hit.ImpactPoint.Z)<12.f)) { return false; }
                ++Checked;
                if(Point.X>6000.f && Point.X<10000.f)
                { MinHeight=FMath::Min(MinHeight,static_cast<float>(Point.Z)); MaxHeight=FMath::Max(MaxHeight,static_cast<float>(Point.Z)); }
            }
        }
        if(Component->GetName()==TEXT("JourneyTrails"))
        {
            TArray<bool> MainNodesCovered; MainNodesCovered.Init(false,S.Definition->MainPath.Num());
            for(const auto& Vertex:Section->ProcVertexBuffer)
            { bRoadCenter|=Vertex.Color.A==255; bRoadBlend|=Vertex.Color.A==0; bClearingFade|=Vertex.Color.A>0 && Vertex.Color.A<255; }
            for(int32 I=0;I+2<Section->ProcIndexBuffer.Num();I+=3)
            {
                const FVector A=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I]].Position;
                const FVector B=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I+1]].Position;
                const FVector C=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I+2]].Position;
                const FVector Center=(A+B+C)/3.f;
                const FVector2D AB(B-A),AC(C-A);
                const double Area=FVector2D::CrossProduct(AB,AC);
                if(FMath::Abs(Area)>1.) for(int32 Node=0;Node<S.Definition->MainPath.Num();++Node)
                {
                    const FVector2D AP(S.Definition->MainPath[Node]-A);
                    const double U=FVector2D::CrossProduct(AP,AC)/Area,V=FVector2D::CrossProduct(AB,AP)/Area;
                    MainNodesCovered[Node]=MainNodesCovered[Node] || (U>=-.0001 && V>=-.0001 && U+V<=1.0001);
                }
                for(const auto& Bridge:S.Definition->Bridges)
                {
                    const FVector Forward=(Bridge.End-Bridge.Start).GetSafeNormal2D();
                    const float Along=FVector::DotProduct(Center-Bridge.Start,Forward);
                    const float Across=FMath::Abs(FVector::DotProduct(Center-Bridge.Start,FVector::CrossProduct(FVector::UpVector,Forward)));
                    if(!TestFalse(TEXT("No soil triangle covers the visible stone bridge deck"),
                        Along>0.1f && Along<FVector::Dist2D(Bridge.Start,Bridge.End)-.1f && Across<Bridge.Width*.5f-.1f)) { return false; }
                }
            }
            for(bool bCovered:MainNodesCovered)
            { TestTrue(TEXT("The main trail remains continuous through every route node"),bCovered); }
        }
    }
    TestTrue(TEXT("Actual ground was checked at more than one hundred dispersed points"),Checked>100);
    TestTrue(TEXT("Grass slopes have visible relief away from the safe trail"),MaxHeight-MinHeight>180.f);
    TestTrue(TEXT("Trail exposes a solid center and meadow-blended edge to the material"),bRoadCenter && bRoadBlend);
    TestTrue(TEXT("Branch ends retain a soft longitudinal fade"),bClearingFade);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyTideEntryTest,"Ascend.World.Journey.MirrorTideOnlyEntryIsPlayable",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyTideEntryTest::RunTest(const FString&)
{
    using namespace JourneyTerrainTests;
    FScope S; S.Definition->bMirrorTideEntry=true;
    if(!TestTrue(TEXT("Separate MirrorTide terrain builds"),S.Terrain->BuildPreview())) { return false; }
    FVector Floor;
    TestTrue(TEXT("Arrival and return interaction have a flat physical landing"),S.Terrain->FindGroundLocation(FVector::ZeroVector,Floor));
    FHitResult Hit; TestTrue(TEXT("Entry platform is physically supported"),S.Ray(FVector(400,0,0),Hit));
    TestFalse(TEXT("Distant lake and waterfalls do not unlock the unfinished water region"),S.Terrain->IsWalkableLocation(FVector(22000,5000,0)));
    TestFalse(TEXT("Decorative water has no hidden walkable collision"),S.Ray(FVector(22000,-5000,0),Hit));
    TestEqual(TEXT("Mirror entry exposes only its short landing route"),S.Terrain->GetMainPathWorld().Num(),2);
    TArray<UProceduralMeshComponent*> TideComponents; S.Terrain->GetComponents(TideComponents);
    for(UProceduralMeshComponent* Component:TideComponents) if(Component->GetName().Contains(TEXT("CloudSeaVisualOnly")))
    {
        const FProcMeshSection* Falls=Component->GetProcMeshSection(0);
        if(TestNotNull(TEXT("Distant waterfalls contain renderable geometry"),Falls))
        {
            for(int32 I=0;I<Falls->ProcVertexBuffer.Num();I+=4)
            {
                TestTrue(TEXT("Waterfall material receives top-to-bottom unit UVs"),
                    Falls->ProcVertexBuffer[I].UV0.Equals(FVector2D(0,0)) && Falls->ProcVertexBuffer[I+1].UV0.Equals(FVector2D(0,1)) &&
                    Falls->ProcVertexBuffer[I+2].UV0.Equals(FVector2D(1,1)) && Falls->ProcVertexBuffer[I+3].UV0.Equals(FVector2D(1,0)));
            }
        }
    }
    return true;
}
#endif
