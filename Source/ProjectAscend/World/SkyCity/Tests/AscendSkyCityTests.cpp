#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/SkyCity/AscendSkyCityLayout.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSkyTierTest,"Ascend.World.SkyCity.TieredPortalLayout",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSkyTierTest::RunTest(const FString&)
{
    auto* Config=NewObject<UAscendSkyCityConfig>();
    for (int32 Seed=1;Seed<=512;++Seed)
    {
        Config->FloorCount=Seed%6+1; Config->MinIslandsPerFloor=4; Config->MaxIslandsPerFloor=Seed%5+4;
        Config->LoopChance=Seed%2 ? 0.f : 1.f;
        const auto A=FAscendSkyCityLayout::Generate(*Config,Seed), B=FAscendSkyCityLayout::Generate(*Config,Seed);
        FString Error;
        if (!TestTrue(*FString::Printf(TEXT("Seed %d: %s"),Seed,*Error),FAscendSkyCityLayout::Validate(A,Error))) { AddError(Error); return false; }
        TestEqual(TEXT("Seed replay count"),A.Num(),B.Num());
        TMap<int32,int32> Counts; int32 Up=0;
        for (int32 I=0;I<A.Num();++I)
        {
            const auto& R=A[I]; Counts.FindOrAdd(R.FloorIndex)++;
            TestEqual(TEXT("All islands in one floor share its elevation"),R.Elevation,R.FloorIndex*Config->FloorHeight);
            TestTrue(TEXT("Seed repeats exact shape and center"),R.Footprint==B[I].Footprint && R.PlanarCenter==B[I].PlanarCenter);
            TestTrue(TEXT("Seed repeats pairing"),R.Neighbours==B[I].Neighbours && R.GatePoints==B[I].GatePoints);
            for (int32 N : R.Neighbours)
            {
                TestTrue(TEXT("No walkable bridges exist"),FAscendSkyCityLayout::GetBridgePolyline(A,I,N).IsEmpty());
                if (A[N].FloorIndex>R.FloorIndex) { ++Up; TestTrue(TEXT("Only exits ascend"),R.bFloorExit && A[N].bFloorEntry); }
            }
            if (R.bFloorExit)
            {
                // Reaching the exit doesn't require visiting every branch: find an entry-to-exit path.
                int32 Entry=INDEX_NONE; for (const auto& Room : A) { if (Room.FloorIndex==R.FloorIndex && Room.bFloorEntry) { Entry=Room.Id; } }
                TArray<int32> Q={Entry}; TMap<int32,int32> Depth; Depth.Add(Entry,0);
                for (int32 J=0;J<Q.Num();++J) { for (int32 N : A[Q[J]].Neighbours) { if (A[N].FloorIndex==R.FloorIndex && !Depth.Contains(N)) { Depth.Add(N,Depth[Q[J]]+1); Q.Add(N); } } }
                TestTrue(TEXT("Upward exit can be reached while optional islands remain"),Depth.FindRef(I)+1<Q.Num());
            }
        }
        TestEqual(TEXT("One connection between each pair of floors"),Up,Config->FloorCount-1);
        for (const auto& Pair : Counts) { TestTrue(TEXT("Floor size stays in configured limits"),Pair.Value>=Config->MinIslandsPerFloor && Pair.Value<=Config->MaxIslandsPerFloor); }
    }
    auto Rooms=FAscendSkyCityLayout::Generate(*Config,123); FString Error;
    Rooms[1].Elevation+=10;
    TestFalse(TEXT("Reject mismatched same-floor elevation"),FAscendSkyCityLayout::Validate(Rooms,Error));
    Rooms=FAscendSkyCityLayout::Generate(*Config,123); Rooms[0].Neighbours[0]=999;
    TestFalse(TEXT("Reject invalid portal destination"),FAscendSkyCityLayout::Validate(Rooms,Error));
    return true;
}
#endif
