#include "World/SkyCity/AscendSkyCityLayout.h"
#include "World/SkyCity/AscendSkyCityWFC.h"
#include "World/SkyCity/AscendSkyCityComposition.h"

namespace SkyCityLayout
{
double Cross(const FVector2D& A, const FVector2D& B) { return A.X*B.Y-A.Y*B.X; }
double PointSegmentDistanceSquared(const FVector2D& P, const FVector2D& A, const FVector2D& B)
{
	const FVector2D Edge=B-A;
	const double T=FMath::Clamp(FVector2D::DotProduct(P-A,Edge)/FMath::Max(Edge.SizeSquared(),1.e-9),0.,1.);
	return (P-(A+Edge*T)).SizeSquared();
}
FVector2D RayBoundary(const FAscendSkyRoom& Room, const FVector2D& Ray, int32* OutEdge=nullptr)
{
	double Nearest=TNumericLimits<double>::Max(); FVector2D Result=FVector2D::ZeroVector;
	if (OutEdge) { *OutEdge=INDEX_NONE; }
	for (int32 I=0;I<Room.Footprint.Num();++I)
	{
		const FVector2D A=Room.Footprint[I], Edge=Room.Footprint[(I+1)%Room.Footprint.Num()]-A;
		const double Denominator=Cross(Ray,Edge);
		if (FMath::Abs(Denominator)<1.e-9) { continue; }
		const double T=Cross(A,Edge)/Denominator, U=Cross(A,Ray)/Denominator;
		if (T>=0 && T<Nearest && U>=-1.e-8 && U<=1.+1.e-8)
		{
			Nearest=T; Result=Ray*T; if (OutEdge) { *OutEdge=I; }
		}
	}
	return Result;
}
void BuildFootprint(FAscendSkyRoom& Room, const FAscendSkyIslandStyle& Style, double Radius, FRandomStream& Random)
{
	Room.SilhouetteAngle=Random.FRandRange(0,360);
	const double Rotation=FMath::DegreesToRadians(Room.SilhouetteAngle);
	for (int32 I=0;I<Style.RadialProfile.Num();++I)
	{
		const double R=Radius*FMath::Clamp(Style.RadialProfile[I],.75f,1.65f)*Random.FRandRange(.975f,1.025f);
		const double Angle=2.*PI*I/Style.RadialProfile.Num();
		const FVector2D P(FMath::Cos(Angle)*R*FMath::Clamp(Style.Stretch.X,.8,1.5),FMath::Sin(Angle)*R*FMath::Clamp(Style.Stretch.Y,.8,1.5));
		Room.Footprint.Add(FVector2D(P.X*FMath::Cos(Rotation)-P.Y*FMath::Sin(Rotation),P.X*FMath::Sin(Rotation)+P.Y*FMath::Cos(Rotation)));
	}
	double Inradius=TNumericLimits<double>::Max();
	for (int32 I=0;I<Room.Footprint.Num();++I)
	{
		Inradius=FMath::Min(Inradius,FMath::Sqrt(PointSegmentDistanceSquared(FVector2D::ZeroVector,Room.Footprint[I],Room.Footprint[(I+1)%Room.Footprint.Num()])));
	}
	if (Inradius<Room.SafeCoreRadius+20.)
	{
		const double Scale=(Room.SafeCoreRadius+20.)/FMath::Max(Inradius,1.);
		for (FVector2D& P : Room.Footprint) { P*=Scale; }
	}
}
}

TArray<FAscendSkyIslandStyle> FAscendSkyCityLayout::DefaultStyles()
{
    TArray<FAscendSkyIslandStyle> Styles;
    auto Add=[&](EAscendSkyIslandTheme Theme,const TCHAR* Name,TArray<float> Profile,FVector2D Stretch,int32 Trees,int32 Rocks,int32 Shrubs,int32 Ruins,float Depth)
    {
        auto& S=Styles.AddDefaulted_GetRef(); S.Theme=Theme; S.DisplayName=FText::FromString(Name);
        S.RadialProfile=MoveTemp(Profile); S.Stretch=Stretch; S.TreeCount=Trees; S.RockCount=Rocks;
        S.ShrubCount=Shrubs; S.RuinCount=Ruins; S.DepthScale=Depth;
    };
    Add(EAscendSkyIslandTheme::Meadow,TEXT("风息草甸"),{1.10,1.16,1.08,1.04,1.03,1.15,1.19,1.08,1.02,1.01,1.10,1.13,1.03,.97,1.03,1.10},{1,1},3,5,8,0,.75f);
    Add(EAscendSkyIslandTheme::LongGrove,TEXT("长风林地"),{1.08,1.15,1.05,.96,1.01,1.12,1.13,1.01,1.12,1.18,1.06,.97,1.05,1.12,1.16,1.10},{1.43,.85},7,5,12,0,1.0f);
    Add(EAscendSkyIslandTheme::TwinCoves,TEXT("双湾花园"),{1.47,1.39,1.18,.88,.84,1.15,1.43,1.44,1.36,1.16,.91,.86,1.12,1.37,1.42,1.48},{1,1},4,8,12,0,.85f);
    Add(EAscendSkyIslandTheme::RuinGarden,TEXT("三翼遗庭"),{1.44,1.28,1.03,.89,1.12,1.43,1.40,1.10,.89,1.08,1.37,1.44,1.18,.95,.91,1.18},{1,1},2,8,6,3,1.05f);
    Add(EAscendSkyIslandTheme::WindCrag,TEXT("望风石岬"),{1.50,1.34,1.02,.93,1.02,1.08,.98,.93,1.15,1.24,1.10,.96,.90,1.06,1.32,1.58},{1.12,1.04},2,16,4,1,1.4f);
    Add(EAscendSkyIslandTheme::Crown,TEXT("云顶环庭"),{1.34,1.12,.99,1.14,1.37,1.13,1.0,1.15,1.38,1.13,.99,1.12,1.34,1.14,1.0,1.13},{1,1},4,12,6,4,1.25f);
    Styles[4].RockHeight=480.f; Styles[5].RockHeight=220.f;
    return Styles;
}

FAscendSkyIslandStyle FAscendSkyCityLayout::GetStyle(const UAscendSkyCityConfig& Config,const FAscendSkyRoom& Room)
{
    const auto Styles=Room.bUsedDefaultStyles ? DefaultStyles() : Config.IslandStyles;
    return Styles.IsValidIndex(Room.StyleIndex) ? Styles[Room.StyleIndex] : DefaultStyles()[0];
}

FIntPoint FAscendSkyCityLayout::Direction(int32 Index)
{
	static const FIntPoint Directions[]={FIntPoint(1,0),FIntPoint(0,1),FIntPoint(-1,0),FIntPoint(0,-1)};
	return Directions[Index&3];
}

TArray<FAscendSkyRoom> FAscendSkyCityLayout::Generate(const UAscendSkyCityConfig& Config, int32 Seed)
{
    using namespace SkyCityLayout;
    FRandomStream Random(Seed);
    const int32 Floors=FMath::Clamp(Config.FloorCount,1,6);
    const int32 Minimum=FMath::Clamp(Config.MinIslandsPerFloor,4,8);
    const int32 Maximum=FMath::Clamp(Config.MaxIslandsPerFloor,Minimum,8);
    const float Height=FMath::Clamp(Config.FloorHeight,1800.f,6000.f);
    const double Radius=FMath::Max(double(Config.RoomSize)*.5,FMath::Max(900.f,Config.SafeCoreRadius)/.78);
    const double StartAngle=Random.FRandRange(-35.f,35.f);
    TArray<FAscendSkyRoom> Rooms; Rooms.Reserve(Floors*Maximum);
    TArray<int32> Entries,Exits;
    auto Link=[&](int32 A,int32 B) { Rooms[A].Neighbours.AddUnique(B); Rooms[B].Neighbours.AddUnique(A); };
    for (int32 Floor=0;Floor<Floors;++Floor)
    {
        const int32 Count=Random.RandRange(Minimum,Maximum), Base=Rooms.Num();
        const int32 Spine=Floor==Floors-1 ? Count-1 : 3;
        Entries.Add(Base); Exits.Add(Base+Spine-1);
        for (int32 I=0;I<Count;++I)
        {
            auto& Room=Rooms.AddDefaulted_GetRef(); Room.Id=Base+I; Room.Cell=FIntPoint(Floor,I);
            Room.FloorIndex=Floor; Room.Elevation=Floor*Height; Room.bFloorEntry=I==0;
            Room.bFloorExit=I==Spine-1 && Floor<Floors-1; Room.bMainPath=I<Spine;
            Room.SafeCoreRadius=FMath::Max(900.f,Config.SafeCoreRadius);
            Room.PassageWidth=FMath::Clamp(Config.DoorWidth,500.f,1200.f);
            Room.EncounterSeed=Random.RandRange(1,MAX_int32);
            if (Room.Id==0) { Room.Kind=EAscendSkyRoomKind::Start; }
            else if (I==0) { Room.Kind=EAscendSkyRoomKind::Rest; }
            else if (Floor==Floors-1 && I==Spine-1) { Room.Kind=EAscendSkyRoomKind::Boss; }
            else if (Floor>0 && I==1) { Room.Kind=EAscendSkyRoomKind::Elite; }
            else if (I==Count-1 && Floor==0) { Room.Kind=EAscendSkyRoomKind::Rest; }
        }
        for (int32 I=1;I<Spine;++I) { Link(Base+I-1,Base+I); }
        for (int32 I=Spine;I<Count;++I)
        {
            const int32 ParentMax=Floor==Floors-1 ? FMath::Max(0,Spine-3) : 1;
            int32 Parent=Random.RandRange(0,ParentMax);
            if (Rooms[Base+Parent].Neighbours.Num()>=3) { Parent=Parent==0 ? 1 : 0; }
            Link(Base+Parent,Base+I);
        }
        if (Floor<Floors-1 && Count>=5 && Config.MaxLoopEdges>0 && Random.FRand()<Config.LoopChance)
        { Link(Base+Count-2,Base+Count-1); }
        if (Floor>0) { Link(Exits[Floor-1],Base); }
    }
    // Connectivity is guaranteed first. WFC collapses style domains on that portal graph,
    // then each chosen grammar builds a distinct silhouette and its matching scenery.
    bool Defaults=Config.IslandStyles.IsEmpty();
    auto Styles=Defaults ? DefaultStyles() : Config.IslandStyles;
    int32 Backtracks=0;
    if (!FAscendSkyCityWFC::Solve(Rooms,Styles,Seed^0x51ca7,FMath::Clamp(Config.WFCSearchBudget,256,100000),Backtracks))
    {
        UE_LOG(LogTemp,Warning,TEXT("[SkyCity WFC] Custom rules or budget could not resolve. Using the six validated default styles."));
        Defaults=true; Styles=DefaultStyles();
        if (!FAscendSkyCityWFC::Solve(Rooms,Styles,Seed^0x51ca7,100000,Backtracks))
        { UE_LOG(LogTemp,Error,TEXT("[SkyCity WFC] Default style solve failed; refusing an invalid dungeon.")); return {}; }
    }
    double Largest=0;
    for (auto& Room : Rooms)
    {
        Room.bUsedDefaultStyles=Defaults;
        FRandomStream ShapeRandom(Room.EncounterSeed^0x20a551);
        const double Scale=Room.Kind==EAscendSkyRoomKind::Boss ? FMath::Clamp(Config.BossFootprintScale,1.f,1.25f) : 1.;
        BuildFootprint(Room,Styles[Room.StyleIndex],Radius*Scale,ShapeRandom);
        for (const auto& P : Room.Footprint) { Largest=FMath::Max(Largest,P.Size()); }
    }
    const double Spacing=FMath::Max(double(Config.GridSpacing),Largest*2.+400.);
    FVector2D Initial=FVector2D::ZeroVector;
    for (int32 Floor=0;Floor<Floors;++Floor)
    {
        const int32 Base=Entries[Floor],Count=(Floor+1<Floors ? Entries[Floor+1] : Rooms.Num())-Base;
        const double Step=220./(Count-1),Ring=Spacing/(2.*FMath::Sin(FMath::DegreesToRadians(Step*.5)));
        for (int32 I=0;I<Count;++I)
        {
            const double Angle=FMath::DegreesToRadians(StartAngle+Floor*Config.FloorRotationDegrees+I*Step);
            auto& Room=Rooms[Base+I]; Room.PlanarCenter=FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Ring+Config.FloorOffset*Floor;
            if (Room.Id==0) { Initial=Room.PlanarCenter; }
            Room.PlanarCenter-=Initial;
        }
    }
    TArray<int32> Queue={0}; TArray<int32> Depth; Depth.Init(INDEX_NONE,Rooms.Num()); Depth[0]=0;
    for (int32 I=0;I<Queue.Num();++I)
    {
        for (int32 N : Rooms[Queue[I]].Neighbours)
        { if (Depth[N]==INDEX_NONE) { Depth[N]=Depth[Queue[I]]+1; Queue.Add(N); } }
    }
    int32 Previous=INDEX_NONE;
    for (auto& Room : Rooms)
    {
        Room.DistanceFromStart=Depth[Room.Id];
        // Portal pads are spread around an inner ring, including cross-floor connections.
        // Array slot order is stable and is no longer a cardinal grid direction.
        for (int32 I=0;I<Room.Neighbours.Num();++I)
        {
            const double A=2.*PI*I/Room.Neighbours.Num()+PI*.25;
            const FVector2D Ray(FMath::Cos(A),FMath::Sin(A));
            Room.GatePoints.Add(Room.PlanarCenter+Ray*FMath::Min(1000.,RayBoundary(Room,Ray).Size()-280.));
        }
        TArray<int32> Matches; float Total=0;
        for (int32 I=0;I<Config.Encounters.Num();++I)
        { const auto& E=Config.Encounters[I]; if (E.RoomKind==Room.Kind && E.Weight>0 && !E.Monsters.IsEmpty()) { Matches.Add(I); } }
        if (Matches.Num()>1) { Matches.Remove(Previous); }
        for (int32 I : Matches) { Total+=Config.Encounters[I].Weight; }
        float Pick=Random.FRandRange(0,Total);
        for (int32 I : Matches) { Room.EncounterIndex=I; Pick-=Config.Encounters[I].Weight; if (Pick<=0) { break; } }
        if (Room.EncounterIndex!=INDEX_NONE) { Previous=Room.EncounterIndex; }
    }
    FAscendSkyCityComposition::Generate(Config,Rooms,Seed);
    return Rooms;
}

bool FAscendSkyCityLayout::ContainsPoint(const FAscendSkyRoom& Room, const FVector2D& P, float Inset)
{
	if (Room.Footprint.Num()<3) { return false; }
	bool bInside=false; double MinDistanceSquared=TNumericLimits<double>::Max();
	for (int32 I=0,J=Room.Footprint.Num()-1;I<Room.Footprint.Num();J=I++)
	{
		const FVector2D A=Room.Footprint[J], B=Room.Footprint[I];
		MinDistanceSquared=FMath::Min(MinDistanceSquared,SkyCityLayout::PointSegmentDistanceSquared(P,A,B));
		if ((A.Y>P.Y)!=(B.Y>P.Y) && P.X<(B.X-A.X)*(P.Y-A.Y)/(B.Y-A.Y)+A.X) { bInside=!bInside; }
	}
	const double Margin=FMath::Max(0.f,Inset);
	return (bInside || MinDistanceSquared<1.e-8) && MinDistanceSquared+1.e-6>=Margin*Margin;
}

TArray<FVector2D> FAscendSkyCityLayout::GetBridgePolyline(const TArray<FAscendSkyRoom>& Rooms, int32 A, int32 B)
{
    // Kept for existing Blueprint/debug callers: portal edges have no walkable centerline.
    return {};
}

bool FAscendSkyCityLayout::Validate(const TArray<FAscendSkyRoom>& Rooms, FString& OutError)
{
    OutError.Reset();
    auto Fail=[&](const TCHAR* Message) { OutError=Message; return false; };
    if (Rooms.Num()<4 || Rooms[0].Kind!=EAscendSkyRoomKind::Start) { return Fail(TEXT("Missing entry island")); }
    TMap<int32,float> Heights; TMap<int32,int32> Counts,Crossings;
    TMap<int32,TMap<EAscendSkyIslandTheme,int32>> ThemeCounts;
    int32 Boss=INDEX_NONE;
    for (int32 I=0;I<Rooms.Num();++I)
    {
        const auto& R=Rooms[I];
        if (R.Id!=I || R.FloorIndex<0 || R.Footprint.Num()<8 || R.Neighbours.Num()!=R.GatePoints.Num()) { return Fail(TEXT("Invalid island or portal slots")); }
        if (!ContainsPoint(R,FVector2D::ZeroVector,900)) { return Fail(TEXT("Missing safe combat core")); }
        if (const float* H=Heights.Find(R.FloorIndex); H && !FMath::IsNearlyEqual(*H,R.Elevation)) { return Fail(TEXT("Same-floor islands must have identical elevation")); }
        Heights.Add(R.FloorIndex,R.Elevation); Counts.FindOrAdd(R.FloorIndex)++;
        ThemeCounts.FindOrAdd(R.FloorIndex).FindOrAdd(R.Theme)++;
        if (R.Kind==EAscendSkyRoomKind::Boss) { if (Boss!=INDEX_NONE || R.Neighbours.Num()!=1) { return Fail(TEXT("Boss must be one leaf")); } Boss=I; }
        for (int32 S=0;S<R.Neighbours.Num();++S)
        {
            const int32 N=R.Neighbours[S];
            if (!Rooms.IsValidIndex(N) || N==I || !Rooms[N].Neighbours.Contains(I)) { return Fail(TEXT("Portal pairing is not reciprocal")); }
            if (Rooms[N].Theme==R.Theme) { return Fail(TEXT("WFC adjacent islands repeat a theme")); }
            if (!ContainsPoint(R,R.GatePoints[S]-R.PlanarCenter,200)) { return Fail(TEXT("Portal pad is outside safe island ground")); }
            if (Rooms[N].FloorIndex!=R.FloorIndex && N>I)
            {
                if (Rooms[N].FloorIndex!=R.FloorIndex+1 || !R.bFloorExit || !Rooms[N].bFloorEntry) { return Fail(TEXT("Cross-floor travel must use paired floor exits and entries")); }
                Crossings.FindOrAdd(R.FloorIndex)++;
            }
        }
        for (int32 J=I+1;J<Rooms.Num();++J)
        {
            if (R.FloorIndex!=Rooms[J].FloorIndex) { continue; }
            double A=0,B=0; for (const auto& P : R.Footprint) { A=FMath::Max(A,P.Size()); }
            for (const auto& P : Rooms[J].Footprint) { B=FMath::Max(B,P.Size()); }
            if ((R.PlanarCenter-Rooms[J].PlanarCenter).Size()<A+B+100.) { return Fail(TEXT("Islands overlap within one floor")); }
        }
    }
    for (int32 F=0;F<Heights.Num();++F)
    {
        if (!Heights.Contains(F) || Counts.FindRef(F)<4 || Counts.FindRef(F)>8) { return Fail(TEXT("Invalid floor count")); }
        if (ThemeCounts.FindChecked(F).Num()<4) { return Fail(TEXT("WFC floor needs four distinct themes")); }
        for (const auto& Pair : ThemeCounts.FindChecked(F))
        { if (Pair.Value>(Counts.FindRef(F)<=6 ? 1 : 2)) { return Fail(TEXT("WFC theme repetition exceeds floor quota")); } }
        if (F>0 && Heights[F]<=Heights[F-1]) { return Fail(TEXT("Floors must ascend")); }
        if (F<Heights.Num()-1 && Crossings.FindRef(F)!=1) { return Fail(TEXT("Each floor requires one upward link")); }
    }
    if (Boss==INDEX_NONE || Rooms[Boss].FloorIndex!=Heights.Num()-1) { return Fail(TEXT("Boss must be on the top floor")); }
    TArray<int32> Depth; Depth.Init(INDEX_NONE,Rooms.Num()); Depth[0]=0; TArray<int32> Queue={0};
    for (int32 I=0;I<Queue.Num();++I)
    { for (int32 N : Rooms[Queue[I]].Neighbours) { if (Depth[N]==INDEX_NONE) { Depth[N]=Depth[Queue[I]]+1; Queue.Add(N); } } }
    if (Queue.Num()!=Rooms.Num()) { return Fail(TEXT("Unreachable island")); }
    for (int32 I=0;I<Rooms.Num();++I) { if (Depth[I]!=Rooms[I].DistanceFromStart) { return Fail(TEXT("Invalid graph distance")); } }
    return true;
}
