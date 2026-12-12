#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Environment/AscendBurnFootprint.h"
#include "Environment/AscendEnvironmentProfile.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendBurnFootprintTest,"Ascend.Environment.Footprint",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendBurnFootprintTest::RunTest(const FString&)
{
 using FPolygon=FAscendBurnFootprint::FPolygon;
 FAscendBurnFootprint Footprint;
 const FPolygon Blade={{-40,-3},{40,-3},{40,3},{-40,3}};
 Footprint.AddAtRoot({Blade},FVector::ZeroVector);
 double Area=0;for(const auto& P:Footprint.Patches) Area+=FAscendBurnFootprint::Area(P);
 TestTrue(TEXT("Root support is clipped to the six-centimeter blade, not a 50x50 square"),FMath::IsNearlyEqual(Area,300.,.01));
 const int32 Count=Footprint.Patches.Num();
 for(int32 I=0;I<100;++I) Footprint.AddAtRoot({Blade},FVector::ZeroVector);
 TestEqual(TEXT("Repeated contact does not grow footprint history"),Footprint.Patches.Num(),Count);
 const FPolygon Cross={{-3,-40},{3,-40},{3,40},{-3,40}};
 Footprint.AddAtRoot({Cross},FVector::ZeroVector);
 Area=0;for(const auto& P:Footprint.Patches)
 {
  Area+=FAscendBurnFootprint::Area(P);
  for(const auto V:P) TestTrue(TEXT("Crossed swings never fill untouched corners"),FMath::Abs(V.X)<=3.0001 || FMath::Abs(V.Y)<=3.0001);
 }
 TestTrue(TEXT("Overlapping swings contribute only their union"),FMath::IsNearlyEqual(Area,564.,.01));
 FAscendBurnFootprint Separate;
 Separate.AddAtRoot({FPolygon{{0,0},{10,0},{10,10},{0,10}}},FVector(10,0,0));
 Separate.AddAtRoot({FPolygon{{20,0},{30,0},{30,10},{20,10}}},FVector(10,0,0));
 Area=0; for(const auto& P:Separate.Patches) Area+=FAscendBurnFootprint::Area(P);
 TestTrue(TEXT("Separate slashes do not bridge an untouched gap"),FMath::IsNearlyEqual(Area,200.,.01));
 FAscendBurnFootprint Dense;
 for(int32 Pass=0;Pass<10;++Pass)
  for(int32 I=0;I<48;++I)
  {
   const double X=-24.+I;
   Dense.AddAtRoot({FPolygon{{X,-6},{X+.4,-6},{X+.4,6},{X,6}}},FVector::ZeroVector);
  }
 TestTrue(TEXT("Dense repeated contacts transition to bounded tiles"),Dense.bDenseHistory && Dense.Patches.IsEmpty() && Dense.WindPatches.Num()==256);
 for(const auto& Tile:Dense.WindPatches)
  TestTrue(TEXT("Tile geometry stays bounded"),Tile.Num()<=16);
 double DenseArea=0;
 for(const auto& Patch:Dense.GetWindRenderPatches()) DenseArea+=FAscendBurnFootprint::Area(Patch);
 TestTrue(TEXT("Migration preserves prior coverage within the strip"),DenseArea>=48*.4*12-.01 && DenseArea<=50*12+.01);
 auto* Profile=NewObject<UAscendEnvironmentProfile>();
 TestFalse(TEXT("Material combustion defaults to no Ninja scene generation"),Profile->bEnableNinjaPresentation);
 TestFalse(TEXT("Default combustion cannot spread outside the blade footprint"),Profile->bEnableFireSpread);
 return true;
}
#endif
