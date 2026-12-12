#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"
#include "World/SkyCity/AscendSkyCityPortal.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSkyCityPortalRulesTest,"Ascend.World.SkyCity.PortalProgressionAndPresentation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FAscendSkyCityPortalRulesTest::RunTest(const FString&)
{
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("SkyPortalRulesTest")),nullptr,true,ERHIFeatureLevel::Num,&Init);
    if (!TestNotNull(TEXT("Isolated portal world"),World)) { return false; }
    auto* Dungeon=World->SpawnActor<AAscendSkyCityDungeon>();
    Dungeon->Config=NewObject<UAscendSkyCityConfig>(Dungeon);
    Dungeon->RoguelikeRun=nullptr;
    Dungeon->Rooms.SetNum(3);
    for(int32 I=0;I<3;++I) { Dungeon->Rooms[I].Id=I; }
    Dungeon->Rooms[0].Neighbours={1};
    Dungeon->Rooms[0].State=EAscendSkyRoomState::Cleared;
    Dungeon->Rooms[1].Neighbours={0};
    Dungeon->Rooms[1].Kind=EAscendSkyRoomKind::Boss;
    Dungeon->Rooms[1].FloorIndex=1;
    Dungeon->CurrentRoomId=0;
    auto* Portal=World->SpawnActor<AAscendSkyCityPortal>();
    Portal->Dungeon=Dungeon; Portal->SourceRoomId=0; Portal->TargetRoomId=1;

    TestFalse(TEXT("Generation must finish before travel"),Dungeon->CanUseIslandPortal(0,1));
    Dungeon->bRuntimeReady=true;
    TestTrue(TEXT("Cleared source opens its adjacent exit"),Dungeon->CanUseIslandPortal(0,1));
    TestTrue(TEXT("Focused portal readiness uses the same progression gate"),Portal->IsTravelReady());
    TestFalse(TEXT("A nonadjacent island cannot become a teleport destination"),Dungeon->CanUseIslandPortal(0,2));
    TestFalse(TEXT("An exit on a different source island is unavailable"),Dungeon->CanUseIslandPortal(1,0));
    TestEqual(TEXT("Destination type follows the adjacent room"),Portal->GetDestinationKind(),EAscendSkyPortalKind::Boss);
    TestTrue(TEXT("Cross-floor portal exposes ascending navigation"),Portal->IsAscending());
    TestFalse(TEXT("Ascending cannot also be descending"),Portal->IsDescending());
    TestTrue(TEXT("Chinese destination includes floor and room type"),Portal->GetDestinationText().ToString().Contains(TEXT("首领")) && Portal->GetDestinationText().ToString().Contains(TEXT("第2层")));
    TestEqual(TEXT("Unvisited destination has an unexplored state"),Portal->GetVisualState(),EAscendSkyPortalState::Unexplored);
    const FLinearColor BossColor=Portal->GetPortalColor();

    Dungeon->LockedRoomId=0;
    TestFalse(TEXT("Battle seal overrides a cleared state"),Dungeon->CanUseIslandPortal(0,1));
    TestFalse(TEXT("Battle seal also blocks return-to-city"),Dungeon->CanUseReturnPortal(0));
    TestEqual(TEXT("Battle seal is explicitly presented"),Portal->GetVisualState(),EAscendSkyPortalState::Sealed);
    TestTrue(TEXT("Nearby locked entrance explains remaining enemies"),Portal->GetBlockedReason().ToString().Contains(TEXT("清除剩余")));
    TestFalse(TEXT("Sealed entrance has a different visible color"),Portal->GetPortalColor().Equals(BossColor));
    Dungeon->LockedRoomId=INDEX_NONE;
    Dungeon->NextPortalUseAt=1.f;
    TestFalse(TEXT("Cooldown blocks immediate island reuse"),Portal->IsTravelReady());
    TestFalse(TEXT("Cooldown also blocks return-to-city"),Dungeon->CanUseReturnPortal(0));
    Dungeon->NextPortalUseAt=0.f;
    Dungeon->bTravelRequested=true;
    TestFalse(TEXT("Pending level travel cannot start another portal"),Portal->IsTravelReady());
    Dungeon->bTravelRequested=false;

    Dungeon->Rooms[0].State=EAscendSkyRoomState::Fighting;
    TestFalse(TEXT("Finishing the encounter is required even without an explicit seal"),Dungeon->CanUseIslandPortal(0,1));
    Dungeon->Rooms[0].State=EAscendSkyRoomState::Failed;
    TestFalse(TEXT("Failed source cannot skip into an unvisited island"),Dungeon->CanUseIslandPortal(0,1));
    Dungeon->Rooms[1].State=EAscendSkyRoomState::Cleared;
    TestTrue(TEXT("Failed generation retains escape to a cleared neighbor"),Dungeon->CanUseIslandPortal(0,1));
    TestEqual(TEXT("Cleared destination is distinct from unexplored"),Portal->GetVisualState(),EAscendSkyPortalState::Cleared);
    Dungeon->Rooms[1].State=EAscendSkyRoomState::Unvisited;
    Dungeon->Rooms[1].bVisited=true;
    TestEqual(TEXT("Visited but uncleared destination remains explicit"),Portal->GetVisualState(),EAscendSkyPortalState::Visited);

    auto* Return=World->SpawnActor<AAscendSkyCityPortal>();
    Return->SetOwner(Dungeon); Return->SourceRoomId=0;
    TestEqual(TEXT("Owned return entrance uses the same presentation family"),Return->GetDestinationKind(),EAscendSkyPortalKind::Return);
    TestTrue(TEXT("Return entrance is recognized as SkyCity, without an internal target"),Return->IsSkyCityPortal());
    TestTrue(TEXT("Return prompt is Chinese"),Return->GetDestinationText().ToString()==TEXT("返回主城"));
    auto* MainCity=World->SpawnActor<AAscendSkyCityPortal>();
    TestFalse(TEXT("Main-city entry is excluded from SkyCity input/presentation"),MainCity->IsSkyCityPortal());
    TestFalse(TEXT("No local player or viewport cannot accidentally interact"),AAscendSkyCityPortal::TryInteractFocusedPortal(World));

    const EAscendSkyPortalKind Kinds[]={EAscendSkyPortalKind::Combat,EAscendSkyPortalKind::Elite,EAscendSkyPortalKind::Rest,EAscendSkyPortalKind::Boss,EAscendSkyPortalKind::Start,EAscendSkyPortalKind::Return};
    TArray<TArray<TArray<FVector2D>>> Glyphs;
    for(const auto Kind:Kinds)
    {
        const auto Glyph=AAscendSkyCityPortal::GetKindGlyph(Kind);
        TestFalse(TEXT("Each destination has a shape independent of color/text"),Glyph.IsEmpty());
        for(const auto& Stroke:Glyph)
        {
            TestTrue(TEXT("Every glyph stroke is drawable"),Stroke.Num()>=2);
            for(const auto& Point:Stroke) { TestTrue(TEXT("Glyph coordinates remain finite and normalized"),!Point.ContainsNaN() && Point.GetAbsMax()<=1.01); }
        }
        for(const auto& Earlier:Glyphs) { TestFalse(TEXT("Destination types never reuse the same glyph"),Earlier==Glyph); }
        Glyphs.Add(Glyph);
    }
    World->DestroyWorld(false);
    return true;
}
#endif
