#include "World/Journey/AscendJourneyTerrain.h"
#include "World/SkyCity/AscendSkyCityConfig.h"
#include "ProceduralMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/RuntimeVirtualTextureComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "PhysicsEngine/BodySetup.h"
#include "VT/RuntimeVirtualTexture.h"

namespace JourneyTerrain
{
enum EBatch { Trees,Grass,Rocks,Houses,Windmills,Ruins,Lamps,Platforms,BridgeArt,Clouds,Count };
// Broad-phase only: each caller still applies the original rectangle/circle predicate.
// The index is rebuilt with scenery, so moving an authored prop cannot leave stale exclusions.
struct FPlantSpatialIndex
{
    static constexpr float CellSize=2000.f;
    TMap<FIntPoint,TArray<int32>> Cells;
    static FIntPoint Key(FVector2D P)
    { return FIntPoint(FMath::FloorToInt(P.X/CellSize),FMath::FloorToInt(P.Y/CellSize)); }
    void Add(FVector2D Center,FVector2D HalfSize,int32 Index)
    {
        const FIntPoint Min=Key(Center-HalfSize),Max=Key(Center+HalfSize);
        for(int32 X=Min.X;X<=Max.X;++X) for(int32 Y=Min.Y;Y<=Max.Y;++Y)
        { Cells.FindOrAdd(FIntPoint(X,Y)).Add(Index); }
    }
    const TArray<int32>* Find(FVector2D P) const { return Cells.Find(Key(P)); }
};
struct FMesh
{
    TArray<FVector> V,N;
    TArray<int32> I;
    TArray<FVector2D> UV;
    TArray<FLinearColor> Colors;
    void Triangle(FVector A,FVector B,FVector C)
    {
        const int32 Start=V.Num(); const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
        V.Append({A,B,C}); N.Append({Normal,Normal,Normal});
        Colors.Append({FLinearColor::White,FLinearColor::White,FLinearColor::White});
        UV.Append({FVector2D(A.X,A.Y)/1200.f,FVector2D(B.X,B.Y)/1200.f,FVector2D(C.X,C.Y)/1200.f});
        I.Append({Start,Start+1,Start+2});
    }
    void Quad(FVector A,FVector B,FVector C,FVector D,bool bNormalizedUV=false)
    {
        const int32 S=V.Num(); const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
        V.Append({A,B,C,D}); N.Append({Normal,Normal,Normal,Normal});
        Colors.Append({FLinearColor::White,FLinearColor::White,FLinearColor::White,FLinearColor::White});
        if(bNormalizedUV) { UV.Append({FVector2D(0,0),FVector2D(0,1),FVector2D(1,1),FVector2D(1,0)}); }
        else { UV.Append({FVector2D(A.X,A.Y)/1200.f,FVector2D(B.X,B.Y)/1200.f,FVector2D(C.X,C.Y)/1200.f,FVector2D(D.X,D.Y)/1200.f}); }
        I.Append({S,S+1,S+2,S,S+2,S+3});
    }
    void Box(FVector Center,FVector Size,FRotator Rotation=FRotator::ZeroRotator)
    {
        FVector P[8];
        for(int32 K=0;K<8;++K) { P[K]=Center+Rotation.RotateVector(FVector(K&1 ? .5f:-.5f,K&2 ? .5f:-.5f,K&4 ? .5f:-.5f)*Size); }
        Quad(P[0],P[2],P[3],P[1]); Quad(P[4],P[5],P[7],P[6]);
        Quad(P[0],P[1],P[5],P[4]); Quad(P[2],P[6],P[7],P[3]);
        Quad(P[0],P[4],P[6],P[2]); Quad(P[1],P[3],P[7],P[5]);
    }
    void Commit(UProceduralMeshComponent* Component,UMaterialInterface* Material,bool bCollision,int32& Total,int32 SectionIndex=0) const
    {
        if (V.IsEmpty()) { return; }
        // Geometry helpers retain outward mathematical normals; Unreal renders clockwise faces.
        TArray<int32> ClockwiseIndices=I;
        for(int32 Index=0;Index+2<ClockwiseIndices.Num();Index+=3) { Swap(ClockwiseIndices[Index+1],ClockwiseIndices[Index+2]); }
        Component->CreateMeshSection_LinearColor(SectionIndex,V,ClockwiseIndices,N,UV,Colors, {},bCollision);
        if(Material) { Component->SetMaterial(SectionIndex,Material); }
        Component->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
        Total+=I.Num()/3;
    }
};
float Segment(FVector2D Point,FVector A,FVector B,float& Alpha)
{
    const FVector2D P(A),D=FVector2D(B)-P;
    Alpha=FMath::Clamp(FVector2D::DotProduct(Point-P,D)/FMath::Max(1.,D.SizeSquared()),0.,1.);
    return FVector2D::Distance(Point,P+D*Alpha);
}
FBox2D Bounds(const UAscendJourneyTerrainDefinition* D)
{
    FBox2D Box(ForceInit);
    for(const auto& Patch:D->LandPatches) { Box+=Patch.Center-Patch.HalfSize*1.1; Box+=Patch.Center+Patch.HalfSize*1.1; }
    return Box;
}
float BridgeHeight(const FAscendJourneyBridge& B,float T) { return FMath::Lerp(B.Start.Z,B.End.Z,T)-B.Sag*FMath::Sin(T*PI); }
float BridgeGapExterior(const FAscendJourneyBridge& B,FVector2D Point)
{
    const FVector2D Start(B.Start),Delta=FVector2D(B.End)-Start;
    const float Length=Delta.Size(); const FVector2D Direction=Delta/Length;
    const float Along=FVector2D::DotProduct(Point-Start,Direction);
    const float Across=FVector2D::CrossProduct(Point-Start,Direction);
    const float BankWander=220.f*(1.f-FMath::Cos(Across/1900.f))*FMath::Sin(Across/2700.f);
    const float Margin=FMath::Min(Length*.3f,700.f);
    return FMath::Max(FMath::Abs(Across)-18000.f,FMath::Max(Margin+BankWander-Along,Along-(Length-Margin+BankWander)));
}
FVector TrailPoint(const UAscendJourneyTerrainDefinition* D,const TArray<FVector>& Points,int32 SegmentIndex,float T)
{
    const FVector A=Points[SegmentIndex-1],B=Points[SegmentIndex];
    const FVector Side=FVector::CrossProduct(FVector::UpVector,(B-A).GetSafeNormal2D());
    FVector P=FMath::Lerp(A,B,T);
    float Offset=145.f*FMath::Square(FMath::Sin(T*PI))*FMath::Sin(T*FVector::Dist2D(A,B)/2300.f+SegmentIndex);
    // A trail can wander through grass, but the authored bridge approaches and landmarks stay fixed.
    for(const auto& Bridge:D->Bridges)
    {
        float Alpha;
        const float Distance=JourneyTerrain::Segment(FVector2D(P),Bridge.Start,Bridge.End,Alpha);
        Offset*=FMath::SmoothStep(300.f,1400.f,Distance);
    }
    return P+Side*Offset;
}
struct FBoundaryVertex
{
    FVector Position;
    float Distance;
};
// Clip each of the same two heightfield triangles used by LocalGround. The contour crosses grid
// edges at interpolated positions, so cliffs do not inherit a staircase from whole-cell removal.
TArray<FBoundaryVertex,TInlineAllocator<5>> ClipTriangle(const FBoundaryVertex& A,const FBoundaryVertex& B,const FBoundaryVertex& C)
{
    const FBoundaryVertex Input[]={A,B,C};
    TArray<FBoundaryVertex,TInlineAllocator<5>> Result;
    for(int32 K=0;K<3;++K)
    {
        const auto& P=Input[K]; const auto& Q=Input[(K+1)%3];
        if(P.Distance>=0.f) { Result.Add(P); }
        if((P.Distance>=0.f)!=(Q.Distance>=0.f))
        {
            const float T=P.Distance/(P.Distance-Q.Distance);
            Result.Add({FMath::Lerp(P.Position,Q.Position,T),0.f});
        }
    }
    return Result;
}
void ConfigureBatch(UHierarchicalInstancedStaticMeshComponent* Batch,UStaticMesh* Mesh,float Cull)
{
    Batch->SetStaticMesh(Mesh); Batch->SetCullDistances(FMath::RoundToInt(Cull*.7f),FMath::RoundToInt(Cull));
}
void Sized(UHierarchicalInstancedStaticMeshComponent* Batch,FVector Center,FVector Size,FRotator Rotation=FRotator::ZeroRotator)
{
    UStaticMesh* Mesh=Batch->GetStaticMesh(); if (!Mesh) { return; }
    const FVector Native=Mesh->GetBounds().BoxExtent*2.f;
    const FVector Scale(Size.X/FMath::Max(1.,Native.X),Size.Y/FMath::Max(1.,Native.Y),Size.Z/FMath::Max(1.,Native.Z));
    Batch->AddInstance(FTransform(Rotation,Center-Rotation.RotateVector(Mesh->GetBounds().Origin*Scale),Scale));
}
}

AAscendJourneyTerrain::AAscendJourneyTerrain()
{
    PrimaryActorTick.bCanEverTick=false;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("TerrainRoot"));
    Ground=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("WalkableHighlands"));
    Cliffs=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HighlandCliffs"));
    Roads=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("JourneyTrails"));
    BridgeCollision=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PhysicalBridgeDecksAndRails"));
    Atmosphere=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CloudSeaVisualOnly"));
    Water=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DistantWaterVisualOnly"));
    for(auto* Mesh:{Ground.Get(),Cliffs.Get(),Roads.Get(),BridgeCollision.Get(),Atmosphere.Get(),Water.Get()})
    {
        Mesh->SetupAttachment(RootComponent); Mesh->bUseComplexAsSimpleCollision=true; Mesh->bUseAsyncCooking=false;
        Mesh->SetCollisionObjectType(ECC_WorldStatic); Mesh->SetCollisionResponseToAllChannels(ECR_Block);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mesh->SetCanEverAffectNavigation(Mesh==Ground || Mesh==BridgeCollision);
    }
    const TCHAR* Names[]={TEXT("Trees"),TEXT("Grass"),TEXT("Rocks"),TEXT("VillageHouses"),TEXT("Windmills"),
        TEXT("SideHallRuins"),TEXT("RoadLamps"),TEXT("CampAndDescentPlatforms"),TEXT("BridgeMeshes"),TEXT("DistantCloudBanks")};
    for (int32 K=0;K<JourneyTerrain::Count;++K)
    {
        auto* Batch=CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(FName(Names[K]));
        Batch->SetupAttachment(RootComponent); Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCanEverAffectNavigation(false); Batches.Add(Batch);
    }
    Batches[JourneyTerrain::Grass]->SetCastShadow(false); Batches[JourneyTerrain::Clouds]->SetCastShadow(false);
    Atmosphere->SetCastShadow(false); Water->SetCastShadow(false);
}
void AAscendJourneyTerrain::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (bPreviewInEditor && Definition) { BuildPreview(); }
}
void AAscendJourneyTerrain::BeginPlay()
{
    Super::BeginPlay(); if (!bBuilt) { BuildPreview(); }
}
void AAscendJourneyTerrain::ClearPreview()
{
    GrassGroups.Reset();
    for(auto& Component:GeneratedVisualComponents)
    {
        if(IsValid(Component)) { RemoveInstanceComponent(Component); Component->DestroyComponent(); }
    }
    GeneratedVisualComponents.Reset(); MeadowVirtualTexture=nullptr; SharedVisualSource=nullptr;
    for(auto* Mesh:{Ground.Get(),Cliffs.Get(),Roads.Get(),BridgeCollision.Get(),Atmosphere.Get(),Water.Get()})
    { Mesh->ClearAllMeshSections(); Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
    for(auto& Batch:Batches) { Batch->ClearInstances(); }
    GroundCells.Reset(); CachedGridSpacing=0.f;
    TriangleCount=0; bBuilt=false;
}
bool AAscendJourneyTerrain::BuildPreview()
{
    ClearPreview();
    if (!Definition || !Definition->IsValidDefinition()) { return false; }
    SharedVisualSource=Definition->SkyCityVisualSource.LoadSynchronous();
    const auto& P=Definition->Palette;
    UStaticMesh* Meshes[]={P.TreeMesh.LoadSynchronous(),P.GrassMesh.LoadSynchronous(),P.RockMesh.LoadSynchronous(),P.HouseMesh.LoadSynchronous(),
        P.WindmillMesh.LoadSynchronous(),P.RuinMesh.LoadSynchronous(),P.LampMesh.LoadSynchronous(),P.PlatformMesh.LoadSynchronous(),P.BridgeMesh.LoadSynchronous(),P.CloudMesh.LoadSynchronous()};
    for(int32 K=0;K<JourneyTerrain::Count;++K)
    { JourneyTerrain::ConfigureBatch(Batches[K],Meshes[K],K==JourneyTerrain::Grass ? Definition->GrassCullDistance:Definition->PropCullDistance); }
    if (Definition->bMirrorTideEntry) { BuildTideEntry(); }
    else { BuildLand(); BuildRoads(); BuildBridges(); BuildGrassGroups(); BuildScenery(); }
    bBuilt=true; return true;
}

void AAscendJourneyTerrain::BuildGrassGroups()
{
    if(!SharedVisualSource)
    {
        GrassGroups.Add(Batches[JourneyTerrain::Grass]);
        return;
    }
    // The legacy palette batch stays empty; shared grass uses transient components just
    // like SkyCity, so runtime RVTs and preview wind MIDs never become authored assets.
    Batches[JourneyTerrain::Grass]->SetStaticMesh(nullptr);
    for(const auto& Asset:SharedVisualSource->GrassMeshes)
    {
        auto* Mesh=Asset.LoadSynchronous(); if(!Mesh) { continue; }
        auto* Group=NewObject<UHierarchicalInstancedStaticMeshComponent>(this,NAME_None,RF_Transient|RF_DuplicateTransient);
        Group->SetupAttachment(RootComponent); Group->SetStaticMesh(Mesh);
        Group->SetMobility(EComponentMobility::Movable); Group->SetCollisionProfileName(TEXT("NoCollision"));
        Group->SetCanEverAffectNavigation(false); Group->SetGenerateOverlapEvents(false);
        Group->ComponentTags.Append({TEXT("JourneyGeneratedVisual"),TEXT("JourneyGrass")});
        Group->SetCullDistances(FMath::RoundToInt(Definition->GrassCullDistance*.7f),FMath::RoundToInt(Definition->GrassCullDistance));
        Group->SetCastShadow(SharedVisualSource->bGrassCastShadows);
        Group->bAffectDistanceFieldLighting=SharedVisualSource->bGrassCastShadows;
        for(int32 Slot=0;Slot<Group->GetNumMaterials();++Slot)
        {
            auto* Original=Group->GetMaterial(Slot); if(!Original) { continue; }
            if(const auto* Override=SharedVisualSource->GrassMaterialOverrides.Find(Original->GetFName()))
            { if(auto* Material=Override->LoadSynchronous()) { Group->SetMaterial(Slot,Material); } }
            auto* MID=Group->CreateDynamicMaterialInstance(Slot);
            MID->SetScalarParameterValue(TEXT("SkyIslandRVTEnabled"),MeadowVirtualTexture ? 1.f:0.f);
            const auto Bounds=Mesh->GetBounds();
            MID->SetScalarParameterValue(TEXT("FoliageRootLocalZ"),Bounds.Origin.Z-Bounds.BoxExtent.Z);
            if(MeadowVirtualTexture) { MID->SetRuntimeVirtualTextureParameterValue(TEXT("SkyIslandGroundRVT"),MeadowVirtualTexture); }
        }
        AddInstanceComponent(Group); Group->RegisterComponent();
        GeneratedVisualComponents.Add(Group); GrassGroups.Add(Group);
    }
}

void AAscendJourneyTerrain::BuildMeadowVirtualTexture(const TArray<FVector>& Vertices,const TArray<int32>& Indices,
    const TArray<FVector>& Normals,const TArray<FVector2D>& UVs,UMaterialInterface* Material)
{
    if(!SharedVisualSource || !Material || Vertices.IsEmpty() || Indices.IsEmpty()) { return; }
    auto* Template=SharedVisualSource->MeadowVirtualTexture.LoadSynchronous(); if(!Template) { return; }
    FBox Bounds(ForceInit);
    for(const auto& Vertex:Vertices) { Bounds+=GetActorTransform().TransformPosition(Vertex); }
    Bounds=Bounds.ExpandBy(FVector(256,256,700));
    MeadowVirtualTexture=DuplicateObject<URuntimeVirtualTexture>(Template,this);
    MeadowVirtualTexture->SetFlags(RF_Transient|RF_DuplicateTransient);
    auto* Volume=NewObject<URuntimeVirtualTextureComponent>(this,NAME_None,RF_Transient|RF_DuplicateTransient);
    Volume->ComponentTags.Append({TEXT("JourneyGeneratedVisual"),TEXT("JourneyMeadowRVT")});
    Volume->SetupAttachment(RootComponent);
    // RVT coordinates start at the minimum corner, not at the volume's center.
    Volume->SetWorldTransform(FTransform(FQuat::Identity,Bounds.Min,Bounds.GetSize()));
    Volume->SetVirtualTexture(MeadowVirtualTexture);
    AddInstanceComponent(Volume); Volume->RegisterComponent(); GeneratedVisualComponents.Add(Volume);

    // Procedural meshes do not submit the static batches collected by RVT. Reuse
    // SkyCity's invisible static writer with the exact visible surface and material.
    FMeshDescription Description; FStaticMeshAttributes Attributes(Description); Attributes.Register();
    Attributes.GetVertexInstanceUVs().SetNumChannels(1);
    const auto PolygonGroup=Description.CreatePolygonGroup();
    Attributes.GetPolygonGroupMaterialSlotNames()[PolygonGroup]=TEXT("Meadow");
    for(int32 I=0;I<Indices.Num();I+=3)
    {
        TArray<FVertexInstanceID,TInlineAllocator<3>> Corners;
        for(int32 J:{0,2,1})
        {
            const int32 Index=Indices[I+J]; const auto Vertex=Description.CreateVertex();
            Attributes.GetVertexPositions()[Vertex]=FVector3f(Vertices[Index]);
            const auto Corner=Description.CreateVertexInstance(Vertex);
            Attributes.GetVertexInstanceNormals()[Corner]=FVector3f(Normals[Index]);
            Attributes.GetVertexInstanceTangents()[Corner]=FVector3f(FVector::VectorPlaneProject(FVector::ForwardVector,Normals[Index]).GetSafeNormal());
            Attributes.GetVertexInstanceBinormalSigns()[Corner]=1.f;
            Attributes.GetVertexInstanceColors()[Corner]=FVector4f(1,1,1,1);
            Attributes.GetVertexInstanceUVs().Set(Corner,0,FVector2f(UVs[Index])); Corners.Add(Corner);
        }
        Description.CreateTriangle(PolygonGroup,Corners);
    }
    auto* Mesh=NewObject<UStaticMesh>(this,NAME_None,RF_Transient|RF_DuplicateTransient);
    Mesh->GetStaticMaterials().Add(FStaticMaterial(Material,TEXT("Meadow")));
    Mesh->GetStaticMaterials()[0].UVChannelData=FMeshUVChannelInfo(100.f);
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bFastBuild=true; Params.bBuildSimpleCollision=false; Params.bCommitMeshDescription=false; Params.bMarkPackageDirty=false;
    if(!Mesh->BuildFromMeshDescriptions({&Description},Params))
    { UE_LOG(LogTemp,Error,TEXT("[Journey] Failed to build shared meadow RVT writer.")); return; }
    Mesh->GetBodySetup()->CollisionTraceFlag=CTF_UseSimpleAsComplex;
    Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData=true;
    auto* Writer=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient|RF_DuplicateTransient);
    Writer->ComponentTags.Append({TEXT("JourneyGeneratedVisual"),TEXT("JourneyMeadowRVTWriter")});
    Writer->SetupAttachment(RootComponent); Writer->SetMobility(EComponentMobility::Movable);
    Writer->SetCollisionProfileName(TEXT("NoCollision")); Writer->SetCanEverAffectNavigation(false); Writer->SetGenerateOverlapEvents(false);
    Writer->SetStaticMesh(Mesh); Writer->SetMaterial(0,Material);
    Writer->RuntimeVirtualTextures.Add(MeadowVirtualTexture);
    Writer->VirtualTextureRenderPassType=ERuntimeVirtualTextureMainPassType::Never;
    Writer->SetCastShadow(false); Writer->SetRenderInDepthPass(false);
    Writer->SetVisibleInRayTracing(false); Writer->SetAffectDistanceFieldLighting(false);
    AddInstanceComponent(Writer); Writer->RegisterComponent(); GeneratedVisualComponents.Add(Writer);
}
float AAscendJourneyTerrain::EffectiveGridSpacing() const
{
    if (!Definition) { return 500.f; }
    const FVector2D Size=JourneyTerrain::Bounds(Definition).GetSize();
    return FMath::Max(Definition->GridSpacing,static_cast<float>(FMath::Sqrt(Size.X*Size.Y/60000.)));
}
bool AAscendJourneyTerrain::InBridgeGap(FVector2D Point) const
{
    for (const auto& B:Definition->Bridges)
    {
        if (JourneyTerrain::BridgeGapExterior(B,Point)<0.f) { return true; }
    }
    return false;
}
bool AAscendJourneyTerrain::InLand(FVector2D Point) const
{
    return LandBoundaryDistance(Point)>=0.f;
}
float AAscendJourneyTerrain::LandBoundaryDistance(FVector2D Point) const
{
    float Land=-MAX_flt;
    for (const auto& Patch:Definition->LandPatches)
    {
        const FVector2D P=(Point-Patch.Center)/Patch.HalfSize;
        const float Angle=FMath::Atan2(P.Y,P.X);
        const float Edge=1.f+.055f*FMath::Sin(Angle*5.f+Definition->Seed*.01f)+.022f*FMath::Sin(Angle*11.f+Patch.Center.X*.0003f);
        const float Distance=(Edge-P.Size())*Patch.HalfSize.GetMin();
        // Round the joins of neighboring meadows without flattening their individual lobes.
        const float H=FMath::Max(0.f,900.f-FMath::Abs(Land-Distance))/900.f;
        Land=FMath::Max(Land,Distance)+H*H*225.f;
    }
    Land=FMath::Min(Land,static_cast<float>(FVector2D::Distance(Point,Definition->DescentWellCenter))-Definition->DescentWellRadius);
    for(const auto& Bridge:Definition->Bridges) { Land=FMath::Min(Land,JourneyTerrain::BridgeGapExterior(Bridge,Point)); }
    return Land;
}
float AAscendJourneyTerrain::RoadHeight(FVector2D Point,float* Distance) const
{
    double Best=MAX_dbl; float Result=0.f;
    const auto Visit=[&](const TArray<FVector>& Points)
    {
        for(int32 I=1;I<Points.Num();++I)
        {
            float T; JourneyTerrain::Segment(Point,Points[I-1],Points[I],T);
            const float D=FVector2D::Distance(Point,FVector2D(JourneyTerrain::TrailPoint(Definition,Points,I,T)));
            if (D<Best) { Best=D; Result=FMath::Lerp(Points[I-1].Z,Points[I].Z,T); }
        }
    };
    Visit(Definition->MainPath); for(const auto& Trail:Definition->Branches) { Visit(Trail.Points); }
    if (Distance) { *Distance=Best; } return Result;
}
float AAscendJourneyTerrain::LandHeight(FVector2D Point) const
{
    float Distance=0.f; const float Base=RoadHeight(Point,&Distance);
    if(Definition->bUseBasinLandscape)
    {
        const FVector2D P=(Point-Definition->BasinCenter)/Definition->BasinHalfSize;
        const float Radius=static_cast<float>(P.Size());
        const float Angle=FMath::Atan2(P.Y,P.X);
        // Broad shoulders frame a calm central town site. Warping begins outside the flat
        // centre, so the authored castle foundation is not corrugated by the hillside noise.
        const float Outside=FMath::SmoothStep(.27f,.52f,Radius);
        const float WarpedRadius=Radius+Outside*(.035f*FMath::Sin(Angle*3.f+.7f)+.025f*FMath::Sin(Angle*5.f));
        const float Shoulder=FMath::SmoothStep(.29f,1.03f,WarpedRadius);
        // Upper shelves have a gentle rear slope and a short escarpment on selected sides.
        const float ShelfSide=FMath::SmoothStep(.30f,.78f,FMath::Abs(FMath::Sin(Angle)));
        const float Shelf=FMath::SmoothStep(.72f,.80f,WarpedRadius);
        const float Rise=FMath::Lerp(Shoulder,.82f*Shoulder+.18f*Shelf,ShelfSide);
        const float Rolling=340.f*FMath::Sin(Point.X/6800.f+.4f)*FMath::Cos(Point.Y/8100.f)
            +110.f*FMath::Sin((Point.X+Point.Y)/3300.f)*FMath::Cos((Point.X-Point.Y)/4700.f);
        const float Basin=FMath::Lerp(Definition->BasinFloorHeight,Definition->BasinRimHeight,Rise)+Outside*Rolling;
        // Blend once from the nearest authored road, including branches. Multiplying a
        // blend for every landmark would erase the relief around densely sampled routes.
        return FMath::Lerp(Base,Basin,FMath::SmoothStep(700.f,2500.f,Distance));
    }
    float Weights=0.f,Relief=0.f,Offset=0.f;
    for(const auto& Patch:Definition->LandPatches)
    {
        const float W=FMath::Max(0.,1.-((Point-Patch.Center)/Patch.HalfSize).SizeSquared());
        Weights+=W; Relief+=W*Patch.Relief; Offset+=W*Patch.ElevationOffset;
    }
    if (Weights>SMALL_NUMBER) { Relief/=Weights; Offset/=Weights; }
    float Blend=FMath::SmoothStep(FMath::Max(Definition->MainPathWidth*.6f,420.f),2000.f,Distance);
    // Keep the village/camp/repair pads gentle even though the meadow rises beside the narrower trail.
    for(const FVector& Landmark:Definition->MainPath)
    { Blend*=FMath::SmoothStep(700.f,1500.f,static_cast<float>(FVector2D::Distance(Point,FVector2D(Landmark)))); }
    for(const auto& Branch:Definition->Branches)
    { Blend*=FMath::SmoothStep(500.f,1000.f,static_cast<float>(FVector2D::Distance(Point,FVector2D(Branch.Points.Last())))); }
    const float Broad=.58f*FMath::Sin(Point.X/3700.f+.4f)*FMath::Cos(Point.Y/4700.f)+.24f*FMath::Sin((Point.X+Point.Y)/2300.f);
    const float Detail=.18f*FMath::PerlinNoise2D(Point/1300.f);
    float Height=Base+Blend*(Offset+Relief*(Broad+Detail));
    const float Grid=EffectiveGridSpacing();
    for(const auto& Bridge:Definition->Bridges)
    {
        const FVector2D Delta=FVector2D(Bridge.End-Bridge.Start),Q=Point-FVector2D(Bridge.Start);
        const float Length=Delta.Size();
        const float Along=FVector2D::DotProduct(Q,Delta)/(Length*Length);
        const float AlongDistance=Along*Length;
        if(AlongDistance<-Grid || AlongDistance>Length+Grid) { continue; }
        const float Across=FMath::Abs(FVector2D::CrossProduct(Q,Delta/Length));
        const float GridMargin=FMath::Max(250.f,Grid*1.42f+20.f);
        const float SideBlend=1.f-FMath::SmoothStep(Bridge.Width*.5f+GridMargin,Bridge.Width*.5f+GridMargin+400.f,Across);
        const float EndBlend=FMath::SmoothStep(-Grid,0.f,AlongDistance)*(1.f-FMath::SmoothStep(Length,Length+Grid,AlongDistance));
        // The bank overlaps 700 cm of each bridge end. Match its physical height to the
        // sagging deck, including the grid vertices supporting that corridor, so the end
        // of the bank cannot become a 50-60 cm step that stops a returning character.
        // Leave enough clearance for the sampled heightfield and curved art, and blend
        // beyond both ends so interpolation cannot bring an outer vertex back through the deck.
        const float Deck=JourneyTerrain::BridgeHeight(Bridge,FMath::Clamp(Along,0.f,1.f))-20.f;
        Height=FMath::Lerp(Height,FMath::Min(Height,Deck),SideBlend*EndBlend);
    }
    return Height;
}
bool AAscendJourneyTerrain::LocalGround(FVector2D Point,float& Height,bool bIncludeBridge) const
{
    if (!Definition || !Definition->IsValidDefinition() || Point.ContainsNaN()) { return false; }
    if (Definition->bMirrorTideEntry)
    { if (FMath::Square(Point.X/4200.)+FMath::Square(Point.Y/3200.)>.92) { return false; } Height=0.f; return true; }
    bool bHasBridge=false; float BridgeFloor=-MAX_flt;
    if (bIncludeBridge)
    {
        for (const auto& B:Definition->Bridges)
        {
            float T; if (JourneyTerrain::Segment(Point,B.Start,B.End,T)<=B.Width*.5f)
            {
                const FVector2D Delta=FVector2D(B.End-B.Start),Q=Point-FVector2D(B.Start);
                const float Raw=FVector2D::DotProduct(Q,Delta)/FMath::Max(1.,Delta.SizeSquared());
                if (Raw>=0.f && Raw<=1.f)
                { bHasBridge=true; BridgeFloor=FMath::Max(BridgeFloor,JourneyTerrain::BridgeHeight(B,T)); }
            }
        }
    }
    // The bank overlaps the first/last part of a sagging deck. Return the higher actual
    // walking surface there, just as a downward physics trace does, rather than the deck below it.
    Height=BridgeFloor;
    const float Step=CachedGridSpacing>0.f ? CachedGridSpacing:EffectiveGridSpacing();
    const float X=FMath::FloorToFloat(Point.X/Step)*Step,Y=FMath::FloorToFloat(Point.Y/Step)*Step;
    const float U=(Point.X-X)/Step,V=(Point.Y-Y)/Step;
    if(CachedGridSpacing==Step)
    {
        const FGroundCell* Cell=GroundCells.Find(FIntPoint(FMath::FloorToInt(Point.X/Step),FMath::FloorToInt(Point.Y/Step)));
        if(!Cell) { return bHasBridge; }
        const FVector4& D=Cell->Boundary;
        const float Boundary=V<=U ? D.X+(D.Y-D.X)*U+(D.Z-D.Y)*V:D.X+(D.Z-D.W)*U+(D.W-D.X)*V;
        if(Boundary<0.f) { return bHasBridge; }
        const FVector4& H=Cell->Heights;
        Height=V<=U ? H.X+(H.Y-H.X)*U+(H.Z-H.Y)*V:H.X+(H.Z-H.W)*U+(H.W-H.X)*V;
        if(bHasBridge) { Height=FMath::Max(Height,BridgeFloor); }
        return true;
    }
    const FVector2D P[]={FVector2D(X,Y),FVector2D(X+Step,Y),FVector2D(X+Step,Y+Step),FVector2D(X,Y+Step)};
    const float DA=LandBoundaryDistance(P[0]),DB=LandBoundaryDistance(P[1]),DC=LandBoundaryDistance(P[2]),DD=LandBoundaryDistance(P[3]);
    const float Boundary=V<=U ? DA+(DB-DA)*U+(DC-DB)*V:DA+(DC-DD)*U+(DD-DA)*V;
    if(Boundary<0.f) { return bHasBridge; }
    const float A=LandHeight(P[0]),B=LandHeight(P[1]),C=LandHeight(P[2]),D=LandHeight(P[3]);
    Height=V<=U ? A+(B-A)*U+(C-B)*V:A+(C-D)*U+(D-A)*V;
    if(bHasBridge) { Height=FMath::Max(Height,BridgeFloor); }
    return true;
}
bool AAscendJourneyTerrain::FindGroundLocation(FVector WorldPoint,FVector& GroundPoint) const
{
    if (WorldPoint.ContainsNaN()) { return false; }
    const FVector Local=GetActorTransform().InverseTransformPosition(WorldPoint); float Height;
    if (!LocalGround(FVector2D(Local),Height)) { return false; }
    GroundPoint=GetActorTransform().TransformPosition(FVector(Local.X,Local.Y,Height)); return true;
}
FVector AAscendJourneyTerrain::GetGroundLocation(FVector WorldPoint) const
{
    FVector GroundPoint; return FindGroundLocation(WorldPoint,GroundPoint) ? GroundPoint:WorldPoint;
}
bool AAscendJourneyTerrain::IsWalkableLocation(FVector WorldPoint) const
{
    FVector GroundPoint; return FindGroundLocation(WorldPoint,GroundPoint);
}
TArray<FVector> AAscendJourneyTerrain::GetMainPathWorld() const
{
    TArray<FVector> Result; if (!Definition) { return Result; }
    const TArray<FVector> Points=Definition->bMirrorTideEntry ? TArray<FVector>{FVector(-1000,0,0),FVector(1800,0,0)}:Definition->MainPath;
    for(const auto& Point:Points) { Result.Add(GetActorTransform().TransformPosition(Point)); } return Result;
}
int32 AAscendJourneyTerrain::GetVegetationInstanceCount() const
{
    int32 Count=Batches[JourneyTerrain::Trees]->GetInstanceCount();
    for(const auto& Group:GrassGroups) { if(Group) { Count+=Group->GetInstanceCount(); } }
    return Count;
}
void AAscendJourneyTerrain::BuildLand()
{
    using namespace JourneyTerrain;
    FMesh Surface,Walls; const float Step=EffectiveGridSpacing(); const FBox2D Box=Bounds(Definition);
    const int32 MinX=FMath::FloorToInt(Box.Min.X/Step),MaxX=FMath::CeilToInt(Box.Max.X/Step);
    const int32 MinY=FMath::FloorToInt(Box.Min.Y/Step),MaxY=FMath::CeilToInt(Box.Max.Y/Step);
    const auto SmoothNormal=[&](FVector P)
    {
        constexpr float E=60.f;
        const float DX=(LandHeight(FVector2D(P.X+E,P.Y))-LandHeight(FVector2D(P.X-E,P.Y)))/(2.f*E);
        const float DY=(LandHeight(FVector2D(P.X,P.Y+E))-LandHeight(FVector2D(P.X,P.Y-E)))/(2.f*E);
        return FVector(-DX,-DY,1).GetSafeNormal();
    };
    const auto AddTriangle=[&](const FBoundaryVertex& A,const FBoundaryVertex& B,const FBoundaryVertex& C)
    {
        const auto Poly=ClipTriangle(A,B,C);
        for(int32 K=1;K+1<Poly.Num();++K)
        {
            if(FVector::CrossProduct(Poly[K].Position-Poly[0].Position,Poly[K+1].Position-Poly[0].Position).SizeSquared()<1.f) { continue; }
            Surface.Triangle(Poly[0].Position,Poly[K].Position,Poly[K+1].Position);
            const int32 Start=Surface.N.Num()-3;
            for(int32 N=0;N<3;++N) { Surface.N[Start+N]=SmoothNormal(Surface.V[Start+N]); }
        }
        for(int32 K=0;K<Poly.Num();++K)
        {
            const auto& P=Poly[K]; const auto& Q=Poly[(K+1)%Poly.Num()];
            if(P.Distance!=0.f || Q.Distance!=0.f || FVector::DistSquared2D(P.Position,Q.Position)<1.f) { continue; }
            FVector Left=P.Position,Right=Q.Position;
            // Narrow rock ledges and tapering strata replace the uniform, vertical grid-cell skirt.
            for(int32 Ring=1;Ring<=4;++Ring)
            {
                const float Depth[]={0.f,.10f,.36f,.70f,1.f};
                const float Bulge[]={0.f,50.f,150.f,-120.f,-620.f};
                const auto Lower=[&](FVector Top)
                {
                    constexpr float E=40.f;
                    const float DX=LandBoundaryDistance(FVector2D(Top.X+E,Top.Y))-LandBoundaryDistance(FVector2D(Top.X-E,Top.Y));
                    const float DY=LandBoundaryDistance(FVector2D(Top.X,Top.Y+E))-LandBoundaryDistance(FVector2D(Top.X,Top.Y-E));
                    const FVector Outward=FVector(-DX,-DY,0).GetSafeNormal();
                    const float Noise=FMath::PerlinNoise2D(FVector2D(Top)/1100.f+FVector2D(Ring*13.f,0));
                    return Top+Outward*(Bulge[Ring]+Noise*75.f*Ring)-FVector(0,0,Definition->CliffDepth*Depth[Ring]*(1.f+Noise*.12f));
                };
                const FVector LowerLeft=Lower(P.Position),LowerRight=Lower(Q.Position);
                const int32 First=Walls.V.Num();
                Walls.Quad(Left,LowerLeft,LowerRight,Right);
                Walls.Colors[First].A=Walls.Colors[First+3].A=1.f-Depth[Ring-1];
                Walls.Colors[First+1].A=Walls.Colors[First+2].A=1.f-Depth[Ring];
                Left=LowerLeft; Right=LowerRight;
            }
        }
    };
    for(int32 X=MinX;X<MaxX;++X) for(int32 Y=MinY;Y<MaxY;++Y)
    {
        FBoundaryVertex P[4];
        const FVector2D XY[]={FVector2D(X*Step,Y*Step),FVector2D((X+1)*Step,Y*Step),FVector2D((X+1)*Step,(Y+1)*Step),FVector2D(X*Step,(Y+1)*Step)};
        bool bAnyInside=false;
        for(int32 K=0;K<4;++K)
        {
            P[K].Distance=LandBoundaryDistance(XY[K]);
            bAnyInside|=P[K].Distance>=0.f;
        }
        if(!bAnyInside) { continue; }
        for(int32 K=0;K<4;++K) { P[K].Position=FVector(XY[K],LandHeight(XY[K])); }
        GroundCells.Add(FIntPoint(X,Y),FGroundCell{
            FVector4(P[0].Position.Z,P[1].Position.Z,P[2].Position.Z,P[3].Position.Z),
            FVector4(P[0].Distance,P[1].Distance,P[2].Distance,P[3].Distance)});
        AddTriangle(P[0],P[1],P[2]); AddTriangle(P[0],P[2],P[3]);
    }
    CachedGridSpacing=Step;
    UMaterialInterface* GroundMaterial=Definition->Palette.GroundMaterial.LoadSynchronous();
    UMaterialInterface* CliffMaterial=Definition->Palette.CliffMaterial.LoadSynchronous();
    if(SharedVisualSource)
    {
        if(auto* Source=SharedVisualSource->GroundMaterial.LoadSynchronous())
        {
            auto* MID=UMaterialInstanceDynamic::Create(Source,this);
            // Journey owns its continuous trail geometry, not SkyCity's radial gate paths.
            MID->SetScalarParameterValue(TEXT("SkyIslandIntegratedPaths"),0.f); GroundMaterial=MID;
        }
        if(auto* Source=SharedVisualSource->CliffMaterial.LoadSynchronous()) { CliffMaterial=Source; }
    }
    Surface.Commit(Ground,GroundMaterial,true,TriangleCount);
    Walls.Commit(Cliffs,CliffMaterial,true,TriangleCount);
    BuildMeadowVirtualTexture(Surface.V,Surface.I,Surface.N,Surface.UV,GroundMaterial);
}
void AAscendJourneyTerrain::BuildRoads()
{
    JourneyTerrain::FMesh Mesh;
    struct FTrailVertex { FVector Position; float Alpha; };
    using FTrailPolygon=TArray<FTrailVertex,TInlineAllocator<8>>;
    const auto AddOutsideBridges=[&](const FTrailPolygon& Quad)
    {
        TArray<FTrailPolygon,TInlineAllocator<4>> Polygons; Polygons.Add(Quad);
        for(const auto& Bridge:Definition->Bridges)
        {
            const FVector Forward=(Bridge.End-Bridge.Start).GetSafeNormal2D();
            const FVector Side=FVector::CrossProduct(FVector::UpVector,Forward);
            const float Length=FVector::Dist2D(Bridge.Start,Bridge.End);
            const auto PlaneDistance=[&](FVector Position,int32 Plane)
            {
                const FVector Delta=Position-Bridge.Start;
                const float Along=FVector::DotProduct(Delta,Forward),Across=FVector::DotProduct(Delta,Side);
                switch(Plane)
                {
                    case 0:return Along;
                    case 1:return Length-Along;
                    case 2:return Bridge.Width*.5f-Across;
                    default:return Bridge.Width*.5f+Across;
                }
            };
            const auto Clip=[&](const FTrailPolygon& Polygon,int32 Plane,bool bInside)
            {
                FTrailPolygon Result;
                for(int32 I=0;I<Polygon.Num();++I)
                {
                    const auto& A=Polygon[I]; const auto& B=Polygon[(I+1)%Polygon.Num()];
                    const float DA=PlaneDistance(A.Position,Plane)*(bInside ? 1.f:-1.f);
                    const float DB=PlaneDistance(B.Position,Plane)*(bInside ? 1.f:-1.f);
                    if(DA>=0.f) { Result.Add(A); }
                    if((DA>=0.f)!=(DB>=0.f))
                    {
                        const float T=DA/(DA-DB);
                        Result.Add({FMath::Lerp(A.Position,B.Position,T),FMath::Lerp(A.Alpha,B.Alpha,T)});
                    }
                }
                return Result;
            };
            TArray<FTrailPolygon,TInlineAllocator<4>> Outside;
            for(const auto& Polygon:Polygons)
            {
                FTrailPolygon Remainder=Polygon;
                // Subtract the real deck footprint. Each outside slice is retained once;
                // the final inside polygon is discarded, preventing coplanar dirt/stone faces.
                for(int32 Plane=0;Plane<4 && Remainder.Num()>=3;++Plane)
                {
                    auto Slice=Clip(Remainder,Plane,false);
                    if(Slice.Num()>=3) { Outside.Add(MoveTemp(Slice)); }
                    Remainder=Clip(Remainder,Plane,true);
                }
            }
            Polygons=MoveTemp(Outside);
        }
        for(const auto& Polygon:Polygons) for(int32 I=1;I+1<Polygon.Num();++I)
        {
            const auto& A=Polygon[0]; const auto& B=Polygon[I]; const auto& C=Polygon[I+1];
            if(FVector::CrossProduct(B.Position-A.Position,C.Position-A.Position).SizeSquared()<1.f) { continue; }
            const int32 Start=Mesh.V.Num(); Mesh.Triangle(A.Position,B.Position,C.Position);
            Mesh.Colors[Start].A=A.Alpha; Mesh.Colors[Start+1].A=B.Alpha; Mesh.Colors[Start+2].A=C.Alpha;
        }
    };
    const auto Trail=[&](const TArray<FVector>& Points,float Width)
    {
        for(int32 I=1;I<Points.Num();++I)
        {
            const FVector A=Points[I-1],B=Points[I];
            const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(A,B)/220.f));
            const auto CrossSection=[&](float T,TArray<FVector,TInlineAllocator<5>>& Out)
            {
                const FVector Center=JourneyTerrain::TrailPoint(Definition,Points,I,T);
                const FVector Before=JourneyTerrain::TrailPoint(Definition,Points,I,FMath::Max(0.f,T-.001f));
                const FVector After=JourneyTerrain::TrailPoint(Definition,Points,I,FMath::Min(1.f,T+.001f));
                FVector Tangent=(After-Before).GetSafeNormal2D();
                // Both segments must share the same cross-section at an authored bend.
                // Independent end tangents leave a triangular grass wedge at the joint.
                const int32 Joint=T<=KINDA_SMALL_NUMBER ? I-1:(T>=1.f-KINDA_SMALL_NUMBER ? I:INDEX_NONE);
                if(Joint>0 && Joint<Points.Num()-1)
                {
                    Tangent=((Points[Joint]-Points[Joint-1]).GetSafeNormal2D()+
                        (Points[Joint+1]-Points[Joint]).GetSafeNormal2D()).GetSafeNormal2D();
                }
                const FVector Side=FVector::CrossProduct(FVector::UpVector,Tangent);
                float HalfWidth=Width*.5f;
                for(const auto& Bridge:Definition->Bridges)
                {
                    float Alpha; const float Distance=JourneyTerrain::Segment(FVector2D(Center),Bridge.Start,Bridge.End,Alpha);
                    const float Approach=1.f-FMath::SmoothStep(100.f,1800.f,Distance);
                    HalfWidth=FMath::Lerp(HalfWidth,Bridge.Width*.5f,Approach);
                }
                for(const float Across:{-1.f,-.65f,0.f,.65f,1.f})
                {
                    const float EdgeNoise=30.f*FMath::PerlinNoise2D(FVector2D(Center)/700.f+FVector2D(Across*7.f,0));
                    FVector P=Center+Side*(Across*(HalfWidth+EdgeNoise)); float Z;
                    if(InBridgeGap(FVector2D(P)) || !LocalGround(FVector2D(P),Z,false)) { return false; }
                    P.Z=Z+3.f; Out.Add(P);
                }
                return true;
            };
            for(int32 J=0;J<Steps;++J)
            {
                TArray<FVector,TInlineAllocator<5>> P,Q;
                if(!CrossSection(J/static_cast<float>(Steps),P) || !CrossSection((J+1)/static_cast<float>(Steps),Q)) { continue; }
                constexpr float Alpha[]={0.f,1.f,1.f,1.f,0.f};
                const auto ClearingBlend=[&](FVector Point)
                {
                    float Blend=1.f;
                    for(const auto& Branch:Definition->Branches)
                    { Blend=FMath::Min(Blend,FMath::SmoothStep(200.f,550.f,static_cast<float>(FVector::Dist2D(Point,Branch.Points.Last())))); }
                    return Blend;
                };
                const float StartBlend=ClearingBlend(P[2]),EndBlend=ClearingBlend(Q[2]);
                for(int32 K=0;K<4;++K)
                {
                    // The road material blends the same world-space meadow at alpha zero. This
                    // avoids a hard strip edge while keeping the center useful for wayfinding.
                    AddOutsideBridges(FTrailPolygon{
                        {P[K],Alpha[K]*StartBlend},{Q[K],Alpha[K]*EndBlend},
                        {Q[K+1],Alpha[K+1]*EndBlend},{P[K+1],Alpha[K+1]*StartBlend}});
                }
            }
        }
    };
    Trail(Definition->MainPath,Definition->MainPathWidth);
    for(const auto& Branch:Definition->Branches) { Trail(Branch.Points,Branch.Width); }
    Mesh.Commit(Roads,Definition->Palette.PathMaterial.LoadSynchronous(),false,TriangleCount);
}
void AAscendJourneyTerrain::BuildBridges()
{
    using namespace JourneyTerrain;
    FMesh Deck,Physical;
    for(const auto& B:Definition->Bridges)
    {
        const FVector Forward=(B.End-B.Start).GetSafeNormal2D(),Side=FVector::CrossProduct(FVector::UpVector,Forward);
        const float Length=FVector::Dist2D(B.Start,B.End); const int32 Sections=FMath::Max(2,FMath::CeilToInt(Length/250.f));
        for(int32 K=0;K<Sections;++K)
        {
            const float T0=K/static_cast<float>(Sections),T1=(K+1)/static_cast<float>(Sections);
            FVector A=FMath::Lerp(B.Start,B.End,T0),C=FMath::Lerp(B.Start,B.End,T1);
            A.Z=BridgeHeight(B,T0); C.Z=BridgeHeight(B,T1);
            Deck.Quad(A-Side*B.Width*.5f,C-Side*B.Width*.5f,C+Side*B.Width*.5f,A+Side*B.Width*.5f);
            const FVector Center=(A+C)*.5; const FRotator Slope=(C-A).Rotation();
            if(UStaticMesh* Mesh=Batches[BridgeArt]->GetStaticMesh())
            {
                // Bridge palette meshes run along local Y, with their walkable face at local Z=0.
                // Align that face to the collision deck rather than centering the full stone bounds.
                const FBoxSphereBounds MeshBounds=Mesh->GetBounds();
                const FVector Native=MeshBounds.BoxExtent*2.f;
                const FVector Scale(B.Width/FMath::Max(1.,Native.X),(FVector::Distance(A,C)+4)/FMath::Max(1.,Native.Y),80.f/FMath::Max(1.,Native.Z));
                const FQuat ArtRotation=Slope.Quaternion()*FRotator(0,-90,0).Quaternion();
                const FVector LocalCenter(MeshBounds.Origin.X,MeshBounds.Origin.Y,0);
                Batches[BridgeArt]->AddInstance(FTransform(ArtRotation,Center-ArtRotation.RotateVector(LocalCenter*Scale),Scale));
            }
            for(float Sign:{-1.f,1.f})
            {
                Physical.Box(Center+Side*(Sign*(B.Width*.5f-12.f))+FVector(0,0,B.RailHeight),FVector(FVector::Distance(A,C)+5,16,18),Slope);
                if(K%2==0) { Physical.Box(A+Side*(Sign*(B.Width*.5f-12.f))+FVector(0,0,B.RailHeight*.5f),FVector(25,25,B.RailHeight)); }
            }
        }
        for(const FVector End:{B.Start,B.End}) for(float Sign:{-1.f,1.f})
        { Physical.Box(End+Side*Sign*(B.Width*.5f+55.f)-FVector(0,0,B.SupportDepth*.5f),FVector(95,95,B.SupportDepth+60)); }
    }
    // An actual opening in the highland overlooks the lower world; it is not painted onto
    // a continuous collision floor. A stone collar keeps the ordinary approach generous.
    const FVector2D Well=Definition->DescentWellCenter;
    const float CollarRadius=Definition->DescentWellRadius+650.f;
    for(int32 K=0;K<28;++K)
    {
        const float Angle=2.f*PI*(K+.5f)/28.f;
        const FVector2D P=Well+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*CollarRadius;
        float Height;
        if(LocalGround(P,Height,false))
        {
            Physical.Box(FVector(P,Height+55),FVector(440,90,110),FRotator(0,FMath::RadiansToDegrees(Angle)+90,0));
        }
    }
    UMaterialInterface* BridgeMaterial=Definition->Palette.PathMaterial.LoadSynchronous();
    Deck.Commit(BridgeCollision,BridgeMaterial,true,TriangleCount);
    BridgeCollision->SetMeshSectionVisible(0,false);
    Physical.Commit(BridgeCollision,BridgeMaterial,true,TriangleCount,1);
}
void AAscendJourneyTerrain::BuildScenery()
{
    using namespace JourneyTerrain;
    FRandomStream Random(Definition->Seed); const FBox2D Box=Bounds(Definition);
    struct FPlantExclusion { FVector2D Center; FVector2D HalfSize; };
    TArray<FPlantExclusion> Exclusions;
    // Keep low foliage out of the actual house footprint rather than removing a wide
    // circular lawn around every village. The native landmarks and authored props share it.
    const FVector2D CottageSites[]={FVector2D(12200,7800),FVector2D(14300,8500),FVector2D(17200,9300),FVector2D(18800,3500)};
    if(Definition->bGenerateArchitecture)
    {
        for(const FVector2D P:CottageSites) { Exclusions.Add({P,FVector2D(520,500)}); }
        Exclusions.Add({FVector2D(12900,10300),FVector2D(950,900)});
        Exclusions.Add({FVector2D(29500,11800),FVector2D(900,850)});
        Exclusions.Add({FVector2D(65000,7200),FVector2D(2200,1700)});
    }
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        if(!It->ActorHasTag(TEXT("TianqiongProps.v1")) || !It->GetStaticMeshComponent()->IsVisible()) { continue; }
        FVector Center,Extent; It->GetActorBounds(false,Center,Extent);
        const FBox LocalBox=FBox(Center-Extent,Center+Extent).TransformBy(GetActorTransform().Inverse());
        Exclusions.Add({FVector2D(LocalBox.GetCenter()),FVector2D(LocalBox.GetExtent())+FVector2D(35,35)});
    }
    FPlantSpatialIndex ExclusionIndex;
    // 650 cm is the largest Reserved margin (tree placement); grass still uses exactly 25 cm.
    for(int32 I=0;I<Exclusions.Num();++I)
    { ExclusionIndex.Add(Exclusions[I].Center,Exclusions[I].HalfSize+FVector2D(650,650),I); }
    const auto Reserved=[&](FVector2D P,float Margin)
    {
        if(const auto* Nearby=ExclusionIndex.Find(P)) for(const int32 I:*Nearby)
        {
            const auto& E=Exclusions[I];
            const FVector2D D=(P-E.Center).GetAbs();
            if(D.X<E.HalfSize.X+Margin && D.Y<E.HalfSize.Y+Margin) { return true; }
        }
        for(const auto& Landmark:Definition->MainPath)
        { if(FVector2D::DistSquared(P,FVector2D(Landmark))<FMath::Square(580.f+Margin)) { return true; } }
        for(const auto& Branch:Definition->Branches)
        { if(!Branch.Points.IsEmpty() && FVector2D::DistSquared(P,FVector2D(Branch.Points.Last()))<FMath::Square(220.f+Margin)) { return true; } }
        return false;
    };
    const auto RoadWidth=[&](FVector2D P)
    {
        float Nearest=MAX_flt,Width=Definition->MainPathWidth;
        const auto Visit=[&](const TArray<FVector>& Points,float CandidateWidth)
        {
            for(int32 I=1;I<Points.Num();++I)
            { float T; const float D=Segment(P,Points[I-1],Points[I],T); if(D<Nearest) { Nearest=D; Width=CandidateWidth; } }
        };
        Visit(Definition->MainPath,Definition->MainPathWidth);
        for(const auto& Trail:Definition->Branches) { Visit(Trail.Points,Trail.Width); }
        for(const auto& Bridge:Definition->Bridges)
        {
            float Alpha;
            const float Distance=Segment(P,Bridge.Start,Bridge.End,Alpha);
            const float Approach=1.f-FMath::SmoothStep(100.f,1800.f,Distance);
            Width=FMath::Lerp(Width,Bridge.Width,Approach);
        }
        return Width;
    };
    TArray<TPair<FVector2D,float>> PlantObstacles;
    const auto ScatterGroves=[&](EBatch Batch,int32 Budget,float MinRoadDistance,FVector Size)
    {
        if (!Batches[Batch]->GetStaticMesh()) { return; }
        int32 Added=0;
        FVector2D GroupCenter=FVector2D::ZeroVector;
        for(int32 Attempt=0;Attempt<Budget*40 && Added<Budget;++Attempt)
        {
            // Small irregular groves and outcrops leave meadow openings between them.
            if(Attempt%5==0)
            { GroupCenter=FVector2D(Random.FRandRange(Box.Min.X,Box.Max.X),Random.FRandRange(Box.Min.Y,Box.Max.Y)); }
            const FVector2D P=GroupCenter+FVector2D(Random.FRandRange(-1100,1100),Random.FRandRange(-1100,1100));
            float Height,Distance; RoadHeight(P,&Distance);
            if(Distance<MinRoadDistance || Reserved(P,Batch==Trees ? 650.f:180.f) || !LocalGround(P,Height,false)) { continue; }
            const float Scale=Random.FRandRange(.75f,1.2f);
            Sized(Batches[Batch],FVector(P,Height+Size.Z*Scale*.5f),Size*Scale,FRotator(0,Random.FRandRange(0,360),0)); ++Added;
            PlantObstacles.Add(TPair<FVector2D,float>(P,Batch==Trees ? 85.f:Size.X*Scale*.32f));
        }
    };
    ScatterGroves(Trees,Definition->TreeBudget,2200.f,FVector(740,850,900));
    ScatterGroves(Rocks,Definition->RockBudget,1050.f,FVector(360,340,280));
    FPlantSpatialIndex ObstacleIndex;
    for(int32 I=0;I<PlantObstacles.Num();++I)
    { ObstacleIndex.Add(PlantObstacles[I].Key,FVector2D(PlantObstacles[I].Value,PlantObstacles[I].Value),I); }

    // Full coverage keeps every plantable grid cell, regardless of distance to a trail.
    // Shuffle the whole candidate set before applying its budget: if capped, every eligible
    // cell has the same chance instead of starving distant hills or the end of the map.
    // Existing definitions can retain their near-road priority and meadow patch variation.
    TArray<UHierarchicalInstancedStaticMeshComponent*> MeadowGroups;
    for(const auto& Group:GrassGroups) { if(Group && Group->GetStaticMesh()) { MeadowGroups.Add(Group); } }
    if(!MeadowGroups.IsEmpty() && Definition->GrassBudget>0)
    {
        FRandomStream Meadow(Definition->Seed^0x4e3a91);
        const float Spacing=Definition->GrassSpacing;
        const bool bFullCoverage=Definition->bFullTerrainGrassCoverage;
        TArray<FVector2D> NearCells,FarCells;
        const int32 MinX=FMath::FloorToInt(Box.Min.X/Spacing),MaxX=FMath::CeilToInt(Box.Max.X/Spacing);
        const int32 MinY=FMath::FloorToInt(Box.Min.Y/Spacing),MaxY=FMath::CeilToInt(Box.Max.Y/Spacing);
        for(int32 X=MinX;X<=MaxX;++X) for(int32 Y=MinY;Y<=MaxY;++Y)
        {
            const float JitterMin=bFullCoverage ? .3f:.08f,JitterMax=bFullCoverage ? .7f:.92f;
            const FVector2D P((X+Meadow.FRandRange(JitterMin,JitterMax))*Spacing,(Y+Meadow.FRandRange(JitterMin,JitterMax))*Spacing);
            if(LandBoundaryDistance(P)<140.f) { continue; }
            float Distance; RoadHeight(P,&Distance);
            const float Width=RoadWidth(P);
            if(Distance<Width*.5f+35.f || Reserved(P,25.f)) { continue; }
            bool bObstructed=false;
            if(const auto* Nearby=ObstacleIndex.Find(P)) for(const int32 I:*Nearby)
            {
                const auto& Obstacle=PlantObstacles[I];
                if(FVector2D::DistSquared(P,Obstacle.Key)<FMath::Square(Obstacle.Value)) { bObstructed=true; break; }
            }
            if(bObstructed) { continue; }
            if(bFullCoverage) { NearCells.Add(P); continue; }
            // Broad variation reads as meadow patches without creating bald strips
            // beside the route. The ground material carries the same palette underneath.
            const bool bNear=Distance<Width*.5f+Definition->GrassCoverageWidth;
            const float Patch=.82f+.16f*FMath::Sin(P.X/1250.f)*FMath::Cos(P.Y/1700.f);
            if(Meadow.FRand()>Patch*(bNear ? 1.f:.62f)) { continue; }
            (bNear ? NearCells:FarCells).Add(P);
        }
        const auto Shuffle=[&](TArray<FVector2D>& Cells)
        { for(int32 I=Cells.Num()-1;I>0;--I) { Cells.Swap(I,Meadow.RandRange(0,I)); } };
        Shuffle(NearCells); Shuffle(FarCells);
        TArray<TArray<FTransform>> Instances; Instances.SetNum(MeadowGroups.Num());
        for(auto& GroupInstances:Instances) { GroupInstances.Reserve(FMath::Min(Definition->GrassBudget,NearCells.Num()+FarCells.Num())/MeadowGroups.Num()); }
        int32 InstanceCount=0;
        const auto Plant=[&](const TArray<FVector2D>& Cells)
        {
            for(const FVector2D P:Cells)
            {
                if(InstanceCount>=Definition->GrassBudget) { break; }
                float Height,Distance; if(!LocalGround(P,Height,false)) { continue; }
                RoadHeight(P,&Distance);
                const int32 GroupIndex=SharedVisualSource ? Meadow.RandRange(0,MeadowGroups.Num()-1):0;
                const FBoxSphereBounds Native=MeadowGroups[GroupIndex]->GetStaticMesh()->GetBounds();
                FVector Scale;
                if(SharedVisualSource)
                {
                    const bool bCore=Distance<RoadWidth(P)*.5f+SharedVisualSource->SafeCoreRadius;
                    const FVector2D Heights=bCore ? SharedVisualSource->GrassCoreHeight:SharedVisualSource->GrassRimHeight;
                    const float HeightScale=Meadow.FRandRange(Heights.X,Heights.Y)/FMath::Max(1.,Native.BoxExtent.Z*2.);
                    Scale=FVector(HeightScale*SharedVisualSource->GrassWidthScale,HeightScale*SharedVisualSource->GrassWidthScale,HeightScale);
                }
                else
                {
                    const float Fringe=FMath::SmoothStep(RoadWidth(P)*.5f+80.f,RoadWidth(P)*.5f+800.f,Distance);
                    const float Tall=Definition->GrassHeight*Meadow.FRandRange(.74f,1.16f)*FMath::Lerp(.72f,1.f,Fringe);
                    const float Broad=Meadow.FRandRange(210.f,280.f)/FMath::Max(1.,Native.BoxExtent.X*2.);
                    Scale=FVector(Broad,Broad,Tall/FMath::Max(1.,Native.BoxExtent.Z*2.));
                }
                const FQuat Rotation=FRotator(0,Meadow.FRandRange(0,360),0).Quaternion();
                const FVector Root(SharedVisualSource ? 0.:Native.Origin.X,SharedVisualSource ? 0.:Native.Origin.Y,Native.Origin.Z-Native.BoxExtent.Z);
                Instances[GroupIndex].Emplace(Rotation,FVector(P,Height-(SharedVisualSource ? 1.f:3.f))-Rotation.RotateVector(Root*Scale),Scale);
                ++InstanceCount;
            }
        };
        Plant(NearCells); Plant(FarCells);
        for(int32 Index=0;Index<MeadowGroups.Num();++Index)
        {
            auto* Group=MeadowGroups[Index];
            if(!SharedVisualSource) { Group->bAffectDistanceFieldLighting=false; Group->bAffectDynamicIndirectLighting=false; }
            Group->bAutoRebuildTreeOnInstanceChanges=false;
            Group->AddInstances(Instances[Index],false,false,false);
            Group->bAutoRebuildTreeOnInstanceChanges=true;
            Group->BuildTreeIfOutdated(false,true);
        }
    }
    const auto Landmark=[&](EBatch Batch,FVector2D P,FVector Size,float Yaw)
    {
        float Height; if(LocalGround(P,Height,false))
        { Sized(Batches[Batch],FVector(P,Height+(Batch==Platforms ? -Size.Z*.5f+2.f:Size.Z*.5f)),Size,FRotator(0,Yaw,0)); }
    };
    if(Definition->bGenerateArchitecture)
    {
        for(int32 K=0;K<UE_ARRAY_COUNT(CottageSites);++K)
        { Landmark(Houses,CottageSites[K],FVector(900,850,600),K<3 ? 180.f:0.f); }
        Landmark(Windmills,FVector2D(12900,10300),FVector(1700,1600,2200),120.f);
        Landmark(Windmills,FVector2D(29500,11800),FVector(1600,1500,2000),-30.f);
        Landmark(Ruins,FVector2D(65000,7200),FVector(4200,3200,2500),0.f);
    }
    if(!Definition->bUseBasinLandscape)
    {
        for(const FVector2D P:{FVector2D(0,0),FVector2D(49000,-2000),FVector2D(32000,6000),FVector2D(81000,0),FVector2D(99000,5000)})
        { Landmark(Platforms,P,FVector(1000,1000,35),0.f); }
    }
    for(int32 I=1;I<Definition->MainPath.Num();++I)
    {
        const FVector A=Definition->MainPath[I-1],B=Definition->MainPath[I],Side=FVector::CrossProduct(FVector::UpVector,(B-A).GetSafeNormal2D());
        const int32 LampsCount=FMath::Max(1,FMath::RoundToInt(FVector::Dist2D(A,B)/4000.f));
        for(int32 K=0;K<LampsCount;++K) { Landmark(Lamps,FVector2D(FMath::Lerp(A,B,(K+.5f)/LampsCount)+Side*(Definition->MainPathWidth*.65f)),FVector(100,100,360),0.f); }
    }
    // Basin scenery uses its own distant hills and existing sky. The old linear cloud
    // banks and rock silhouettes would intersect the newly continuous valley.
    if(Definition->bUseBasinLandscape) { return; }
    // Visual cloud banks have no collision; gaps remain genuine falls into the cloud sea.
    FMesh Sky;
    const float Sea=Definition->CloudSeaHeight;
    Sky.Quad(FVector(-35000,-50000,Sea),FVector(140000,-50000,Sea),FVector(140000,50000,Sea),FVector(-35000,50000,Sea));
    Sky.Commit(Atmosphere,Definition->Palette.CloudMaterial.LoadSynchronous(),false,TriangleCount);
    for(int32 K=0;K<48;++K)
    {
        const FVector P(Random.FRandRange(-15000,115000),Random.FRandRange(-28000,28000),Sea+Random.FRandRange(-600,900));
        Sized(Batches[Clouds],P,FVector(Random.FRandRange(6000,13000),Random.FRandRange(4000,8000),Random.FRandRange(1300,2500)),FRotator(0,Random.FRandRange(0,360),0));
    }
    // Far silhouettes frame the trail without blocking its combat corridor.
    for(int32 K=0;K<16;++K)
    { Sized(Batches[Rocks],FVector(K*7500.f, K%2 ? 22000.f:-24000.f,Sea-500),FVector(7000,6000,7000+Random.FRandRange(0,3500)),FRotator(0,K*31.f,0)); }
}
void AAscendJourneyTerrain::BuildTideEntry()
{
    using namespace JourneyTerrain;
    FMesh Land,Wall,Sea,Falls;
    constexpr int32 Segments=64;
    const FVector Center(0,0,0);
    for(int32 K=0;K<Segments;++K)
    {
        const float A=2.f*PI*K/Segments,B=2.f*PI*(K+1)/Segments;
        const FVector P(FMath::Cos(A)*4200,FMath::Sin(A)*3200,0),Q(FMath::Cos(B)*4200,FMath::Sin(B)*3200,0);
        Land.Triangle(Center,P,Q);
        Wall.Quad(P,P-FVector(0,0,1700),Q-FVector(0,0,1700),Q);
    }
    Land.Commit(Ground,Definition->Palette.GroundMaterial.LoadSynchronous(),true,TriangleCount);
    Wall.Commit(Cliffs,Definition->Palette.CliffMaterial.LoadSynchronous(),true,TriangleCount);
    Sea.Quad(FVector(-70000,-70000,-650),FVector(85000,-70000,-650),FVector(85000,70000,-650),FVector(-70000,70000,-650));
    Sea.Commit(Water,Definition->Palette.WaterMaterial.LoadSynchronous(),false,TriangleCount);
    for(int32 K=0;K<5;++K)
    {
        const FVector P(7500+K*1800.f,500+K*2200.f,-1800);
        Sized(Batches[Rocks],P,FVector(6000,6000,10000),FRotator(0,K*70.f,0));
        const FVector Top=P+FVector(-3100,0,6500),Bottom=Top-FVector(0,0,7600);
        // The waterfall shader masks its edges/end in 0..1 UV space, not terrain XY space.
        Falls.Quad(Top-FVector(0,380,0),Bottom-FVector(0,520,0),Bottom+FVector(0,520,0),Top+FVector(0,380,0),true);
    }
    Falls.Commit(Atmosphere,Definition->Palette.WaterfallMaterial.LoadSynchronous(),false,TriangleCount);
    Sized(Batches[Platforms],FVector(0,0,-16),FVector(1100,1100,36));
    Sized(Batches[Lamps],FVector(900,800,180),FVector(100,100,360));
}
