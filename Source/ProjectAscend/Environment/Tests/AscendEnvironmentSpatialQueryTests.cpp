#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Environment/AscendWindContact.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindNinjaBridge.h"

namespace
{
struct FEnvironmentQueryWorld
{
 UWorld* World;
 UAscendEnvironmentSubsystem* Environment;
 UAscendEnvironmentProfile* Profile;
 FEnvironmentQueryWorld()
 {
  FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
  World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("EnvironmentQueryTest")),GetTransientPackage());
  Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
  Profile=NewObject<UAscendEnvironmentProfile>(World);
  Profile->CellSize=100; Profile->FireHeatPerSecond=1; Profile->WaterPerSecond=1;
  Profile->IgnitionHeat=.5f; Profile->CoolingPerSecond=0; Profile->DryingPerSecond=0;
  Profile->bEnableFireSpread=false;
  Environment=World->GetSubsystem<UAscendEnvironmentSubsystem>();
  Environment->SetProfile(Profile);
 }
 ~FEnvironmentQueryWorld()
 {
  World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
 }
 UInstancedStaticMeshComponent* AddGrass(UStaticMesh* Mesh)
 {
  AActor* Actor=World->SpawnActor<AActor>();
  auto* Grass=NewObject<UInstancedStaticMeshComponent>(Actor);
  Actor->AddInstanceComponent(Grass); Actor->SetRootComponent(Grass);
  Grass->ComponentTags.Add(TEXT("AscendCombustible"));
  Grass->SetMobility(EComponentMobility::Movable);
  Grass->SetStaticMesh(Mesh); Grass->RegisterComponent();
  return Grass;
 }
 void Start() { Environment->OnWorldBeginPlay(*World); }
 float Heat(FVector Position) const { return Environment->GetBurnState(Position).Heat; }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnvironmentSpatialGeometryTest,"Ascend.Environment.SpatialQuery.Geometry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendEnvironmentSpatialGeometryTest::RunTest(const FString&)
{
 FEnvironmentQueryWorld Fixture;
 auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
 if (!TestNotNull(TEXT("Engine cube is available"),Cube)) return false;
 auto* Grass=Fixture.AddGrass(Cube);
 const FVector SphereRoot(-225,-125,0),BoxRoot(250,250,0),ArcRoot(1110,1000,0);
 Grass->AddInstance(FTransform(FQuat::Identity,SphereRoot,FVector(1,1,10)),true);
 Grass->AddInstance(FTransform(FQuat::Identity,BoxRoot,FVector(1,1,10)),true);
 Grass->AddInstance(FTransform(ArcRoot),true);
 const FVector BoundaryRoot(-100,-100,0),OutsideSphere(-100,-110,0);
 Grass->AddInstance(FTransform(BoundaryRoot),true);
 Grass->AddInstance(FTransform(OutsideSphere),true);
 // Populate enough distant columns to exercise both sparse iteration and direct grid lookup.
 for (int32 I=0;I<30;++I) Grass->AddInstance(FTransform(FVector(5000+I*100,5000,0)),true);
 Fixture.Start();
 auto* E=Fixture.Environment;
 E->ApplyElement(SphereRoot+FVector(0,0,350),10,EAscendElement::Fire,.2f);
 TestEqual(TEXT("Sphere hits a tall stem several Z cells above its root"),Fixture.Heat(SphereRoot),.2f);
 E->ApplyElement(SphereRoot+FVector(0,0,350),10,EAscendElement::Water,.1f);
 TestEqual(TEXT("Water uses the same tall-stem candidates"),E->GetBurnState(SphereRoot).Wetness,.1f);
 const FTransform BoxFrom(BoxRoot+FVector(-10,0,350)),BoxTo(BoxRoot+FVector(10,0,350));
 E->ApplyElementBoxSweep(BoxFrom,BoxTo,FVector(5),EAscendElement::Fire,.2f);
 TestEqual(TEXT("Blade hits upper stem when the root is outside the blade AABB"),Fixture.Heat(BoxRoot),.2f);
 // At +/-45 degrees the endpoint boxes end before X=110; only an interior pose reaches this root.
 const FTransform ArcFrom(FRotator(0,-45,0),FVector(1000,1000,0));
 const FTransform ArcTo(FRotator(0,45,0),FVector(1000,1000,0));
 E->ApplyElementBoxSweep(ArcFrom,ArcTo,FVector(120,3,3),EAscendElement::Fire,.2f);
 TestEqual(TEXT("Rotation-only swing includes the interior arc beyond endpoint bounds"),Fixture.Heat(ArcRoot),.2f);
 E->ApplyElement(FVector(-90,-100,0),10,EAscendElement::Fire,.2f);
 TestEqual(TEXT("Negative grid boundary remains inclusive"),Fixture.Heat(BoundaryRoot),.2f);
 TestEqual(TEXT("AABB corner outside the sphere stays cold"),Fixture.Heat(OutsideSphere),0.f);
 TestEqual(TEXT("Distant occupied columns stay cold"),Fixture.Heat(FVector(5000,5000,0)),0.f);
 E->ApplyElement(FVector::ZeroVector,2000,EAscendElement::Water,.1f);
 TestEqual(TEXT("Wide query also visits occupied columns inside the shape"),E->GetBurnState(BoundaryRoot).Wetness,.1f);
 TestEqual(TEXT("Wide query excludes distant occupied columns"),E->GetBurnState(FVector(5000,5000,0)).Wetness,0.f);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnvironmentSpatialExposureTest,"Ascend.Environment.SpatialQuery.Exposure",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendEnvironmentSpatialExposureTest::RunTest(const FString&)
{
 FEnvironmentQueryWorld Fixture;
 auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
 if (!TestNotNull(TEXT("Engine plane is available"),Plane)) return false;
 auto* Grass=Fixture.AddGrass(Plane);
 const FVector First(20,20,0),Second(30,20,0),Neighbor(20,80,0);
 Grass->AddInstance(FTransform(First),true);
 Grass->AddInstance(FTransform(Second),true);
 Grass->AddInstance(FTransform(Neighbor),true);
 Fixture.Start();
 auto* E=Fixture.Environment;
 E->RegisterFuelAt(First);
 E->ApplyElementBoxSweep(FTransform(FVector(0,20,0)),FTransform(FVector(60,20,0)),FVector(10,3,3),EAscendElement::Fire,.2f);
 TestEqual(TEXT("Several hit instances and manual fuel in one cell receive one shared exposure"),Fixture.Heat(First),.2f);
 E->Tick(.1f);
 TestEqual(TEXT("Multiple intersecting sweep samples do not ignite the first instance twice"),Grass->PerInstanceSMCustomData[6],0.f);
 TestEqual(TEXT("Multiple intersecting sweep samples do not ignite the second instance twice"),Grass->PerInstanceSMCustomData[14],0.f);
 TestEqual(TEXT("An untouched instance in the same cell remains unburned"),Grass->PerInstanceSMCustomData[22],0.f);
 TestEqual(TEXT("Subthreshold query creates no scene effects"),E->GetSceneCanvasCount(),0);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnvironmentSpatialRefreshTest,"Ascend.Environment.SpatialQuery.Refresh",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendEnvironmentSpatialRefreshTest::RunTest(const FString&)
{
 FEnvironmentQueryWorld Fixture;
 auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
 if (!TestNotNull(TEXT("Engine plane is available"),Plane)) return false;
 auto* Grass=Fixture.AddGrass(Plane);
 const FVector OldRoot(10,10,0),MovedRoot(1010,10,0),SecondRoot(1210,10,0),SurvivorRoot(1410,10,0);
 Grass->AddInstance(FTransform(OldRoot),true);
 Grass->AddInstance(FTransform(FVector(210,10,0)),true);
 Grass->AddInstance(FTransform(FVector(410,10,0)),true);
 Fixture.Start();
 auto* E=Fixture.Environment;
 E->ApplyElement(OldRoot,2,EAscendElement::Fire,.2f);
 Grass->SetWorldLocation(FVector(1000,0,0)); E->RefreshFoliage();
 E->ApplyElement(OldRoot,2,EAscendElement::Fire,.2f);
 TestEqual(TEXT("Moving the component removes its old query candidates"),Fixture.Heat(OldRoot),.2f);
 E->ApplyElement(MovedRoot,2,EAscendElement::Fire,.2f);
 TestEqual(TEXT("Moving the component rebuilds world-space columns and bounds"),Fixture.Heat(MovedRoot),.2f);
 Grass->UpdateInstanceTransform(0,FTransform(SecondRoot),true,false,true);
 Grass->UpdateInstanceTransform(1,FTransform(MovedRoot),true,true,true);
 E->RefreshFoliage();
 E->ApplyElement(MovedRoot,2,EAscendElement::Fire,.2f);
 TestEqual(TEXT("Same-count instance reordering rebuilds the column indices"),Fixture.Heat(MovedRoot),.4f);
 TestEqual(TEXT("Reordering does not heat a different location"),Fixture.Heat(SecondRoot),0.f);
 Grass->RemoveInstance(1); E->RefreshFoliage();
 E->ApplyElement(MovedRoot,2,EAscendElement::Fire,.2f);
 TestEqual(TEXT("Removed instance is no longer queried"),Fixture.Heat(MovedRoot),.4f);
 E->ApplyElement(SurvivorRoot,2,EAscendElement::Fire,.2f);
 TestEqual(TEXT("Remaining instance survives index compaction"),Fixture.Heat(SurvivorRoot),.2f);
 const FVector AddedRoot(-110,-110,0);
 Grass->AddInstance(FTransform(AddedRoot),true); E->RefreshFoliage();
 E->ApplyElement(AddedRoot,2,EAscendElement::Fire,.2f);
 TestEqual(TEXT("New instances enter the rebuilt negative-coordinate grid"),Fixture.Heat(AddedRoot),.2f);
 Grass->DestroyComponent(); E->RefreshFoliage();
 E->ApplyElement(SurvivorRoot,2,EAscendElement::Fire,.2f);
 TestEqual(TEXT("Destroyed component contributes no stale candidates"),Fixture.Heat(SurvivorRoot),.2f);
 const FVector ManualRoot(6000,6000,0);
 E->RegisterFuelAt(ManualRoot); E->RegisterFuelAt(ManualRoot);
 E->ApplyElement(ManualRoot,2,EAscendElement::Fire,.25f);
 TestEqual(TEXT("Multiple manual owners receive one exposure"),Fixture.Heat(ManualRoot),.25f);
 E->UnregisterFuelAt(ManualRoot);
 E->ApplyElement(ManualRoot,2,EAscendElement::Fire,.25f);
 TestEqual(TEXT("Remaining manual owner stays queryable"),Fixture.Heat(ManualRoot),.5f);
 E->UnregisterFuelAt(ManualRoot); E->UnregisterFuelAt(ManualRoot);
 E->ApplyElement(ManualRoot,2,EAscendElement::Fire,.25f);
 TestEqual(TEXT("Last manual owner removal disables further exposure"),Fixture.Heat(ManualRoot),.5f);
 E->RegisterFuelAt(ManualRoot);
 const FTransform ManualPose(ManualRoot);
 E->ApplyElementBoxSweep(ManualPose,ManualPose,FVector(2),EAscendElement::Water,.25f);
 TestEqual(TEXT("Re-registered manual fuel is included by the blade query"),E->GetBurnState(ManualRoot).Wetness,.25f);
 TestEqual(TEXT("Water removes existing heat from manual fuel"),Fixture.Heat(ManualRoot),0.f);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnvironmentWindContactTest,"Ascend.Environment.WindContact",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendEnvironmentWindContactTest::RunTest(const FString&)
{
 auto* Motor=NewObject<UAscendWindMotorComponent>();
 Motor->Radius=180; Motor->Duration=0;Motor->SetWorldLocation(FVector(200,0,90));
 Motor->SetMotionSample(FVector(-200,0,90),FVector(400,0,0));
 FAscendWindMotorGPU Data;Motor->BuildGPUData(Data,0,.016f);
 FAscendWindContact Sphere(Data);
 TestTrue(TEXT("Wind radius reaches beyond the narrow damage box"),Sphere.IntersectsStem(FVector(0,150,0),100));
 TestFalse(TEXT("Outside the swept wind radius remains untouched"),Sphere.IntersectsStem(FVector(0,181,0),100));
 TestTrue(TEXT("Tall grass intersects elevated wind"),Sphere.IntersectsStem(FVector(0,0,-400),600));
 TestFalse(TEXT("Ground below wind is not hit by XY projection alone"),Sphere.IntersectsStem(FVector(0,0,-400),20));
 for(auto Shape:{EAscendWindMotorShape::Sphere,EAscendWindMotorShape::Box})
 {
  Motor->Shape=Shape;Motor->BoxExtent=FVector(130,30,60);Motor->SetWorldRotation(FRotator(25,40,10));
  Motor->BuildGPUData(Data,0,.016f);FAscendWindContact Contact(Data);
  FRandomStream Random(12345);
  for(int32 I=0;I<1000;++I)
  {
   const FVector Point(Random.FRandRange(-400,400),Random.FRandRange(-220,220),Random.FRandRange(-150,300));
   TestEqual(TEXT("Point contact matches shader MotorWeight"),Contact.IntersectsStem(Point,0),GetAscendWindMotorWeight(Data,Point)>0);
  }
 }
 FEnvironmentQueryWorld Fixture;Fixture.Start();
 const FVector P(0,150,0),Outside(0,201,0);
 Fixture.Environment->RegisterFuelAt(P);Fixture.Environment->RegisterFuelAt(Outside);
 Motor->Shape=EAscendWindMotorShape::Sphere;Motor->BuildGPUData(Data,0,.016f);
 Fixture.Environment->ApplyElementWind({Data,Data},EAscendElement::Fire,.25f);
 TestEqual(TEXT("Overlapping wind sources add heat once"),Fixture.Heat(P),.25f);
 TestEqual(TEXT("Outside wind gets no heat"),Fixture.Heat(Outside),0.f);
 FAscendBurnFootprint History;
 for(int32 I=0;I<1000;++I)
 {
  FAscendBurnFootprint::FPolygon Circle;
  for(int32 J=0;J<64;++J)
  {
   const double Angle=2*PI*J/64;
   Circle.Add(FVector2D(100000+170+I*.001+180*FMath::Cos(Angle),100000+180*FMath::Sin(Angle)));
  }
  History.AddWindAtRoot({Circle},FVector(100000,100000,0));
 }
 TestTrue(TEXT("Repeated curved contacts have bounded history"),History.WindPatches.Num()<=256);
 double BeforeArea=0,AfterArea=0;int32 BeforeTriangles=0,AfterTriangles=0;
 for(const auto& Patch:History.WindPatches) {BeforeArea+=FAscendBurnFootprint::Area(Patch);BeforeTriangles+=FMath::Max(0,Patch.Num()-2);}
 for(const auto& Patch:History.GetWindRenderPatches()) {AfterArea+=FAscendBurnFootprint::Area(Patch);AfterTriangles+=FMath::Max(0,Patch.Num()-2);}
 TestTrue(TEXT("Tile merging preserves burned area"),FMath::Abs(BeforeArea-AfterArea)<.1);
 TestTrue(TEXT("Tile merging reduces render triangles"),AfterTriangles<BeforeTriangles/2);
 TestEqual(TEXT("Cached render coverage is stable"),History.GetWindRenderPatches().Num(),History.WindRenderPatches.Num());
 for(const auto& Polygon:History.WindPatches)
 {
  TestTrue(TEXT("Each tile has a bounded vertex count"),Polygon.Num()<=16);
  for(const auto Point:Polygon) TestTrue(TEXT("Coverage stays within root support"),FMath::Abs(Point.X-100000)<=25.001 && FMath::Abs(Point.Y-100000)<=25.001);
 }
 return true;
}
#endif
