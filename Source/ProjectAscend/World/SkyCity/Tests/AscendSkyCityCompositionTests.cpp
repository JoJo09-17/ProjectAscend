#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/SkyCity/AscendSkyCityComposition.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSkyCompositionTest,"Ascend.World.SkyCity.LandscapeComposition",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSkyCompositionTest::RunTest(const FString&)
{
	auto* Config=NewObject<UAscendSkyCityConfig>();Config->bUseLandscapeComposition=true;Config->RoomSize=4480;Config->GridSpacing=7000;Config->SafeCoreRadius=1000;
	using Field=FAscendSkyCityComposition;
	for(int32 Seed=1;Seed<=128;++Seed)
	{
		const auto Rooms=FAscendSkyCityLayout::Generate(*Config,Seed),Repeat=FAscendSkyCityLayout::Generate(*Config,Seed);
		TMap<int32,int32> Wet,Shallow;
		for(const auto& R:Rooms)
		{
			if(R.bWaterGarden) { Wet.FindOrAdd(R.FloorIndex)++; }
			TestTrue(TEXT("Deterministic composition"),R.MainSceneryAnchor==Repeat[R.Id].MainSceneryAnchor && R.StreamPoints==Repeat[R.Id].StreamPoints);
			TestTrue(TEXT("Deterministic water terrain"),R.WaterTerrain==Repeat[R.Id].WaterTerrain && R.PondRadii==Repeat[R.Id].PondRadii);
			if(R.bWaterGarden && R.WaterTerrain!=EAscendSkyWaterTerrain::DeepPond)
			{
				Shallow.FindOrAdd(R.FloorIndex)++;
				TestTrue(TEXT("Shallow clearing stays dry"),Field::WaterDistance(R,R.ClearingCenter)>0);
				for(const auto& G:R.GatePoints) { TestTrue(TEXT("Shallow portal pads stay dry"),Field::WaterDistance(R,G-R.PlanarCenter)>0); }
				TestTrue(TEXT("Shallow type controls stream topology"),(R.WaterTerrain==EAscendSkyWaterTerrain::ShallowBasin)==R.StreamPoints.IsEmpty());
				int32 Samples=0;
				for(int32 X=-8;X<=8;++X) { for(int32 Y=-8;Y<=8;++Y)
				{
					const FVector2D P=R.PondCenter+FVector2D(X*110,Y*110);
					if(!FAscendSkyCityLayout::ContainsPoint(R,P,100)||Field::WaterDistance(R,P)>-75) { continue; }
					++Samples;
					TestFalse(TEXT("Shallows do not exclude pawns or spawn/navigation points"),Field::DeepWater(R,P,150));
					TestTrue(TEXT("Shallow bed depth is bounded"),R.WaterLevel-Field::Height(R,P)<=Config->ShallowWaterDepth+.1f);
					TestTrue(TEXT("Shallow bed stays walkable"),Field::Normal(R,P).Z>.72);
				} }
				TestTrue(TEXT("Shallow terrain has a usable wet area"),Samples>=3);
			}
			TestTrue(TEXT("Inset clearing"),FAscendSkyCityLayout::ContainsPoint(R,R.ClearingCenter,R.SafeCoreRadius));
			TestTrue(TEXT("Safe spawn is dry"),!Field::DeepWater(R,R.ClearingCenter,120));
			TestTrue(TEXT("Terrace peak respects configured absolute height"),Field::Height(R,R.MainSceneryAnchor)<=Config->TerraceHeightRange.Y+.1f);
			for(const auto& Path:R.GardenPaths)
			{
				for(int32 I=1;I<Path.Points.Num();++I)
				{
					for(int32 S=0;S<=8;++S)
					{
						const FVector2D P=FMath::Lerp(Path.Points[I-1],Path.Points[I],S/8.);
						if(!TestTrue(TEXT("Portal approach avoids deep water"),!Field::DeepWater(R,P,50))) { AddError(FString::Printf(TEXT("Seed %d room %d"),Seed,R.Id));return false; }
						if(!TestTrue(TEXT("Portal approach is walkable"),Field::Normal(R,P).Z>.72)) { AddError(FString::Printf(TEXT("Seed %d room %d"),Seed,R.Id));return false; }
					}
				}
			}
			for(const auto& G:R.GatePoints) { TestTrue(TEXT("Portal pad follows floor"),FMath::IsNearlyEqual(Field::Height(R,G-R.PlanarCenter),28.f,.1f)); }
		}
		for(int32 F=0;F<Config->FloorCount;++F) { TestTrue(TEXT("One or two water islands per floor"),Wet.FindRef(F)>=1 && Wet.FindRef(F)<=2);TestEqual(TEXT("One shallow island per floor"),Shallow.FindRef(F),1); }
	}
	Config->ShallowWaterIslandsPerFloor=0;
	for(const auto& R:FAscendSkyCityLayout::Generate(*Config,20260922)) { TestTrue(TEXT("DA can disable shallows"),R.WaterTerrain==EAscendSkyWaterTerrain::DeepPond); }
	return true;
}
#endif
