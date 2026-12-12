#include "World/SkyCity/AscendSkyCityComposition.h"

namespace SkyGarden
{
double Smooth(double A,double B,double V) { const double T=FMath::Clamp((V-A)/FMath::Max(.001,B-A),0.,1.);return T*T*(3.-2.*T); }
}
double FAscendSkyCityComposition::SegmentDistance(FVector2D P,FVector2D A,FVector2D B)
{
	const FVector2D D=B-A; return (P-A-D*FMath::Clamp(FVector2D::DotProduct(P-A,D)/FMath::Max(1.,D.SizeSquared()),0.,1.)).Size();
}
FVector2D FAscendSkyCityComposition::Boundary(const FAscendSkyRoom& R,FVector2D Direction)
{
	Direction.Normalize(); double Low=0,High=0;for (const auto& V:R.Footprint) { High=FMath::Max(High,V.Size()+1); }
	for(int32 I=0;I<20;++I) { const double Mid=(Low+High)*.5;if(FAscendSkyCityLayout::ContainsPoint(R,Direction*Mid)) { Low=Mid; } else { High=Mid; } }
	return Direction*Low;
}
double FAscendSkyCityComposition::PathDistance(const FAscendSkyRoom& R,FVector2D P)
{
	double D=MAX_dbl;for(const auto& Path:R.GardenPaths) { for(int32 I=1;I<Path.Points.Num();++I) { D=FMath::Min(D,SegmentDistance(P,Path.Points[I-1],Path.Points[I])); } }return D;
}
double FAscendSkyCityComposition::PondDistance(const FAscendSkyRoom& R,FVector2D P)
{
	if(!R.bWaterGarden) { return MAX_dbl; }
	const FVector2D D=P-R.PondCenter;
	const double Angle=FMath::Atan2(D.Y/R.PondRadii.Y,D.X/R.PondRadii.X);
	const double Shore=1.+.055*FMath::Sin(3*Angle+R.Id)+.035*FMath::Cos(5*Angle);
	return (FVector2D(D.X/R.PondRadii.X,D.Y/R.PondRadii.Y).Size()-Shore)*FMath::Min(R.PondRadii.X,R.PondRadii.Y);
}
double FAscendSkyCityComposition::WaterDistance(const FAscendSkyRoom& R,FVector2D P)
{
	double D=PondDistance(R,P);for(int32 I=1;I<R.StreamPoints.Num();++I) { const double Width=R.StreamWidth*(1.+.13*FMath::Sin(I*.65+R.Id));D=FMath::Min(D,SegmentDistance(P,R.StreamPoints[I-1],R.StreamPoints[I])-Width); }
	if(R.bWaterGarden && R.WaterTerrain!=EAscendSkyWaterTerrain::DeepPond)
	{
		// A broad shoal can cross routes, but not the combat clearing or flat portal pads.
		D=FMath::Max(D,R.SafeCoreRadius+220.-(P-R.ClearingCenter).Size());
		for(const auto& Gate:R.GatePoints) { D=FMath::Max(D,520.-(P-(Gate-R.PlanarCenter)).Size()); }
		if(R.Kind==EAscendSkyRoomKind::Start||R.Kind==EAscendSkyRoomKind::Boss) { D=FMath::Max(D,520.-(P-FVector2D(-400,-450)).Size()); }
	}
	return D;
}
bool FAscendSkyCityComposition::DeepWater(const FAscendSkyRoom& R,FVector2D P,float Margin)
{
	return R.bWaterGarden && R.WaterTerrain==EAscendSkyWaterTerrain::DeepPond && PondDistance(R,P)<-105.+Margin;
}
bool FAscendSkyCityComposition::OnRoute(const FAscendSkyRoom& R,FVector2D P,float Width)
{
	if((P-R.ClearingCenter).Size()<250+Width || PathDistance(R,P)<Width) { return true; }
	if((R.Kind==EAscendSkyRoomKind::Start||R.Kind==EAscendSkyRoomKind::Boss) && (P-FVector2D(-400,-450)).Size()<250+Width) { return true; }
	for(const auto& Gate:R.GatePoints) { if((P-(Gate-R.PlanarCenter)).Size()<250+Width) { return true; } }
	return false;
}
float FAscendSkyCityComposition::Height(const FAscendSkyRoom& R,FVector2D P)
{
	if(!R.bComposed) { return 0; }
	using namespace SkyGarden;
	const double Phase=(R.EncounterSeed%101)*.061;
	double H=R.RollingHeight*(.47+.23*FMath::Sin(P.X/930.+Phase)+.19*FMath::Cos(P.Y/1050.-Phase));
	const double Hill=(P-R.MainSceneryAnchor).Size();
	double FootprintRadius=0;for(const auto& V:R.Footprint) { FootprintRadius=FMath::Max(FootprintRadius,V.Size()); }
	const double LandscapeScale=FMath::Clamp(FootprintRadius/2800.,1.,1.55);
	// TerraceHeight is an absolute local elevation, not an extra hill stacked on
	// the rolling field. A 2-3 m terrace must not silently become a 4 m rise.
	H=FMath::Lerp(H,double(R.TerraceHeight),1.-Smooth(400*LandscapeScale,1600*LandscapeScale,Hill));
	// Broad supporting shelves make the outer lobes read as places to explore.
	// Blend absolute elevations rather than stacking hills; the central arena and gates
	// are flattened below, and water gardens retain their separately authored banks.
	if(!R.bWaterGarden)
	{
		for(int32 I=0;I<R.CompanionAnchors.Num();++I)
		{
			const double D=(P-R.CompanionAnchors[I]).Size();
			const double Elevation=R.TerraceHeight*(I%2==0?.42:.68);
			H=FMath::Lerp(H,Elevation,1.-Smooth(300*LandscapeScale,1100*LandscapeScale,D));
		}
	}
	H=FMath::Lerp(28.,H,Smooth(R.SafeCoreRadius*.58,R.SafeCoreRadius+240,(P-R.ClearingCenter).Size()));
	// Water beds and banks are genuine terrain; the shallow stream remains traversable.
	if(R.bWaterGarden)
	{
		const double D=WaterDistance(R,P), Pond=PondDistance(R,P);
		if(D<190)
		{
			const double Depth=FMath::Lerp(double(R.StreamDepth),double(R.PondDepth),1.-Smooth(-180,-45,Pond));
			const double Bed=R.WaterLevel-Depth*(1.-Smooth(-65,0,D));
			H=FMath::Lerp(Bed,H,Smooth(0,190,D));
		}
	}
	// Portal pads stay flat; surrounding terrain transitions over a walkable apron.
	for(const auto& Gate:R.GatePoints) { H=FMath::Lerp(28.,H,Smooth(180,480,(P-(Gate-R.PlanarCenter)).Size())); }
	if(R.Kind==EAscendSkyRoomKind::Start||R.Kind==EAscendSkyRoomKind::Boss) { H=FMath::Lerp(28.,H,Smooth(180,480,(P-FVector2D(-400,-450)).Size())); }
	return H;
}
FVector FAscendSkyCityComposition::Normal(const FAscendSkyRoom& R,FVector2D P)
{
	const float Dx=(Height(R,P+FVector2D(8,0))-Height(R,P-FVector2D(8,0)))/16.f;
	const float Dy=(Height(R,P+FVector2D(0,8))-Height(R,P-FVector2D(0,8)))/16.f;
	return FVector(-Dx,-Dy,1).GetSafeNormal();
}
FVector2D FAscendSkyCityComposition::SceneryPoint(const FAscendSkyRoom& R,FRandomStream& Random,int32 Index,float Spread)
{
	FVector2D Anchor=R.MainSceneryAnchor;
	if(!R.CompanionAnchors.IsEmpty() && Index%5>=3) { Anchor=R.CompanionAnchors[Index%R.CompanionAnchors.Num()]; }
	if(R.bWaterGarden && Anchor==R.MainSceneryAnchor)
	{
		const double A=Random.FRandRange(-1.5f,1.5f)+FMath::Atan2(R.ViewBack.Y,R.ViewBack.X);
		Anchor=R.PondCenter+FVector2D(FMath::Cos(A)*(R.PondRadii.X+200),FMath::Sin(A)*(R.PondRadii.Y+200));
	}
	const double A=Random.FRand()*2*PI,Radius=FMath::Sqrt(Random.FRand())*Spread;
	return Anchor+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius;
}
void FAscendSkyCityComposition::Generate(const UAscendSkyCityConfig& Config,TArray<FAscendSkyRoom>& Rooms,int32 Seed)
{
	if(!Config.bUseLandscapeComposition) { return; }
	FVector2D Back=Config.CameraBackDirection.GetSafeNormal();if(Back.IsNearlyZero()) { Back=FVector2D(1,0); }
	const FVector2D Side(-Back.Y,Back.X);
	for(auto& R:Rooms)
	{
		FRandomStream Random(R.EncounterSeed^0x23fa711);R.bComposed=true;R.ViewBack=Back;
		R.ClearingCenter=-Back*FMath::Clamp(Config.ClearingOffset,0.f,500.f)+Side*Random.FRandRange(-150.f,150.f);
		for(int32 Attempt=0;Attempt<24 && !FAscendSkyCityLayout::ContainsPoint(R,R.ClearingCenter,R.SafeCoreRadius+20);++Attempt) { R.ClearingCenter*=.7; }
		R.RollingHeight=Random.FRandRange(Config.RollingHeightRange.X,Config.RollingHeightRange.Y);
		R.TerraceHeight=Random.FRandRange(Config.TerraceHeightRange.X,Config.TerraceHeightRange.Y);
		// Select the main mass in the far half, favoring clearance from gates and the clearing.
		double Best=-MAX_dbl;
		for(int32 I=0;I<40;++I)
		{
			const double A=FMath::DegreesToRadians(Random.FRandRange(-65.f,65.f));
			const FVector2D Dir=Back*FMath::Cos(A)+Side*FMath::Sin(A);
			FVector2D P=Boundary(R,Dir)-Dir*760.;
			if(!FAscendSkyCityLayout::ContainsPoint(R,P,640)) { continue; }
			double Score=(P-R.ClearingCenter).Size();
			for(const auto& Gate:R.GatePoints) { Score=FMath::Min(Score,(P-(Gate-R.PlanarCenter)).Size()*1.6); }
			if(Score>Best) { Best=Score;R.MainSceneryAnchor=P; }
		}
		if(Best==-MAX_dbl) { R.MainSceneryAnchor=Boundary(R,Back)*.6; }
		for(int32 Sign:{-1,1})
		{
			const FVector2D D=(Side*Sign+Back*.12).GetSafeNormal();
			R.CompanionAnchors.Add(Boundary(R,D)*.67);
		}
		TArray<FVector2D> Ends;for(const auto& G:R.GatePoints) { Ends.Add(G-R.PlanarCenter); }
		if(R.Kind==EAscendSkyRoomKind::Start || R.Kind==EAscendSkyRoomKind::Boss) { Ends.Add(FVector2D(-400,-450)); }
		for(const auto& End:Ends)
		{
			auto& Path=R.GardenPaths.AddDefaulted_GetRef();
			const FVector2D D=End-R.ClearingCenter,Perp(-D.Y,D.X);
			const FVector2D Control=(R.ClearingCenter+End)*.5+Perp.GetSafeNormal()*Random.FRandRange(-220.f,220.f);
			for(int32 I=0;I<=6;++I) { const double T=I/6.;Path.Points.Add(R.ClearingCenter*(1-T)*(1-T)+Control*(2*T*(1-T))+End*T*T); }
		}
		// Curate related silhouettes per island. The full approved set remains in the DA.
		const TArray<TArray<FName>> Families={
			{TEXT("A02"),TEXT("A03"),TEXT("A04"),TEXT("B05"),TEXT("B06"),TEXT("B07")},
			{TEXT("A05"),TEXT("A06"),TEXT("A10"),TEXT("A11"),TEXT("B01")},
			{TEXT("A07"),TEXT("A08"),TEXT("B02"),TEXT("B03"),TEXT("B04")},
			{TEXT("A09"),TEXT("A12"),TEXT("A01"),TEXT("B09"),TEXT("B10")}};
		const auto& Family=Families[(int32(R.Theme)+Random.RandRange(0,1))%Families.Num()];
		TArray<int32> Small,Feature,Edge;
		for(int32 I=0;I<Config.RockPalette.Num();++I)
		{
			const auto& E=Config.RockPalette[I];if(E.Weight<=0 || (!E.Themes.IsEmpty()&&!E.Themes.Contains(R.Theme))) { continue; }
			if(E.Role==EAscendSkyRockRole::Cliff) { Edge.Add(I); }
			else if(Family.Contains(E.SelectionId)) { (E.Role==EAscendSkyRockRole::Boulder ? Small:Feature).Add(I); }
			else if(E.SelectionId==TEXT("B08") && R.Theme==EAscendSkyIslandTheme::RuinGarden) { Feature.Insert(I,0); }
		}
		auto Take=[&](TArray<int32>& Pool) { if(Pool.IsEmpty()) { return; }const int32 I=Random.RandRange(0,Pool.Num()-1);R.RockSpecies.Add(Pool[I]);Pool.RemoveAt(I); };
		Take(Small);Take(Small);if(!Feature.IsEmpty()) { Take(Feature); }else { Take(Small); }
		if(R.RockSpecies.Num()<FMath::Clamp(Config.RockSpeciesPerIsland,2,4)) { Take(Edge); }
		R.RockSpecies.SetNum(FMath::Min(R.RockSpecies.Num(),FMath::Clamp(Config.RockSpeciesPerIsland,2,4)));
	}
	for(int32 Floor=0;Floor<Config.FloorCount;++Floor)
	{
		TArray<int32> Candidates;for(int32 I=0;I<Rooms.Num();++I) { if(Rooms[I].FloorIndex==Floor && Rooms[I].Kind!=EAscendSkyRoomKind::Boss) { Candidates.Add(I); } }
		Candidates.Sort([&](int32 A,int32 B) { auto Score=[&](int32 I) { const auto T=Rooms[I].Theme;return (T==EAscendSkyIslandTheme::TwinCoves?0:T==EAscendSkyIslandTheme::LongGrove?100:T==EAscendSkyIslandTheme::Meadow?200:300)+int32(uint32(Rooms[I].EncounterSeed^Seed)%79); };return Score(A)<Score(B); });
		for(int32 I=0;I<FMath::Min(Candidates.Num(),FMath::Clamp(Config.WaterIslandsPerFloor,0,2));++I)
		{
			auto& R=Rooms[Candidates[I]];R.bWaterGarden=true;R.PondCenter=R.MainSceneryAnchor;
			const bool Shallow=I<FMath::Clamp(Config.ShallowWaterIslandsPerFloor,0,Config.WaterIslandsPerFloor);
			R.WaterTerrain=Shallow ? ((uint32(Seed)+Floor+I)%2==0 ? EAscendSkyWaterTerrain::ShallowBasin:EAscendSkyWaterTerrain::ShallowFord):EAscendSkyWaterTerrain::DeepPond;
			R.PondRadii=Shallow ? Config.ShallowBasinRadius:Config.PondRadius;
			if(R.WaterTerrain==EAscendSkyWaterTerrain::ShallowFord) { R.PondRadii*=.8; }
			R.PondRadii.X=FMath::Max(180.,R.PondRadii.X);R.PondRadii.Y=FMath::Max(180.,R.PondRadii.Y);
			// Shrink or omit water when a custom footprint cannot keep it away from combat/routes.
			for(int32 Attempt=0;Attempt<12;++Attempt)
			{
				const float Radius=FMath::Max(R.PondRadii.X,R.PondRadii.Y);
				if(FAscendSkyCityLayout::ContainsPoint(R,R.PondCenter,Radius+80) && (R.PondCenter-R.ClearingCenter).Size()>R.SafeCoreRadius+Radius*.7 && (Shallow || PathDistance(R,R.PondCenter)>Radius+Config.PathWidth*.5+80)) { break; }
				R.PondRadii*=.9;
			}
			if(FMath::Min(R.PondRadii.X,R.PondRadii.Y)<150) { R.bWaterGarden=false;continue; }
			R.PondDepth=Config.PondDepth;R.StreamDepth=Config.StreamDepth;R.StreamWidth=Config.StreamHalfWidth;
			if(Shallow) { R.PondDepth=R.StreamDepth=FMath::Clamp(Config.ShallowWaterDepth,5.f,28.f);R.StreamWidth=FMath::Clamp(Config.ShallowFordHalfWidth,160.f,360.f); }
			R.TerraceHeight*=.35f;
			if(R.WaterTerrain==EAscendSkyWaterTerrain::ShallowFord || (!Shallow && (I==1 || R.Theme==EAscendSkyIslandTheme::TwinCoves)))
			{
				const double Sign=FVector2D::DotProduct(R.PondCenter,Side)>=0?1.:-1.;
				const FVector2D End=Boundary(R,(Side*Sign-Back*.28).GetSafeNormal());
				const FVector2D Control=(R.PondCenter+End)*.5-Back*240.;
				const FVector2D Flow=(End-R.PondCenter).GetSafeNormal(),Across(-Flow.Y,Flow.X);
				for(int32 S=0;S<=12;++S) { const double T=S/12.;R.StreamPoints.Add(R.PondCenter*(1-T)*(1-T)+Control*(2*T*(1-T))+End*T*T+Across*(FMath::Sin(T*2*PI)*160)); }
			}
		}
	}
}
