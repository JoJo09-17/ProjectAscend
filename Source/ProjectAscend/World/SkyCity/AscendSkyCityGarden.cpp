#include "World/SkyCity/AscendSkyCityDungeon.h"
#include "World/SkyCity/AscendSkyCityComposition.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "PhysicsEngine/BodySetup.h"
#include "FluidNinjaCppActor.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"
#include "Kismet/GameplayStatics.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"

namespace SkyGardenMesh
{
using Field=FAscendSkyCityComposition;
FVector P3(FVector2D P,double Z) { return FVector(P.X,P.Y,Z); }
void Triangle(TArray<FVector>& V,TArray<int32>& I,FVector A,FVector B,FVector C)
{ const int32 N=V.Num();V.Append({A,B,C});I.Append({N,N+1,N+2}); }
void Quad(TArray<FVector>& V,TArray<int32>& I,FVector A,FVector B,FVector C,FVector D)
{ Triangle(V,I,A,B,C);Triangle(V,I,A,C,D); }
UStaticMesh* WaterMesh(UObject* Owner,const TArray<FVector>& Vertices,const TArray<int32>& Indices,FVector2D Center,FVector2D Size,UMaterialInterface* Material)
{
	FMeshDescription Desc;FStaticMeshAttributes A(Desc);A.Register();A.GetVertexInstanceUVs().SetNumChannels(1);
	const auto PG=Desc.CreatePolygonGroup();A.GetPolygonGroupMaterialSlotNames()[PG]=TEXT("Water");
	for(int32 I=0;I<Indices.Num();I+=3)
	{
		TArray<FVertexInstanceID,TInlineAllocator<3>> Corners;
		for(int32 J:{0,2,1})
		{
			const FVector& P=Vertices[Indices[I+J]];const FVector2D UV((P.X-Center.X)/Size.X+.5,(P.Y-Center.Y)/Size.Y+.5);
			// The authored world-space water shader maps 100 cm per mesh scale unit.
			const auto V=Desc.CreateVertex();A.GetVertexPositions()[V]=FVector3f((UV.X-.5)*100,(UV.Y-.5)*100,0);
			const auto C=Desc.CreateVertexInstance(V);A.GetVertexInstanceNormals()[C]=FVector3f(0,0,1);A.GetVertexInstanceTangents()[C]=FVector3f(1,0,0);
			A.GetVertexInstanceBinormalSigns()[C]=1;A.GetVertexInstanceColors()[C]=FVector4f(1,1,1,1);A.GetVertexInstanceUVs().Set(C,0,FVector2f(UV));Corners.Add(C);
		}
		Desc.CreateTriangle(PG,Corners);
	}
	auto* Mesh=NewObject<UStaticMesh>(Owner,NAME_None,RF_Transient|RF_DuplicateTransient);
	// Ninja projects contacts onto triangle UVs. A box has no face UVs and sends
	// every brush to (0,0); retain CPU data for runtime collision cooking too.
	Mesh->bAllowCPUAccess=true;
	Mesh->GetStaticMaterials().Add(FStaticMaterial(Material,TEXT("Water")));Mesh->GetStaticMaterials()[0].UVChannelData=FMeshUVChannelInfo(100.f);
	UStaticMesh::FBuildMeshDescriptionsParams Params;Params.bFastBuild=true;Params.bAllowCpuAccess=true;Params.bBuildSimpleCollision=false;Params.bCommitMeshDescription=false;Params.bMarkPackageDirty=false;
	if(!Mesh->BuildFromMeshDescriptions({&Desc},Params)) { return nullptr; }
	auto* Body=Mesh->GetBodySetup();Body->CollisionTraceFlag=CTF_UseComplexAsSimple;Body->bDoubleSidedGeometry=true;Body->CreatePhysicsMeshes();
	return Mesh;
}
}

void AAscendSkyCityDungeon::BuildComposedGeometry()
{
	using namespace SkyGardenMesh;
	auto* SceneResources=GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>();
	if(SceneResources) SceneResources->MaxSources=256;
	// Geometry is built before the room crystals and local winds. Reserve those
	// slots, plus every possible natural water surface, before binding any rocks.
	// A room's rock quota cannot be spent by an earlier room with a dense palette.
	int32 ReservedRoomSources=0;
	for(const auto& Room:Rooms)
	{
		ReservedRoomSources+=Room.bWaterGarden ? 1:0;
		if(Room.Kind!=EAscendSkyRoomKind::Combat && Room.Kind!=EAscendSkyRoomKind::Elite && Room.Kind!=EAscendSkyRoomKind::Boss) continue;
		ReservedRoomSources+=Config->bSpawnRoomEnergyCrystal ? 1:0;
		if(Room.Theme==EAscendSkyIslandTheme::WindCrag || Room.Theme==EAscendSkyIslandTheme::Meadow || Room.Theme==EAscendSkyIslandTheme::LongGrove) ++ReservedRoomSources;
	}
	constexpr int32 StaticSourceBudget=224; // The remaining 32 slots are for manufacture/return water.
	const int32 AvailableRockSlots=FMath::Max(0,StaticSourceBudget-(SceneResources ? SceneResources->GetSourceCount():0)-ReservedRoomSources);
	const int32 BreakableRocksPerRoom=FMath::Min(8,AvailableRockSlots/FMath::Max(1,Rooms.Num()));
	const bool bBindNaturalRocks=Config->bSpawnSceneElementResources && HasAuthority() && GetWorld()->IsGameWorld() && SceneResources && BreakableRocksPerRoom>0;
	const auto RVTs=CreateMeadowVirtualTextures();
	TArray<UInstancedStaticMeshComponent*> Trees,Rocks,Shrubs,Ruins,Deadwood;
	TArray<TArray<UInstancedStaticMeshComponent*>> Grass,Cover,Reeds;Grass.SetNum(RVTs.Num());Cover.SetNum(RVTs.Num());Reeds.SetNum(RVTs.Num());
	auto Groups=[&](const TArray<TSoftObjectPtr<UStaticMesh>>& Assets,TArray<UInstancedStaticMeshComponent*>& Out,FName Tag,bool Plant,int32 Floor)
	{
		for(const auto& Asset:Assets)
		{
			auto* G=CreateMeshGroup(Asset.LoadSynchronous(),false,Plant);if(!G) { continue; }G->ComponentTags.Add(Tag);
			if(Tag==TEXT("SkyCityGrass")) { G->ComponentTags.AddUnique(TEXT("AscendCombustible")); }
			G->SetCullDistances(Plant?6000:18000,Plant?8500:28000);
			if(Plant)
			{
				G->ComponentTags.Add(FName(*FString::Printf(TEXT("SkyCityFloor%d"),Floor)));G->SetCastShadow(Config->bGrassCastShadows);G->bAffectDistanceFieldLighting=Config->bGrassCastShadows;
				for(int32 Slot=0;Slot<G->GetNumMaterials();++Slot)
				{
					if(auto* Original=G->GetMaterial(Slot))
					{
						if(const auto* O=Config->GrassMaterialOverrides.Find(Original->GetFName())) { if(auto* M=O->LoadSynchronous()) { G->SetMaterial(Slot,M); } }
						auto* MID=G->CreateDynamicMaterialInstance(Slot);MID->SetScalarParameterValue(TEXT("SkyIslandRVTEnabled"),RVTs[Floor]?1:0);
						if(Tag==TEXT("SkyCityGrass")||Tag==TEXT("SkyCityReeds"))
						{
							const auto MeshBounds=G->GetStaticMesh()->GetBounds();
							MID->SetScalarParameterValue(TEXT("FoliageRootLocalZ"),MeshBounds.Origin.Z-MeshBounds.BoxExtent.Z);
						}
						if(RVTs[Floor]) { MID->SetRuntimeVirtualTextureParameterValue(TEXT("SkyIslandGroundRVT"),RVTs[Floor]); }
					}
				}
			}Out.Add(G);
		}
	};
	Groups(Config->TreeMeshes,Trees,TEXT("SkyCityTrees"),false,0);Groups(Config->ShrubMeshes,Shrubs,TEXT("SkyCityShrubs"),false,0);
	Groups(Config->RuinMeshes,Ruins,TEXT("SkyCityRuins"),false,0);Groups(Config->DeadwoodMeshes,Deadwood,TEXT("SkyCityDeadwood"),false,0);
	Rocks.SetNumZeroed(Config->RockPalette.Num());
	for(int32 I=0;I<Config->RockPalette.Num();++I)
	{
		const auto& E=Config->RockPalette[I];if(auto* G=CreateMeshGroup(E.Mesh.LoadSynchronous(),false)) { G->ComponentTags.Append({TEXT("SkyCityRocks"),E.SelectionId});G->SetCullDistances(18000,28000);Rocks[I]=G; }
	}
	for(int32 F=0;F<RVTs.Num();++F) { Groups(Config->GrassMeshes,Grass[F],TEXT("SkyCityGrass"),true,F);Groups(Config->GroundCoverMeshes,Cover[F],TEXT("SkyCityGroundCover"),true,F);Groups(Config->ReedMeshes,Reeds[F],TEXT("SkyCityReeds"),true,F); }
	for(const auto& R:Rooms)
	{
		int32 BoundRockCount=0;
		const FVector2D C=R.PlanarCenter;const auto Style=FAscendSkyCityLayout::GetStyle(*Config,R);
		auto Surface=[&](FVector2D P) { return P3(C+P,R.Elevation+Field::Height(R,P)); };
		auto Configure=[&](UMaterialInterface* M,bool Cliff)
		{
			if(!M) { return static_cast<UMaterialInstanceDynamic*>(nullptr); }auto* MID=UMaterialInstanceDynamic::Create(M,this);
			const FVector Origin=GetRoomWorldLocation(R.Id);MID->SetVectorParameterValue(TEXT("IslandOrigin"),FLinearColor(Origin.X,Origin.Y,Origin.Z,1));
			MID->SetVectorParameterValue(TEXT("ClearingCenter"),FLinearColor(R.ClearingCenter.X,R.ClearingCenter.Y,0,1));MID->SetScalarParameterValue(TEXT("ComposedPaths"),1);
			MID->SetScalarParameterValue(TEXT("PathHalfWidth"),Config->PathWidth*.5);MID->SetScalarParameterValue(TEXT("PathBlendWidth"),Config->PathBlendWidth);
			MID->SetScalarParameterValue(TEXT("ReturnPad"),(R.Kind==EAscendSkyRoomKind::Start||R.Kind==EAscendSkyRoomKind::Boss)?1:0);
			for(int32 I=0;I<8;++I)
			{
				FVector2D End=FVector2D::ZeroVector,Control=FVector2D::ZeroVector;bool Valid=R.GatePoints.IsValidIndex(I);
				if(Valid) { End=R.GatePoints[I]-C;Control=R.GardenPaths[I].Points[3]*2.-(R.ClearingCenter+End)*.5; }
				MID->SetVectorParameterValue(FName(*FString::Printf(TEXT("PathGate%d"),I)),FLinearColor(End.X,End.Y,Valid?1:0,0));
				MID->SetVectorParameterValue(FName(*FString::Printf(TEXT("PathControl%d"),I)),FLinearColor(Control.X,Control.Y,0,0));
			}
			MID->SetVectorParameterValue(TEXT("PondCenter"),FLinearColor(R.PondCenter.X,R.PondCenter.Y,R.bWaterGarden?1:0,R.Id));
			MID->SetVectorParameterValue(TEXT("PondRadii"),FLinearColor(R.PondRadii.X,R.PondRadii.Y,R.WaterLevel,0));MID->SetScalarParameterValue(TEXT("ShoreSeed"),R.Id);
			MID->SetScalarParameterValue(TEXT("StreamHalfWidth"),R.StreamWidth);
			MID->SetScalarParameterValue(TEXT("ShallowDryCore"),R.bWaterGarden && R.WaterTerrain!=EAscendSkyWaterTerrain::DeepPond ? R.SafeCoreRadius:0.f);
			for(int32 I=0;I<13;++I) { const bool Valid=R.StreamPoints.IsValidIndex(I);const FVector2D P=Valid?R.StreamPoints[I]:FVector2D::ZeroVector;MID->SetVectorParameterValue(FName(*FString::Printf(TEXT("StreamPoint%d"),I)),FLinearColor(P.X,P.Y,Valid?1:0,0)); }
			return MID;
		};
		auto* Ground=Configure(Config->GroundMaterial.LoadSynchronous(),false);auto* CliffMat=Configure(Config->CliffMaterial.LoadSynchronous(),true);
		TArray<FVector2D> BoundaryPoints;
		for(int32 I=0;I<R.Footprint.Num();++I) { for(int32 J=0;J<6;++J) { BoundaryPoints.Add(FMath::Lerp(R.Footprint[I],R.Footprint[(I+1)%R.Footprint.Num()],J/6.)); } }
		double Radius=0;for(auto P:BoundaryPoints) { Radius=FMath::Max(Radius,P.Size()); }
		const int32 Rings=FMath::Clamp(FMath::CeilToInt(Radius/FMath::Clamp(Config->TerrainCellSize,60.f,200.f)),16,60);
		TArray<FVector> Top,Cliff,Water;TArray<int32> TI,CI,WI;
		auto AddTop=[&](FVector2D A,FVector2D B,FVector2D D)
		{
			Triangle(Top,TI,Surface(A),Surface(B),Surface(D));if(!R.bWaterGarden) { return; }
			// Clip the water surface to its own shoreline, rather than showing a square plane.
			TArray<FVector2D> Poly={A,B,D},Cut;
			for(int32 I=0;I<3;++I)
			{
				const FVector2D P=Poly[I],Q=Poly[(I+1)%3];const double DP=Field::WaterDistance(R,P),DQ=Field::WaterDistance(R,Q);
				if(DP<=0) { Cut.Add(P); }if((DP<0)!=(DQ<0)) { Cut.Add(FMath::Lerp(P,Q,DP/(DP-DQ))); }
			}
			for(int32 I=1;I+1<Cut.Num();++I) { Triangle(Water,WI,P3(C+Cut[0],R.Elevation+R.WaterLevel),P3(C+Cut[I],R.Elevation+R.WaterLevel),P3(C+Cut[I+1],R.Elevation+R.WaterLevel)); }
		};
		for(int32 I=0;I<BoundaryPoints.Num();++I)
		{
			const FVector2D A=BoundaryPoints[I],B=BoundaryPoints[(I+1)%BoundaryPoints.Num()];AddTop(FVector2D::ZeroVector,A/Rings,B/Rings);
			for(int32 J=1;J<Rings;++J) { const double U=double(J)/Rings,V=double(J+1)/Rings;AddTop(A*U,A*V,B*V);AddTop(A*U,B*V,B*U); }
			const float Depth=FMath::Clamp(Config->IslandDepth*Style.DepthScale,600.f,1800.f);
			const FVector A0=Surface(A),B0=Surface(B),A1=P3(C+A*1.015,R.Elevation-Depth*.22),B1=P3(C+B*1.015,R.Elevation-Depth*.22);
			const FVector A2=P3(C+A*.65,R.Elevation-Depth*.73),B2=P3(C+B*.65,R.Elevation-Depth*.73),Tip=P3(C+FVector2D(100,-50),R.Elevation-Depth);
			Quad(Cliff,CI,A0,B0,B1,A1);Quad(Cliff,CI,A1,B1,B2,A2);Triangle(Cliff,CI,A2,B2,Tip);
			const FVector2D Edge=B-A,Mid=(A+B)*.5;AddPerimeterCollision(GetActorLocation()+Surface(Mid)+FVector(0,0,650),FVector(Edge.Size()*.5,30,650),FMath::RadiansToDegrees(FMath::Atan2(Edge.Y,Edge.X)));
		}
		CreateCollisionMesh(Top,TI,Ground,true,&R);CreateMeadowVirtualTextureWriter(Top,TI,Ground,RVTs[R.FloorIndex],R.FloorIndex,&R);CreateCollisionMesh(Cliff,CI,CliffMat,false);
		if(!WI.IsEmpty()) { CreateGardenWater(R,Water,WI); }
		TArray<TPair<FVector2D,float>> Obstacles;
		auto Block=[&](FVector2D P,FVector Center,FVector Extent,float Yaw,FName Tag,bool PawnOnly=false)
		{
			auto* B=NewObject<UBoxComponent>(this,NAME_None,RF_Transient|RF_DuplicateTransient);B->ComponentTags.Append({TEXT("SkyCityGenerated"),Tag,FName(*FString::Printf(TEXT("SkyCityRoom%d"),R.Id))});
			B->SetupAttachment(RootComponent);B->SetBoxExtent(Extent);B->SetCollisionProfileName(TEXT("BlockAll"));B->SetCanEverAffectNavigation(true);B->SetGenerateOverlapEvents(false);B->SetHiddenInGame(true);
			if(PawnOnly) { B->SetCollisionResponseToAllChannels(ECR_Ignore);B->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block); }
			AddInstanceComponent(B);B->RegisterComponent();B->SetWorldLocationAndRotation(Center,FRotator(0,Yaw,0));GeneratedComponents.Add(B);return B;
		};
		if(R.bWaterGarden && R.WaterTerrain==EAscendSkyWaterTerrain::DeepPond)
		{
			// Deep water is a readable non-walkable pocket, while shallow banks remain usable.
			const FVector2D Radii=R.PondRadii-FVector2D(110,110);
			for(int32 I=0;I<32;++I)
			{
				const double A=I*2*PI/32,B=(I+1)*2*PI/32;const FVector2D P=R.PondCenter+FVector2D(FMath::Cos(A)*Radii.X,FMath::Sin(A)*Radii.Y),Q=R.PondCenter+FVector2D(FMath::Cos(B)*Radii.X,FMath::Sin(B)*Radii.Y),D=Q-P;
				Block((P+Q)*.5,GetRoomWorldLocation(R.Id)+P3((P+Q)*.5,R.WaterLevel+250),FVector(D.Size()*.5+8,20,350),FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X)),TEXT("SkyCityDeepWaterCollision"),true);
			}
		}
		FRandomStream Random(R.EncounterSeed^0x403aab);
		auto Allowed=[&](FVector2D P,float Foot,bool Solid)
		{
			if(!FAscendSkyCityLayout::ContainsPoint(R,P,Foot+40) || Field::WaterDistance(R,P)<Foot+25 || Field::OnRoute(R,P,Config->PathWidth*.5+Foot+110)) { return false; }
			if(Solid && (P-R.ClearingCenter).Size()<R.SafeCoreRadius+Foot) { return false; }
			for(const auto& O:Obstacles) { if((O.Key-P).Size()<Foot+O.Value*.68+15) { return false; } }return true;
		};
		auto Place=[&](UInstancedStaticMeshComponent* G,FVector2D P,float Height,float Width,FName Tag,bool Solid,bool Reserve,bool Breakable=false)
		{
			if(!G) { return false; }const auto B=G->GetStaticMesh()->GetBounds();
			const float Scale=FMath::Min(Height/FMath::Max(1.,B.BoxExtent.Z*2),Width/FMath::Max(1.,FMath::Max(B.BoxExtent.X,B.BoxExtent.Y)*2));
			const float Foot=FVector2D(B.BoxExtent.X,B.BoxExtent.Y).Size()*Scale;
			if(!Allowed(P,Solid?Foot:Foot*.45,Solid)) { return false; }
			const float Yaw=Random.FRandRange(-28,28)+FMath::RadiansToDegrees(FMath::Atan2(R.ViewBack.Y,R.ViewBack.X));
			float FloorZ=Field::Height(R,P);
			if(Solid) { for(FVector2D D:{FVector2D(1,0),FVector2D(-1,0),FVector2D(0,1),FVector2D(0,-1)}) { FloorZ=FMath::Min(FloorZ,Field::Height(R,P+D*Foot*.55)); } }
			const FVector Center=GetRoomWorldLocation(R.Id)+P3(P,FloorZ+B.BoxExtent.Z*Scale-(Solid?12:3));
            const int32 Index=G->AddInstance(FTransform(FRotator(0,Yaw,0),Center-FRotator(0,Yaw,0).RotateVector(B.Origin*Scale),FVector(Scale)),true);
            UBoxComponent* CollisionBox=Solid ? Block(P,Center,B.BoxExtent*Scale*.85,Yaw,Tag):nullptr;
            if(Breakable && bBindNaturalRocks && BoundRockCount<BreakableRocksPerRoom && SceneResources->GetSourceCount()<StaticSourceBudget)
                    if(auto* Source=SceneResources->SpawnSource(EAscendElement::Earth,Center,FMath::Clamp(Config->RockFragmentQuantity,1.f,6.f),80.f,0.f,this))
                    {
                        Source->Initialize(EAscendElement::Earth,FMath::Clamp(Config->RockFragmentQuantity,1.f,6.f),80.f,0.f,this,true,false,R.Id);
                        Source->BindRockInstance(G,Index,CollisionBox);
                        Source->Tags.Add(TEXT("SkyCityNaturalBreakableRock"));
                        ++BoundRockCount;
                    }
			if(Reserve) { Obstacles.Emplace(P,Foot); }return true;
		};
		// One dominant feature, small supporting masses; species were curated before placement.
		TArray<int32> Uses;Uses.Init(0,Rocks.Num());
		auto RockPass=[&](EAscendSkyRockRole Kind,int32 Target)
		{
			TArray<int32> Choices;for(int32 I:R.RockSpecies) { if(Rocks.IsValidIndex(I)&&Rocks[I]&&Config->RockPalette[I].Role==Kind) { Choices.Add(I); } }
			for(int32 Attempt=0,N=0;!Choices.IsEmpty()&&N<Target&&Attempt<2200;++Attempt)
			{
				const int32 I=Choices[Random.RandRange(0,Choices.Num()-1)];const auto& E=Config->RockPalette[I];if(Uses[I]>=E.MaxPerIsland) { continue; }
				const FVector2D P=Field::SceneryPoint(R,Random,Kind==EAscendSkyRockRole::Landmark?0:N,Kind==EAscendSkyRockRole::Boulder?320:220);
				float H=Random.FRandRange(E.HeightRange.X,E.HeightRange.Y);if(FVector2D::DotProduct(P-R.ClearingCenter,R.ViewBack)<0) { H=FMath::Min(H,140.f); }
				if(Place(Rocks[I],P,H,E.MaxWidth,TEXT("SkyCityRockCollision"),true,true,Kind==EAscendSkyRockRole::Boulder)) { ++Uses[I];++N; }
			}
		};
		RockPass(EAscendSkyRockRole::Landmark,1);RockPass(EAscendSkyRockRole::Cliff,1);
		const int32 TreeTarget=FMath::Clamp(FMath::RoundToInt(Style.TreeCount*Config->SceneryDensity),3,16);
		for(int32 Attempt=0,N=0;!Trees.IsEmpty()&&N<TreeTarget&&Attempt<1800;++Attempt)
		{
			// The first tree establishes the focal mass. The next two anchor the two
			// supporting groups, even on a sparse meadow with only three trees.
			const int32 Cluster=N==0 ? 0 : N<3 ? N+2 : N;
			const FVector2D P=Field::SceneryPoint(R,Random,Cluster,N>0&&N<3 ? 220 : 320);
			if(FVector2D::DotProduct(P-R.ClearingCenter,R.ViewBack)<100 || !Allowed(P,130,true)) { continue; }
			bool Crowded=false;for(const auto& O:Obstacles) { if((O.Key-P).Size()<O.Value+230) { Crowded=true;break; } }if(Crowded) { continue; }
			int32 Index=R.Theme==EAscendSkyIslandTheme::LongGrove||R.Theme==EAscendSkyIslandTheme::WindCrag?FMath::Min(1,Trees.Num()-1):0;
			if(N==0&&Trees.Num()>2) { Index=2; }auto* G=Trees[Index];const auto B=G->GetStaticMesh()->GetBounds();
			const float H=Config->TreeHeight*Style.TreeScale*Random.FRandRange(.72f,N==0?1.12f:.90f),Scale=H/FMath::Max(1.,B.BoxExtent.Z*2);
			const FVector Pos=GetActorLocation()+Surface(P)-FVector(0,0,(B.Origin.Z-B.BoxExtent.Z)*Scale+8);
			AddMesh(G,Pos,FVector(Scale),Random.FRand()*360);Obstacles.Emplace(P,115);
			Block(P,GetActorLocation()+Surface(P)+FVector(0,0,170),FVector(50,50,180),0,TEXT("SkyCityTreeCollision"));++N;
		}
		RockPass(EAscendSkyRockRole::Boulder,FMath::Max(bBindNaturalRocks ? 1:0,FMath::RoundToInt(Style.RockCount*Config->SceneryDensity)));
		auto SmallGroups=[&](const TArray<UInstancedStaticMeshComponent*>& Set,int32 Target,float H,float Width,FName Tag,bool Solid)
		{
			for(int32 Attempt=0,N=0;!Set.IsEmpty()&&N<Target&&Attempt<2500;++Attempt)
			{
				const FVector2D P=Field::SceneryPoint(R,Random,N,400);
				if(Place(Set[Random.RandRange(0,Set.Num()-1)],P,H*Random.FRandRange(.7f,1.15f),Width,Tag,Solid,Solid)) { ++N; }
			}
		};
		SmallGroups(Ruins,FMath::Min(Style.RuinCount,2),330,420,TEXT("SkyCityRuinCollision"),true);
		SmallGroups(Deadwood,FMath::RoundToInt(Config->DeadwoodPerIsland*Config->SceneryDensity),100,210,TEXT("SkyCityDeadwoodCollision"),true);
		// Layer bushes into a few readable masses, with a low fringe facing the arena.
		// The same seed fixes each patch and its species, instead of a salt-and-pepper scatter.
		FRandomStream BushRandom(R.EncounterSeed^0x5b713);
		const int32 BushTarget=FMath::RoundToInt(Style.ShrubCount*Config->SceneryDensity);
		for(int32 Attempt=0,N=0;!Shrubs.IsEmpty()&&N<BushTarget&&Attempt<3000;++Attempt)
		{
			const int32 Patch=N%5;
			FVector2D Anchor=R.MainSceneryAnchor;
			if(Patch>0&&!R.CompanionAnchors.IsEmpty())
			{
				Anchor=R.CompanionAnchors[(Patch-1)%R.CompanionAnchors.Num()];
				if(Patch>=3) { Anchor=FMath::Lerp(Anchor,R.MainSceneryAnchor,.32); }
			}
			if(R.bWaterGarden&&Patch==0) { Anchor=R.PondCenter-R.ViewBack*(R.PondRadii.X+280); }
			const double A=BushRandom.FRand()*2*PI,Distance=FMath::Sqrt(BushRandom.FRand())*480.;
			const FVector2D P=Anchor+FVector2D(FMath::Cos(A),FMath::Sin(A))*Distance;
			const double Fringe=FMath::Clamp(Distance/480.,0.,1.);
			const float Height=FMath::Lerp(205.f,85.f,float(Fringe))*BushRandom.FRandRange(.85f,1.12f);
			if(Place(Shrubs[Patch%Shrubs.Num()],P,Height,380,NAME_None,false,false)) { ++N; }
		}
		SmallGroups(Cover[R.FloorIndex],Config->GroundCoverPerIsland,70,170,NAME_None,false);
		// A separate deterministic stream keeps scenery/grass stable as reed density is tuned.
		if(R.bWaterGarden && !Reeds[R.FloorIndex].IsEmpty())
		{
			FRandomStream ReedRandom(R.EncounterSeed^0x9b318);
			TArray<FVector2D> Anchors,Placed;
			const int32 Target=FMath::Clamp(Config->ReedsPerWaterIsland,0,60);
			for(int32 Attempt=0;Placed.Num()<Target && Attempt<1600;++Attempt)
			{
				FVector2D P;
				if(Anchors.Num()<3)
				{
					const double Angle=ReedRandom.FRand()*2*PI;
					P=R.PondCenter+FVector2D(FMath::Cos(Angle)*R.PondRadii.X,FMath::Sin(Angle)*R.PondRadii.Y);
					if(Anchors.Num()==2 && R.StreamPoints.Num()>4) { P=R.StreamPoints[ReedRandom.RandRange(2,R.StreamPoints.Num()-3)]+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*(R.StreamWidth+60); }
				}
				else { P=Anchors[Placed.Num()%Anchors.Num()]+FVector2D(ReedRandom.FRandRange(-160,160),ReedRandom.FRandRange(-160,160)); }
				const double Shore=Field::WaterDistance(R,P);
				if(Shore<15 || Shore>155 || !FAscendSkyCityLayout::ContainsPoint(R,P,120) || Field::OnRoute(R,P,Config->PathWidth*.5+160) || (P-R.ClearingCenter).Size()<R.SafeCoreRadius+160) { continue; }
				bool Crowded=false;
				for(const auto& O:Obstacles) { if((P-O.Key).Size()<O.Value+50) { Crowded=true;break; } }
				for(const auto& Q:Placed) { if((P-Q).Size()<60) { Crowded=true;break; } }
				if(Crowded) { continue; }
				if(Anchors.Num()<3)
				{
					bool Close=false;for(const auto& Q:Anchors) { if((P-Q).Size()<350) { Close=true;break; } }if(Close) { continue; }
					Anchors.Add(P);
				}
				auto* G=Reeds[R.FloorIndex][ReedRandom.RandRange(0,Reeds[R.FloorIndex].Num()-1)];const auto B=G->GetStaticMesh()->GetBounds();
				const float H=ReedRandom.FRandRange(FMath::Max(30.,Config->ReedHeight.X),FMath::Max(Config->ReedHeight.X,Config->ReedHeight.Y));
				const float Scale=H/FMath::Max(1.,B.BoxExtent.Z*2);
				AddMesh(G,GetActorLocation()+Surface(P)-FVector(0,0,(B.Origin.Z-B.BoxExtent.Z)*Scale+4),FVector(Scale),ReedRandom.FRand()*360);Placed.Add(P);
			}
		}
		Random.Initialize(R.EncounterSeed^0x741ac);
		const auto& Blades=Grass[R.FloorIndex];
		for(int32 Attempt=0,N=0;!Blades.IsEmpty()&&N<Config->GrassPerIsland&&Attempt<Config->GrassPerIsland*35;++Attempt)
		{
			const FVector2D P(Random.FRandRange(-Radius,Radius),Random.FRandRange(-Radius,Radius));
			if(!FAscendSkyCityLayout::ContainsPoint(R,P,55)||Field::WaterDistance(R,P)<75||Field::OnRoute(R,P,Config->PathWidth*.5+65)) { continue; }
			bool Covered=false;for(const auto& O:Obstacles) { if((P-O.Key).Size()<O.Value*.64) { Covered=true;break; } }if(Covered) { continue; }
			const double Core=(P-R.ClearingCenter).Size();if(Core<R.SafeCoreRadius&&Random.FRand()>Config->GrassCoreDensity) { continue; }
			auto* G=Blades[Random.RandRange(0,Blades.Num()-1)];const auto B=G->GetStaticMesh()->GetBounds();const auto Heights=Core<R.SafeCoreRadius?Config->GrassCoreHeight:Config->GrassRimHeight;
			const float H=Random.FRandRange(Heights.X,Heights.Y),Scale=H/FMath::Max(1.,B.BoxExtent.Z*2);
			AddMesh(G,GetActorLocation()+Surface(P)-FVector(0,0,(B.Origin.Z-B.BoxExtent.Z)*Scale+1),FVector(Scale*Config->GrassWidthScale,Scale*Config->GrassWidthScale,Scale),Random.FRand()*360);++N;
		}
	}
}

void AAscendSkyCityDungeon::CreateGardenWater(const FAscendSkyRoom& R,const TArray<FVector>& Vertices,const TArray<int32>& Indices)
{
	using namespace SkyGardenMesh;
	UClass* Class=Config->WaterActorClass.LoadSynchronous();auto* Material=Config->WaterMaterial.LoadSynchronous();
	if(R.WaterTerrain!=EAscendSkyWaterTerrain::DeepPond) { if(auto* Shallow=Config->ShallowWaterMaterial.LoadSynchronous()) { Material=Shallow; } }
	if(!Class||!Class->IsChildOf(AFluidNinjaCppActor::StaticClass())||!Material) { UE_LOG(LogTemp,Error,TEXT("[SkyCity] Missing authored DevelopmentMap water BP/material"));return; }
	FBox Bounds(ForceInit);for(const auto& V:Vertices) { Bounds+=V; }const FVector2D Center(Bounds.GetCenter().X,Bounds.GetCenter().Y),Size(Bounds.GetSize().X+4,Bounds.GetSize().Y+4);
	auto* Mesh=WaterMesh(this,Vertices,Indices,Center,Size,Material);if(!Mesh) { return; }
	const FTransform Transform(FRotator::ZeroRotator,GetActorLocation()+P3(Center,R.Elevation+R.WaterLevel+1));
	FActorSpawnParameters Spawn;Spawn.Owner=this;Spawn.ObjectFlags=RF_Transient|RF_DuplicateTransient;Spawn.bDeferConstruction=true;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Water=GetWorld()->SpawnActor<AFluidNinjaCppActor>(Class,Transform,Spawn);if(!Water) { return; }
	Water->Tags.Append({TEXT("SkyCityGardenWater"),FName(*FString::Printf(TEXT("SkyCityRoom%d"),R.Id))});
	Water->TraceMeshSize=FVector(Size.X/100,Size.Y/100,1);Water->InteractionVolumeSize=FVector(Size.X/100,Size.Y/100,3);
	Water->ActivationVolumeSize=FVector(Size.X/100+45,Size.Y/100+45,12);Water->SimActivatedByPawnProximity=true;Water->OverlapBasedInteraction=true;Water->UseTraceMeshAsInteractionVolume=false;
	Water->OverlapFilterInclusiveBoneNameExact=Config->WaterContactBones;Water->OverlapFilterInclusiveBoneNamePartial.Reset();
	// Terrain/scenery bounds cover the whole island; they are not water contacts.
	Water->OverlapFilterInclusiveObjType={UEngineTypes::ConvertToObjectType(ECC_Pawn),UEngineTypes::ConvertToObjectType(ECC_PhysicsBody)};
	Water->ShowTraceMeshInEditor=true;Water->InactiveGrayMaterial=Cast<UMaterialInstance>(Material);
	Water->NinjaLiveComponent->DefaultPresetAsset=Config->WaterPreset.LoadSynchronous();
	Water->NinjaLiveComponent->OutputMaterials={Material};Water->NinjaLiveComponent->OutputMaterialSelected=0;
	Water->NinjaLiveComponent->TraceMeshInvisible=false;
	Water->NinjaLiveComponent->bProjectContactsAlongSurfaceNormal=true;
#if WITH_EDITORONLY_DATA
	Water->NinjaLiveComponent->bEnableEditorPreview=false;Water->NinjaLiveComponent->bEditorPreviewBrush=false;
#endif
	Water->TraceMesh->SetStaticMesh(Mesh);Water->TraceMesh->SetWorldScale3D(Water->TraceMeshSize);Water->TraceMesh->SetMaterial(0,Material);Water->TraceMesh->SetCanEverAffectNavigation(false);Water->TraceMesh->SetCastShadow(false);
	// Bind the final surface before BeginPlay initializes simulation transforms
	// and output materials; never overwrite its live MID after initialization.
	UGameplayStatics::FinishSpawningActor(Water,Transform);
	GardenWaterActors.Add(Water);
	if (Config->bSpawnSceneElementResources && GetWorld()->IsGameWorld())
	{
		if (auto* Resources = GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>())
		{
			TArray<FVector> WorldWater; WorldWater.Reserve(Vertices.Num());
			for (const FVector& Vertex : Vertices) { WorldWater.Add(GetActorLocation() + Vertex + FVector(0, 0, 1.f)); }
			const FVector SourcePosition = Transform.GetLocation();
			if (auto* Source = Resources->SpawnSource(EAscendElement::Water, SourcePosition, FMath::Clamp(Config->WaterSurfaceQuantity, 1.f, 1000.f), 80.f, 0.f, this))
			{
				Source->Initialize(EAscendElement::Water, FMath::Clamp(Config->WaterSurfaceQuantity, 1.f, 1000.f), 80.f, 0.f, this, false, false, R.Id);
				Source->ConfigureSurface(WorldWater, Indices);
				Source->Tags.Append({TEXT("SkyCitySceneElement"), TEXT("SkyCityWaterResource"), FName(*FString::Printf(TEXT("SkyCityRoom%d"), R.Id))});
			}
		}
	}
	if(R.StreamPoints.Num()>1 && Config->WaterfallMaterial.LoadSynchronous())
	{
		const FVector2D End=R.StreamPoints.Last(),Dir=(End-R.StreamPoints[R.StreamPoints.Num()-2]).GetSafeNormal(),Side(-Dir.Y,Dir.X);
		const double Drop=FMath::Clamp(Config->IslandDepth,800.f,1800.f)*1.15;TArray<FVector> V;TArray<int32> I;TArray<FVector2D> UV;
		const double MouthWidth=R.StreamWidth*(1.+.13*FMath::Sin((R.StreamPoints.Num()-1)*.65+R.Id));
		for(int32 S=0;S<18;++S)
		{
			auto Point=[&](int32 Step,double Sign) { const double T=Step/18.;const FVector2D P=R.PlanarCenter+End+Dir*(-45+125*FMath::Sqrt(T))+Side*(Sign*MouthWidth*(1-.18*T));return P3(P,R.Elevation+R.WaterLevel+2-Drop*T); };
			Quad(V,I,Point(S,-1),Point(S,1),Point(S+1,1),Point(S+1,-1));
			UV.Append({FVector2D(0,S/18.),FVector2D(1,S/18.),FVector2D(1,(S+1)/18.),FVector2D(0,S/18.),FVector2D(1,(S+1)/18.),FVector2D(0,(S+1)/18.)});
		}
		CreateCollisionMesh(V,I,Config->WaterfallMaterial.LoadSynchronous(),false,nullptr,&UV);
	}
}
