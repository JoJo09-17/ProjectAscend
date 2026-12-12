#include "World/Journey/AscendJourneyTerrainDefinition.h"

UAscendJourneyTerrainDefinition::UAscendJourneyTerrainDefinition()
{
    MainPath={FVector(0,0,0),FVector(15000,4000,-100),FVector(32000,6000,-400),
        FVector(49000,-2000,-700),FVector(65000,5000,-1000),FVector(81000,0,-1300),FVector(99000,5000,-1700)};
    for (int32 Index=0;Index<MainPath.Num();++Index)
    {
        FAscendJourneyLandPatch Patch;
        Patch.PatchId=FName(*FString::Printf(TEXT("Highland.%d"),Index));
        Patch.Center=FVector2D(MainPath[Index]); Patch.HalfSize=FVector2D(9800,9000);
        LandPatches.Add(Patch);
    }
    FAscendJourneyLandPatch Spur; Spur.PatchId=TEXT("SouthernSpur"); Spur.Center=FVector2D(72000,-11000);
    Spur.HalfSize=FVector2D(7200,8500); LandPatches.Add(Spur);
    FAscendJourneyLandPatch NorthSpur; NorthSpur.PatchId=TEXT("NorthernSpur"); NorthSpur.Center=FVector2D(28000,14000);
    NorthSpur.HalfSize=FVector2D(5000,4500); LandPatches.Add(NorthSpur);
    FAscendJourneyTrail North; North.Points={MainPath[2],FVector(28000,14000,-450)}; Branches.Add(North);
    FAscendJourneyTrail South; South.Points={MainPath[5],FVector(72000,-12000,-1400)}; Branches.Add(South);
    for (const int32 Segment:{1,3,5})
    {
        FAscendJourneyBridge Bridge;
        Bridge.Start=FMath::Lerp(MainPath[Segment],MainPath[Segment+1],.40f);
        Bridge.End=FMath::Lerp(MainPath[Segment],MainPath[Segment+1],.58f);
        Bridges.Add(Bridge);
    }
}

float UAscendJourneyTerrainDefinition::GetMainPathLength() const
{
    if (bMirrorTideEntry) { return 2800.f; }
    float Length=0.f;
    for (int32 I=1;I<MainPath.Num();++I) { Length+=FVector::Distance(MainPath[I-1],MainPath[I]); }
    return Length;
}

bool UAscendJourneyTerrainDefinition::IsValidDefinition() const
{
    if (bUseBasinLandscape && (BasinCenter.ContainsNaN() || BasinCenter.GetAbsMax()>200000.f ||
        BasinHalfSize.ContainsNaN() || BasinHalfSize.GetMin()<10000.f || BasinHalfSize.GetMax()>100000.f ||
        !FMath::IsFinite(BasinFloorHeight) || FMath::Abs(BasinFloorHeight)>50000.f ||
        !FMath::IsFinite(BasinRimHeight) || BasinRimHeight<BasinFloorHeight+1000.f || BasinRimHeight>BasinFloorHeight+20000.f))
    { return false; }
    if (!FMath::IsFinite(GridSpacing) || GridSpacing<200.f || GridSpacing>1000.f ||
        !FMath::IsFinite(CliffDepth) || CliffDepth<500.f || CliffDepth>15000.f ||
        !FMath::IsFinite(CloudSeaHeight) || !FMath::IsFinite(MainPathWidth) || MainPathWidth<300.f || MainPathWidth>5000.f ||
        DescentWellCenter.ContainsNaN() || !FMath::IsFinite(DescentWellRadius) || DescentWellRadius<800.f || DescentWellRadius>5000.f ||
        TreeBudget<0 || TreeBudget>256 || GrassBudget<0 || GrassBudget>2500000 || RockBudget<0 || RockBudget>512 ||
        !FMath::IsFinite(GrassSpacing) || GrassSpacing<80.f || GrassSpacing>500.f ||
        !FMath::IsFinite(GrassHeight) || GrassHeight<20.f || GrassHeight>180.f ||
        !FMath::IsFinite(GrassCoverageWidth) || GrassCoverageWidth<1000.f || GrassCoverageWidth>12000.f ||
        !FMath::IsFinite(GrassCullDistance) || GrassCullDistance<100.f ||
        !FMath::IsFinite(PropCullDistance) || PropCullDistance<100.f) { return false; }
    if (bMirrorTideEntry) { return true; }
    if (MainPath.Num()<2 || MainPath.Num()>32 || LandPatches.IsEmpty() || LandPatches.Num()>24 || Bridges.Num()>12 || Branches.Num()>8) { return false; }
    for (const auto& Point:MainPath) { if (Point.ContainsNaN() || Point.GetAbsMax()>250000.f) { return false; } }
    for(int32 I=1;I<MainPath.Num();++I) { if (FVector::Dist2D(MainPath[I-1],MainPath[I])<200.f) { return false; } }
    for (const auto& Patch:LandPatches)
    {
        if (Patch.Center.ContainsNaN() || Patch.HalfSize.ContainsNaN() || Patch.HalfSize.X<1500.f || Patch.HalfSize.Y<1500.f ||
            Patch.HalfSize.GetMax()>30000.f || Patch.Center.GetAbsMax()>200000.f ||
            !FMath::IsFinite(Patch.Relief) || Patch.Relief<0.f || Patch.Relief>1500.f ||
            !FMath::IsFinite(Patch.ElevationOffset) || FMath::Abs(Patch.ElevationOffset)>3000.f) { return false; }
    }
    for (const auto& Branch:Branches)
    {
        if (Branch.Points.Num()<2 || Branch.Points.Num()>16 || !FMath::IsFinite(Branch.Width) || Branch.Width<300.f || Branch.Width>5000.f) { return false; }
        for (const auto& Point:Branch.Points) { if (Point.ContainsNaN() || Point.GetAbsMax()>250000.f) { return false; } }
        for(int32 I=1;I<Branch.Points.Num();++I) { if (FVector::Dist2D(Branch.Points[I-1],Branch.Points[I])<200.f) { return false; } }
    }
    for (const auto& Bridge:Bridges)
    {
        if (Bridge.Start.ContainsNaN() || Bridge.End.ContainsNaN() || FVector::Dist2D(Bridge.Start,Bridge.End)<200.f ||
            FVector::Dist2D(Bridge.Start,Bridge.End)>12000.f || !FMath::IsFinite(Bridge.Width) || Bridge.Width<600.f || Bridge.Width>3000.f ||
            !FMath::IsFinite(Bridge.RailHeight) || Bridge.RailHeight<90.f || Bridge.RailHeight>200.f ||
            !FMath::IsFinite(Bridge.Sag) || Bridge.Sag<0.f || Bridge.Sag>300.f ||
            !FMath::IsFinite(Bridge.SupportDepth) || Bridge.SupportDepth<0.f || Bridge.SupportDepth>8000.f) { return false; }
    }
    return true;
}
