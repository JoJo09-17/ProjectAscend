#include "World/Journey/AscendJourneyDefinition.h"
#include "Misc/PackageName.h"

namespace
{
bool ValidMap(const TSoftObjectPtr<UWorld>& Map)
{
    return !Map.IsNull() && FPackageName::IsValidLongPackageName(Map.ToSoftObjectPath().GetLongPackageName());
}
}

UAscendJourneyDefinition::UAscendJourneyDefinition()
{
    DisplayName=FText::FromString(TEXT("风之层 · 天穹庭"));
    WorldMap=TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Journey/L_Tianqiong.L_Tianqiong")));
    DescentMap=TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Journey/L_MirrorTideEntry.L_MirrorTideEntry")));
    RequiredRepairIds={TEXT("WindwayWest"),TEXT("LiftEast")};
    RequiredDungeonIds={TEXT("SkyCitySideHall")};
    auto Add=[this](const TCHAR* Id,EAscendJourneyPointKind Kind,const TCHAR* Title,FVector Location,const TCHAR* Description)
    {
        FAscendJourneyPoint Point;Point.PointId=Id;Point.Kind=Kind;Point.Title=FText::FromString(Title);
        Point.Location=Location;Point.Description=FText::FromString(Description);Points.Add(Point);
    };
    Add(TEXT("Camp.WindwayStation"),EAscendJourneyPointKind::Camp,TEXT("顺风旅站"),FVector(0,0,0),TEXT("旅程的起点。激活旅站后，失败会在此恢复。"));
    Add(TEXT("Record.WindmillVillage"),EAscendJourneyPointKind::Record,TEXT("风车村"),FVector(15000,4000,0),TEXT("风车与吊索货台沿着旅路排列，远处的光井贯通更深的世界。"));
    Add(TEXT("WindwayWest"),EAscendJourneyPointKind::Repair,TEXT("修复西侧风桥"),FVector(32000,6000,0),TEXT("修复沿途风桥，让通往下行之门的旅路重新连通。"));
    Add(TEXT("Camp.SuspensionLookout"),EAscendJourneyPointKind::Camp,TEXT("悬桥望台"),FVector(49000,-2000,0),TEXT("在悬桥旁激活新的归营地点。"));
    Add(TEXT("SkyCitySideHall"),EAscendJourneyPointKind::Dungeon,TEXT("天空城侧殿"),FVector(65000,5000,0),TEXT("进入独立随机遗迹。首通会永久记入本章，局内强化在离开时结束。"));
    Add(TEXT("LiftEast"),EAscendJourneyPointKind::Repair,TEXT("修复东侧升降道"),FVector(81000,0,0),TEXT("修好升降道，为旅队打开可靠的下行旅路。"));
    Add(TEXT("Gate.MirrorTide"),EAscendJourneyPointKind::Descent,TEXT("镜潮降阶门"),FVector(99000,5000,0),TEXT("完成两处修复与天空城侧殿首通后，下降之路永久开启。"));
    Add(TEXT("CloudOverlook"),EAscendJourneyPointKind::Record,TEXT("云海眺望台"),FVector(28000,14000,0),TEXT("风从云海上掠过，透过光井可以看见下一层的湖光。"));
    Add(TEXT("OldLift"),EAscendJourneyPointKind::Record,TEXT("旧升降台"),FVector(72000,-12000,0),TEXT("旧旅人留下的石刻记录着这条上下往来的路。"));
    FAscendJourneyDungeon Dungeon;Dungeon.DungeonId=TEXT("SkyCitySideHall");Dungeon.EntrancePointId=TEXT("SkyCitySideHall");
    Dungeon.Map=TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Journey/L_SkyCitySideHall.L_SkyCitySideHall")));Dungeons.Add(Dungeon);
    DescentArrivalPoint.PointId=TEXT("Arrival.MirrorTide");DescentArrivalPoint.Kind=EAscendJourneyPointKind::Return;
    DescentArrivalPoint.Title=FText::FromString(TEXT("返回天穹庭"));
    DescentArrivalPoint.Description=FText::FromString(TEXT("镜潮庭的入口远景。沿归途可以返回已开启的天穹降阶门。"));
}

const FAscendJourneyPoint* UAscendJourneyDefinition::GetPoint(FName PointId) const
{
    return Points.FindByPredicate([PointId](const FAscendJourneyPoint& Point){return Point.PointId==PointId;});
}

const FAscendJourneyDungeon* UAscendJourneyDefinition::GetDungeon(FName DungeonId) const
{
    return Dungeons.FindByPredicate([DungeonId](const FAscendJourneyDungeon& Dungeon){return Dungeon.DungeonId==DungeonId;});
}

bool UAscendJourneyDefinition::FindPoint(FName PointId,FAscendJourneyPoint& OutPoint) const
{
    if(const auto* Point=GetPoint(PointId)) {OutPoint=*Point;return true;}
    OutPoint=FAscendJourneyPoint();return false;
}

bool UAscendJourneyDefinition::FindDungeon(FName DungeonId,FAscendJourneyDungeon& OutDungeon) const
{
    if(const auto* Dungeon=GetDungeon(DungeonId)) {OutDungeon=*Dungeon;return true;}
    OutDungeon=FAscendJourneyDungeon();return false;
}

bool UAscendJourneyDefinition::Validate(FText& OutError) const
{
    auto Error=[&OutError](const TCHAR* Text){OutError=FText::FromString(Text);return false;};
    if(ChapterId.IsNone() || RegionId.IsNone() || !ValidMap(WorldMap) || !ValidMap(DescentMap) || WorldMap==DescentMap)
        return Error(TEXT("旅程章节、地区或地图引用无效。"));
    if(!FMath::IsFinite(FallDamageFraction) || FallDamageFraction<0.f || FallDamageFraction>1.f ||
        !FMath::IsFinite(FallRecoveryDepth) || FallRecoveryDepth<100.f) return Error(TEXT("坠落恢复配置无效。"));
    if(Points.IsEmpty() || Points.Num()>512 || Dungeons.IsEmpty() || Dungeons.Num()>64)
        return Error(TEXT("旅程交互点或遗迹数量无效。"));
    TSet<FName> PointIds;
    for(const auto& Point:Points)
    {
        if(Point.PointId.IsNone() || PointIds.Contains(Point.PointId) || Point.Location.ContainsNaN() || Point.Rotation.ContainsNaN() ||
            !FMath::IsFinite(Point.Radius) || Point.Radius<50.f || Point.Radius>1000.f || uint8(Point.Kind)>uint8(EAscendJourneyPointKind::Return))
            return Error(TEXT("旅程交互点ID重复、位置或范围无效。"));
        PointIds.Add(Point.PointId);
    }
    const auto* Camp=GetPoint(DefaultCampId);
    if(!Camp || Camp->Kind!=EAscendJourneyPointKind::Camp) return Error(TEXT("默认营地必须对应有效营地点。"));
    if(DescentArrivalPoint.PointId.IsNone() || PointIds.Contains(DescentArrivalPoint.PointId) ||
        DescentArrivalPoint.Kind!=EAscendJourneyPointKind::Return || DescentArrivalPoint.Location.ContainsNaN() ||
        DescentArrivalPoint.Rotation.ContainsNaN() || !FMath::IsFinite(DescentArrivalPoint.Radius) ||
        DescentArrivalPoint.Radius<50.f || DescentArrivalPoint.Radius>1000.f)
        return Error(TEXT("下降目标地图的独立落点配置无效。"));
    const auto* ReturnPoint=GetPoint(DescentReturnPointId);
    if(!ReturnPoint || ReturnPoint->Kind!=EAscendJourneyPointKind::Descent) return Error(TEXT("下降后的归途必须指向本章降阶门。"));
    TSet<FName> DungeonIds,Entrances;
    for(const auto& Dungeon:Dungeons)
    {
        const auto* Entrance=GetPoint(Dungeon.EntrancePointId);
        if(Dungeon.DungeonId.IsNone() || DungeonIds.Contains(Dungeon.DungeonId) || Entrances.Contains(Dungeon.EntrancePointId) ||
            !Entrance || Entrance->Kind!=EAscendJourneyPointKind::Dungeon || !ValidMap(Dungeon.Map) || Dungeon.Map==WorldMap || Dungeon.Map==DescentMap)
            return Error(TEXT("遗迹ID、入口或地图配置无效。"));
        DungeonIds.Add(Dungeon.DungeonId);Entrances.Add(Dungeon.EntrancePointId);
    }
    TSet<FName> Requirements;
    for(FName Id:RequiredRepairIds)
    {
        const auto* Point=GetPoint(Id);
        if(!Point || Point->Kind!=EAscendJourneyPointKind::Repair || Requirements.Contains(Id)) return Error(TEXT("必要修复点配置无效。"));
        Requirements.Add(Id);
    }
    Requirements.Reset();
    for(FName Id:RequiredDungeonIds)
    {
        if(!DungeonIds.Contains(Id) || Requirements.Contains(Id)) return Error(TEXT("必要遗迹配置无效。"));
        Requirements.Add(Id);
    }
    if(RequiredRepairIds.IsEmpty() && RequiredDungeonIds.IsEmpty()) return Error(TEXT("章节必须配置至少一个完成目标。"));
    OutError=FText::GetEmpty();return true;
}
