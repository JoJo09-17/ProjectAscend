#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Texture2D.h"
#include "World/SkyCity/AscendSkyCityComposition.h"
#include "World/SkyCity/AscendSkyCityParticleSurface.h"

namespace SkyParticleSurfaceTests
{
using Builder = FAscendSkyCityParticleSurfaceBuilder;
void Triangle(TArray<FVector>& Vertices, TArray<int32>& Indices, FVector A, FVector B, FVector C)
{
	const int32 Start = Vertices.Num();
	Vertices.Append({A, B, C}); Indices.Append({Start, Start + 1, Start + 2});
}

// A downward line/triangle query is independent of the rasterizer's 2D edge functions.
bool TraceHeight(const TArray<FVector>& Vertices, const TArray<int32>& Indices, FVector2D P, double& OutHeight)
{
	bool bHit = false;
	OutHeight = -MAX_dbl;
	for (int32 I = 0; I < Indices.Num(); I += 3)
	{
		FVector Hit, Normal;
		if (FMath::SegmentTriangleIntersection(FVector(P.X, P.Y, 100000.), FVector(P.X, P.Y, -100000.),
			Vertices[Indices[I]], Vertices[Indices[I + 1]], Vertices[Indices[I + 2]], Hit, Normal))
		{ bHit = true; OutHeight = FMath::Max(OutHeight, Hit.Z); }
	}
	return bHit;
}

// Construct the same collision top and clipped water triangles as the garden builder,
// so comparisons exercise the raster against real topologies rather than the smooth Height field.
void BuildGardenFixture(const FAscendSkyRoom& Room, float CellSize,
	TArray<FVector>& Top, TArray<int32>& TopIndices, TArray<FVector>& Water, TArray<int32>& WaterIndices)
{
	TArray<FVector2D> Boundary;
	for (int32 I = 0; I < Room.Footprint.Num(); ++I)
	{
		for (int32 J = 0; J < 6; ++J)
		{ Boundary.Add(FMath::Lerp(Room.Footprint[I], Room.Footprint[(I + 1) % Room.Footprint.Num()], J / 6.)); }
	}
	double Radius = 0.;
	for (const FVector2D& P : Boundary) { Radius = FMath::Max(Radius, P.Size()); }
	const int32 Rings = FMath::Clamp(FMath::CeilToInt(Radius / FMath::Clamp(CellSize, 60.f, 200.f)), 16, 60);
	auto Point = [&](FVector2D P, double Z) { return FVector(P.X + Room.PlanarCenter.X, P.Y + Room.PlanarCenter.Y, Room.Elevation + Z); };
	auto Add = [&](FVector2D A, FVector2D B, FVector2D C)
	{
		Triangle(Top, TopIndices, Point(A, FAscendSkyCityComposition::Height(Room, A)),
			Point(B, FAscendSkyCityComposition::Height(Room, B)), Point(C, FAscendSkyCityComposition::Height(Room, C)));
		if (!Room.bWaterGarden) { return; }
		const TArray<FVector2D> Poly = {A, B, C};
		TArray<FVector2D> Cut;
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector2D P = Poly[I], Q = Poly[(I + 1) % 3];
			const double DP = FAscendSkyCityComposition::WaterDistance(Room, P), DQ = FAscendSkyCityComposition::WaterDistance(Room, Q);
			if (DP <= 0.) { Cut.Add(P); }
			if ((DP < 0.) != (DQ < 0.)) { Cut.Add(FMath::Lerp(P, Q, DP / (DP - DQ))); }
		}
		for (int32 I = 1; I + 1 < Cut.Num(); ++I)
		{ Triangle(Water, WaterIndices, Point(Cut[0], Room.WaterLevel), Point(Cut[I], Room.WaterLevel), Point(Cut[I + 1], Room.WaterLevel)); }
	};
	for (int32 I = 0; I < Boundary.Num(); ++I)
	{
		const FVector2D A = Boundary[I], B = Boundary[(I + 1) % Boundary.Num()];
		Add(FVector2D::ZeroVector, A / Rings, B / Rings);
		for (int32 J = 1; J < Rings; ++J)
		{
			const double U = double(J) / Rings, V = double(J + 1) / Rings;
			Add(A * U, A * V, B * V); Add(A * U, B * V, B * U);
		}
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSkyParticleSurfaceMappingTest, "Ascend.World.SkyCity.ParticleSurfaceMapping", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSkyParticleSurfaceMappingTest::RunTest(const FString&)
{
	using namespace SkyParticleSurfaceTests;
	FAscendSkyRoom Room;
	Room.Id = 3; Room.FloorIndex = 2; Room.Elevation = 15000.f; Room.PlanarCenter = FVector2D(8300., -5900.);
	const FVector ActorOrigin(12345., -23456., 789.);
	auto Point = [&](double X, double Y) { return FVector(X + Room.PlanarCenter.X, Y + Room.PlanarCenter.Y, Room.Elevation + 35. + .12 * X + .09 * Y); };
	TArray<FVector> Vertices; TArray<int32> Indices;
	Triangle(Vertices, Indices, Point(-500, -400), Point(500, -400), Point(500, 200));
	Triangle(Vertices, Indices, Point(-500, -400), Point(500, 200), Point(-500, 200));
	Triangle(Vertices, Indices, Point(-500, 200), Point(100, 200), Point(100, 600));
	Triangle(Vertices, Indices, Point(-500, 200), Point(100, 600), Point(-500, 600));
	FAscendSkyParticleSurface Surface; TArray<FVector4f> Pixels;
	if (!TestTrue(TEXT("Rasterize concave terrain"), Builder::Rasterize(Vertices, Indices, Room, ActorOrigin, Surface, Pixels, 64))) { return false; }
	TestEqual(TEXT("Room identity"), Surface.RoomId, Room.Id);
	TestEqual(TEXT("Floor identity"), Surface.FloorIndex, Room.FloorIndex);
	TestEqual(TEXT("Room base world height"), Surface.Origin.Z, double(Room.Elevation) + ActorOrigin.Z);
	int32 Valid = 0;
	for (int32 Y = 0; Y < Surface.Resolution; ++Y)
	{
		for (int32 X = 0; X < Surface.Resolution; ++X)
		{
			const FVector4f& Pixel = Pixels[Y * Surface.Resolution + X];
			const FVector2D WorldXY = Builder::PixelWorldPosition(Surface, X, Y);
			FVector4f Sample;
			TestEqual(TEXT("Point sampling addresses the exact pixel center"), Builder::SampleNearest(Surface, Pixels, WorldXY, Sample), Pixel.Z > .5f);
			TestTrue(TEXT("Point sampling has no half-pixel shift"), Sample.Equals(Pixel, .0001f));
			if (X == 0 || Y == 0 || X == Surface.Resolution - 1 || Y == Surface.Resolution - 1)
			{ TestEqual(TEXT("Texture border is invalid, never clamps ground into void"), Pixel.Z, 0.f); }
			if (Pixel.Z <= .5f) { continue; }
			++Valid;
			const FVector2D P = WorldXY - FVector2D(ActorOrigin.X, ActorOrigin.Y) - Room.PlanarCenter;
			TestTrue(TEXT("Planar triangle height at pixel center"), FMath::Abs(Pixel.X - (35. + .12 * P.X + .09 * P.Y)) < .001);
			TestEqual(TEXT("Dry island has no false water"), Pixel.Y, Builder::NoSurfaceHeight);
		}
	}
	TestTrue(TEXT("Fixture covers usable terrain"), Valid > 2000);
	FVector4f Sample;
	TestFalse(TEXT("Concave cutout is outside"), Builder::SampleNearest(Surface, Pixels, Room.PlanarCenter + FVector2D(ActorOrigin.X + 400, ActorOrigin.Y + 500), Sample));
	TestFalse(TEXT("Outside texture UV is rejected"), Builder::SampleNearest(Surface, Pixels, FVector2D(Surface.Origin.X - 1., Surface.Origin.Y), Sample));
	const int32 CX = 20, CY = 20, N = Surface.Resolution;
	const FVector2D Step = Surface.GetPixelSize();
	const FVector Normal(-(Pixels[CY * N + CX + 1].X - Pixels[CY * N + CX - 1].X) / (2. * Step.X),
		-(Pixels[(CY + 1) * N + CX].X - Pixels[(CY - 1) * N + CX].X) / (2. * Step.Y), 1.);
	TestTrue(TEXT("GPU central differences reconstruct the terrain slope"), Normal.GetSafeNormal().Equals(FVector(-.12, -.09, 1).GetSafeNormal(), .0001));

	FAscendSkyRoom Upper = Room;
	Upper.Id = 8; Upper.FloorIndex = 3; Upper.Elevation += 3500.f;
	TArray<FVector> UpperVertices = Vertices;
	for (FVector& V : UpperVertices) { V.Z += 3500.; }
	FAscendSkyParticleSurface UpperSurface; TArray<FVector4f> UpperPixels;
	TestTrue(TEXT("Overlapping upper island builds separately"), Builder::Rasterize(UpperVertices, Indices, Upper, ActorOrigin, UpperSurface, UpperPixels, 64));
	TestTrue(TEXT("Relative heights do not inherit another floor"), UpperPixels == Pixels);
	TestEqual(TEXT("Stacked floors have distinct world base height"), UpperSurface.Origin.Z - Surface.Origin.Z, 3500.);
	TestEqual(TEXT("Stacked floors have distinct identity"), UpperSurface.FloorIndex, 3);

	FAscendSkyParticleSurface GPU;
	TestTrue(TEXT("Runtime texture builds"), Builder::Build(GetTransientPackage(), Vertices, Indices, Room, ActorOrigin, GPU, 64));
	if (TestNotNull(TEXT("Runtime texture retained"), GPU.Texture.Get()))
	{
		TestEqual(TEXT("Full float RGBA texture"), GPU.Texture->GetPixelFormat(), PF_A32B32G32R32F);
		TestEqual(TEXT("No sentinel interpolation"), GPU.Texture->Filter.GetValue(), TF_Nearest);
		TestFalse(TEXT("Height data is linear"), GPU.Texture->SRGB);
		TestTrue(TEXT("Texture is transient"), GPU.Texture->HasAnyFlags(RF_Transient));
	}
	TArray<int32> Broken = Indices; Broken[0] = Vertices.Num();
	TestFalse(TEXT("Invalid indices fail safely"), Builder::Rasterize(Vertices, Broken, Room, ActorOrigin, GPU, UpperPixels, 64));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSkyParticleSurfaceTerrainTest, "Ascend.World.SkyCity.ParticleSurfaceTerrain", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSkyParticleSurfaceTerrainTest::RunTest(const FString&)
{
	using namespace SkyParticleSurfaceTests;
	auto* Config = NewObject<UAscendSkyCityConfig>();
	Config->bUseLandscapeComposition = true; Config->RoomSize = 6000.f; Config->GridSpacing = 10400.f; Config->TerrainCellSize = 110.f;
	const auto Rooms = FAscendSkyCityLayout::Generate(*Config, 1729);
	const FVector ActorOrigin(321., -456., 789.);
	int32 Tested = 0, WetSamples = 0, DrySamples = 0;
	for (const FAscendSkyRoom& Room : Rooms)
	{
		if (!Room.bWaterGarden || Tested >= 2) { continue; }
		++Tested;
		TArray<FVector> Top, Water; TArray<int32> TopIndices, WaterIndices;
		BuildGardenFixture(Room, Config->TerrainCellSize, Top, TopIndices, Water, WaterIndices);
		FAscendSkyParticleSurface Surface; TArray<FVector4f> Pixels;
		if (!TestTrue(TEXT("Garden terrain rasterizes"), Builder::Rasterize(Top, TopIndices, Room, ActorOrigin, Surface, Pixels))) { return false; }
		FRandomStream Random(503 + Room.Id);
		for (int32 S = 0; S < 150; ++S)
		{
			const int32 X = Random.RandRange(0, Surface.Resolution - 1), Y = Random.RandRange(0, Surface.Resolution - 1);
			const FVector4f Pixel = Pixels[Y * Surface.Resolution + X];
			const FVector2D P = Builder::PixelWorldPosition(Surface, X, Y) - FVector2D(ActorOrigin.X, ActorOrigin.Y);
			double GroundZ, WaterZ;
			const bool bGroundHit = TraceHeight(Top, TopIndices, P, GroundZ);
			TestEqual(TEXT("Island mask follows collision triangle footprint"), Pixel.Z > .5f, bGroundHit);
			if (!bGroundHit) { continue; }
			TestTrue(TEXT("Raster height differs from real triangle intersection by less than 0.01 cm"), FMath::Abs(Surface.Origin.Z + Pixel.X - (GroundZ + ActorOrigin.Z)) < .01);
			const bool bWaterHit = TraceHeight(Water, WaterIndices, P, WaterZ);
			TestEqual(TEXT("Water mask follows rendered clipped water mesh"), Pixel.Y > Builder::NoSurfaceHeight + 1.f, bWaterHit);
			if (bWaterHit)
			{
				++WetSamples;
				TestTrue(TEXT("Floating height matches real water triangles"), FMath::Abs(Surface.Origin.Z + Pixel.Y - (WaterZ + ActorOrigin.Z)) < .01);
			}
			else { ++DrySamples; }
		}
	}
	TestEqual(TEXT("Two water islands checked"), Tested, 2);
	TestTrue(TEXT("Fixture sampled water"), WetSamples > 2);
	TestTrue(TEXT("Fixture sampled dry ground"), DrySamples > 30);
	return true;
}
#endif
