#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/SkyCity/AscendSkyCityWFC.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSkyWFCTest,"Ascend.World.SkyCity.WFCGrammar",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSkyWFCTest::RunTest(const FString&)
{
    auto* Config=NewObject<UAscendSkyCityConfig>(); Config->ResetIslandStylesToDefaults();
    TSet<int32> EntryChoices;
    for (int32 Seed=-24;Seed<104;++Seed)
    {
        Config->FloorCount=1+FMath::Abs(Seed)%6;
        Config->MinIslandsPerFloor=Config->MaxIslandsPerFloor=4+FMath::Abs(Seed)%5;
        const auto Rooms=FAscendSkyCityLayout::Generate(*Config,Seed);
        FString Error;
        if (!TestTrue(TEXT("WFC keeps all spatial and gameplay invariants"),FAscendSkyCityLayout::Validate(Rooms,Error))) { AddError(Error); return false; }
        EntryChoices.Add(int32(Rooms[0].Theme));
        for (const auto& R : Rooms)
        {
            TestFalse(TEXT("Valid edited DA uses custom styles"),R.bUsedDefaultStyles);
            const auto Style=FAscendSkyCityLayout::GetStyle(*Config,R);
            TestEqual(TEXT("Visible shape uses selected WFC state"),R.FootprintVariant,int32(Style.Theme));
            TestEqual(TEXT("Shape uses configured radial sample count"),R.Footprint.Num(),Style.RadialProfile.Num());
            for (int32 N : R.Neighbours) { TestTrue(TEXT("Every portal satisfies both adjacency rules"),FAscendSkyCityWFC::Compatible(Style,FAscendSkyCityLayout::GetStyle(*Config,Rooms[N]))); }
        }
    }
    TestEqual(TEXT("Entry style is not a fixed cyclic assignment"),EntryChoices.Num(),2);
    Config->MinIslandsPerFloor=Config->MaxIslandsPerFloor=6;Config->FloorCount=2;
    auto Rooms=FAscendSkyCityLayout::Generate(*Config,23451);
    auto Broken=Config->IslandStyles;
    for (auto& Style : Broken) { Style.AllowedNeighbours={Style.Theme}; }
    int32 Backtracks=0;
    TestFalse(TEXT("Contradictory grammar is rejected rather than random-picked"),FAscendSkyCityWFC::Solve(Rooms,Broken,1,1000,Backtracks));
    TestFalse(TEXT("Exhausted search budget fails cleanly"),FAscendSkyCityWFC::Solve(Rooms,Config->IslandStyles,1,0,Backtracks));
    Broken=Config->IslandStyles;Broken[0].RadialProfile.Reset();
    TestFalse(TEXT("Malformed silhouettes rejected before generation"),FAscendSkyCityWFC::Solve(Rooms,Broken,1,1000,Backtracks));
    // Changing a style's silhouette really changes geometry while retaining portal connectivity.
    const auto Original=FAscendSkyCityLayout::Generate(*Config,992);
    Config->IslandStyles[1].Stretch=FVector2D(1.2,1.4);
    const auto Edited=FAscendSkyCityLayout::Generate(*Config,992);
    for (int32 I=0;I<Original.Num();++I)
    {
        TestTrue(TEXT("Art grammar changes do not rewrite the portal graph"),Original[I].Neighbours==Edited[I].Neighbours);
        if (Original[I].Theme==EAscendSkyIslandTheme::LongGrove) { TestFalse(TEXT("DA silhouette edits reach island vertices"),Original[I].Footprint==Edited[I].Footprint); }
    }
    return true;
}
#endif
