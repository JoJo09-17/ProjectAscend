#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/SkyCity/AscendSkyCityHUD.h"
#include "World/SkyCity/AscendSkyCityLayout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSkyCityMapTest, "Ascend.World.SkyCity.MapProjectionAndDiscovery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSkyCityMapTest::RunTest(const FString&)
{
	using HUD = UAscendSkyCityHUD;
	TestEqual(TEXT("Camera +X: forward is map up"), HUD::ProjectToMapAxes(FVector2D(100, 0), FVector2D(1, 0)), FVector2D(0, -100));
	TestEqual(TEXT("Camera +X: +Y is map right"), HUD::ProjectToMapAxes(FVector2D(0, 100), FVector2D(1, 0)), FVector2D(100, 0));
	TestEqual(TEXT("Camera +Y: +X is map left"), HUD::ProjectToMapAxes(FVector2D(100, 0), FVector2D(0, 1)), FVector2D(-100, 0));
	TestEqual(TEXT("Camera +Y: forward is map up"), HUD::ProjectToMapAxes(FVector2D(0, 100), FVector2D(0, 1)), FVector2D(0, -100));
	TestEqual(TEXT("Vertical or absent camera uses stable +X fallback"), HUD::ProjectToMapAxes(FVector2D(100, 0), FVector2D::ZeroVector), FVector2D(0, -100));
	TestTrue(TEXT("Camera pitch cannot change map scale"), HUD::ProjectToMapAxes(FVector2D(100, 0), FVector2D(.707, 0)).Equals(FVector2D(0, -100), .000001));

	TArray<FAscendSkyRoom> Rooms;
	Rooms.SetNum(2);
	Rooms[0].Id = 0;
	Rooms[0].bDiscovered = Rooms[0].bVisited = true;
	Rooms[0].PlanarCenter = FVector2D(800, 300);
	Rooms[0].Footprint = { FVector2D(-500, -400), FVector2D(600, -300), FVector2D(350, 500), FVector2D(-400, 550) };
	Rooms[1].Id = 1;
	Rooms[1].Kind = EAscendSkyRoomKind::Boss;
	Rooms[1].PlanarCenter = FVector2D(100000, -100000);
	Rooms[1].Footprint = Rooms[0].Footprint;
	const FBox2D First = HUD::ComputeKnownBounds(Rooms, FVector2D::ZeroVector, FVector2D(1, 0), 0);
	TestEqual(TEXT("Bounds use real room shape and camera axes"), First.Min, FVector2D(-100, -1400));
	TestEqual(TEXT("Bounds also retain actual player"), First.Max, FVector2D(850, 0));
	Rooms[1].PlanarCenter = FVector2D(-900000, 900000);
	const FBox2D HiddenMoved = HUD::ComputeKnownBounds(Rooms, FVector2D::ZeroVector, FVector2D(1, 0), 0);
	TestEqual(TEXT("Hidden room cannot change minimum bounds"), HiddenMoved.Min, First.Min);
	TestEqual(TEXT("Hidden room cannot change maximum bounds"), HiddenMoved.Max, First.Max);
	TestFalse(TEXT("Distant undiscovered boss retains its hidden type"), HUD::CanRevealRoomType(Rooms[1]));
	Rooms[1].bDiscovered = true;
	TestTrue(TEXT("Discovered adjacent boss reveals its route type before entry"), HUD::CanRevealRoomType(Rooms[1]));
	const FBox2D Discovered = HUD::ComputeKnownBounds(Rooms, FVector2D::ZeroVector, FVector2D(1, 0), 0);
	TestTrue(TEXT("A discovered platform is included"), Discovered.GetSize().X > First.GetSize().X);
	Rooms[1].bVisited = true;
	TestTrue(TEXT("Entering a discovered room preserves its revealed type"), HUD::CanRevealRoomType(Rooms[1]));
	Rooms[1].FloorIndex = 1;
	const FBox2D OtherFloor = HUD::ComputeKnownBounds(Rooms, FVector2D::ZeroVector, FVector2D(1, 0), 0);
	TestEqual(TEXT("Visited islands on other floors cannot shift active-floor bounds"), OtherFloor.Min, First.Min);
	TestEqual(TEXT("Visited islands on other floors cannot shrink active-floor zoom"), OtherFloor.Max, First.Max);
	const FBox2D UpperFloor = HUD::ComputeKnownBounds(Rooms, Rooms[1].PlanarCenter, FVector2D(1, 0), 1);
	TestEqual(TEXT("Ascending switches bounds to the new floor's islands"), UpperFloor.Min, FVector2D(-400, -600));
	TestEqual(TEXT("Descending floor does not affect the new floor's framing"), UpperFloor.Max, FVector2D(550, 500));


	for (const FVector2D& Viewport : { FVector2D(1920, 1080), FVector2D(1280, 720), FVector2D(640, 360), FVector2D(320, 180) })
	{
		for (bool bExpanded : { false, true })
		{
			const FVector2D Panel = HUD::ComputePanelSize(Viewport, bExpanded);
			TestTrue(TEXT("Map stays inside viewport horizontal margins"), Panel.X > 0 && Panel.X <= Viewport.X - 24.);
			TestTrue(TEXT("Map stays inside viewport vertical margins"), Panel.Y > 0 && Panel.Y <= Viewport.Y - 24.);
			TestTrue(TEXT("Expanded map never becomes a whole-screen overlay"), Panel.X <= 600.);
		}
	}
	TestTrue(TEXT("Expanding makes map larger"), HUD::ComputePanelSize(FVector2D(1280, 720), true).X > HUD::ComputePanelSize(FVector2D(1280, 720), false).X);
	return true;
}
#endif
