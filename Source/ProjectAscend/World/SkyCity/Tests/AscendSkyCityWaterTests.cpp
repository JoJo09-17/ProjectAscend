#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

namespace SkyGardenMesh
{
UStaticMesh* WaterMesh(UObject* Owner,const TArray<FVector>& Vertices,const TArray<int32>& Indices,FVector2D Center,FVector2D Size,UMaterialInterface* Material);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSkyWaterUVTest,"Ascend.World.SkyCity.WaterContactUV",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSkyWaterUVTest::RunTest(const FString&)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("SkyWaterUVTest")),nullptr,true,ERHIFeatureLevel::Num,&Init);
    AActor* Owner=World->SpawnActor<AActor>();
    // A triangular shoreline makes the bounding-box false positive observable.
    UStaticMesh* Mesh=SkyGardenMesh::WaterMesh(Owner,{{-100,-100,0},{100,-100,0},{-100,100,0}},{0,1,2},FVector2D::ZeroVector,FVector2D(200),nullptr);
    auto* Surface=NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Surface);Surface->SetStaticMesh(Mesh);
    Surface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Surface->RegisterComponent();Surface->SetWorldScale3D(FVector(7,3,1));
    Surface->SetWorldLocation(FVector(2300,-4100,3686));
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SkyWaterUVTest),true);Query.bReturnFaceIndex=true;
    auto Trace=[&](FVector Local,FHitResult& Hit)
    {
        FVector P=Surface->GetComponentTransform().TransformPosition(Local);
        return Surface->LineTraceComponent(Hit,P+FVector(0,0,500),P-FVector(0,0,500),Query);
    };
    TestTrue(TEXT("Runtime water retains CPU geometry"),Mesh->bAllowCPUAccess);
    for(FVector Local:{FVector(-25,-25,0),FVector(20,-35,0)})
    {
        FHitResult Hit;FVector2D UV;
        TestTrue(TEXT("Contact hits actual water triangle"),Trace(Local,Hit));
        TestTrue(TEXT("Contact has a collision UV"),UGameplayStatics::FindCollisionUV(Hit,0,UV));
        // This is the authored M_NinjaOutput_WorldSpaceGeneric shader's mapping:
        // (WorldXY - (TraceMeshPosXY - TraceMeshSizeXY * 50)) / (TraceMeshSizeXY * 100).
        const FVector WorldPoint=Surface->GetComponentTransform().TransformPosition(Local);
        const FVector Offset=WorldPoint-Surface->GetComponentLocation(),Scale=Surface->GetComponentScale();
        const FVector2D ShaderUV(Offset.X/(Scale.X*100)+.5,Offset.Y/(Scale.Y*100)+.5);
        TestTrue(TEXT("Collision UV matches the authored water shader at scaled elevated positions"),UV.Equals(ShaderUV,.001));
    }
    FHitResult DryHit;
    TestFalse(TEXT("Dry corner of water bounds is not a water contact"),Trace(FVector(35,35,0),DryHit));
    World->DestroyWorld(false);
    return true;
}
#endif
