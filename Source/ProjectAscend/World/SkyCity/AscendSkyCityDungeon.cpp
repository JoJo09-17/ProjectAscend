#include "World/SkyCity/AscendSkyCityDungeon.h"

#include "World/SkyCity/AscendSkyCityHUD.h"
#include "World/SkyCity/AscendSkyCityPortal.h"
#include "World/SkyCity/AscendSkyCityComposition.h"
#include "Roguelike/AscendRoguelikeRunComponent.h"
#include "AbilitySystemComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/RuntimeVirtualTextureComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "VT/RuntimeVirtualTexture.h"
#include "Misc/PackageName.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "ProceduralMeshComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "Engine/GameInstance.h"

namespace SkyCityBlockout
{
	FVector Point(const FVector2D& P, float Z=0.f) { return FVector(P.X,P.Y,Z); }
	float SegmentDistance(const FVector2D& P,const FVector2D& A,const FVector2D& B)
	{
		const FVector2D AB=B-A;
		const double T=FMath::Clamp(FVector2D::DotProduct(P-A,AB)/FMath::Max(AB.SizeSquared(),1.),0.,1.);
		return static_cast<float>((P-(A+AB*T)).Size());
	}
	void AddTriangle(TArray<FVector>& V,TArray<int32>& I,FVector A,FVector B,FVector C,bool bUp=false)
	{
		if (bUp && FVector::CrossProduct(B-A,C-A).Z<0) { Swap(B,C); }
		const int32 N=V.Num(); V.Append({A,B,C}); I.Append({N,N+1,N+2});
	}
	void AddQuad(TArray<FVector>& V,TArray<int32>& I,const FVector& A,const FVector& B,const FVector& C,const FVector& D,bool bUp=false)
	{
		AddTriangle(V,I,A,B,C,bUp); AddTriangle(V,I,A,C,D,bUp);
	}
}

AAscendSkyCityDungeon::AAscendSkyCityDungeon()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = .1f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RoguelikeRun = CreateDefaultSubobject<UAscendRoguelikeRunComponent>(TEXT("RoguelikeRun"));
}

float AAscendSkyCityDungeon::EffectiveRoomSize() const { return FMath::Max(Config ? Config->RoomSize : 2800.f, 2800.f); }
void AAscendSkyCityDungeon::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) { return; }
	if (!Config) { UE_LOG(LogTemp, Error, TEXT("[SkyCity] Dungeon requires a Sky City config data asset.")); return; }
	ReturnMap = Config->MainCityMap;
	int32 RequestedSeed = SeedOverride;
	if (const AGameModeBase* Mode = GetWorld()->GetAuthGameMode())
	{
		const FString Origin = UGameplayStatics::ParseOption(Mode->OptionsString, TEXT("ReturnMap"));
		if (!Origin.IsEmpty() && Origin != Config->SkyCityMap.ToString() && FPackageName::DoesPackageExist(Origin)) { ReturnMap = FName(*Origin); }
		const FString SeedOption = UGameplayStatics::ParseOption(Mode->OptionsString, TEXT("RunSeed"));
		if (!SeedOption.IsEmpty() && FCString::Atoi(*SeedOption) > 0) { RequestedSeed = FCString::Atoi(*SeedOption); }
	}
	if(AAscendJourneyDirector::IsJourneyDungeon(this))
		if(auto* Journey=GetWorld()->GetGameInstance()->GetSubsystem<UAscendJourneySubsystem>())
			{ ReturnMap=FName(*Journey->GetDungeonContext().WorldMap.ToSoftObjectPath().GetLongPackageName()); }
	StartNewRun(RequestedSeed);
}

void AAscendSkyCityDungeon::EndPlay(const EEndPlayReason::Type Reason)
{
	if (RunHUD) { RunHUD->RemoveFromParent(); RunHUD = nullptr; }
	ClearSceneElementResources();
	Super::EndPlay(Reason);
}

void AAscendSkyCityDungeon::ClearGeneratedContent()
{
	if (RoguelikeRun) { RoguelikeRun->ResetRun(); }
	ClearSceneElementResources();
	for(TActorIterator<AActor> It(GetWorld());It;++It) { if(It->GetOwner()==this && It->ActorHasTag(TEXT("SkyCityGardenWater"))) { It->Destroy(); } }
	GardenWaterActors.Reset();
	for (AAscendEnemyCharacter* Enemy : EncounterEnemies) { if (IsValid(Enemy)) { Enemy->Destroy(); } }
	EncounterEnemies.Reset();
	if (IsValid(ActiveSpawner)) { ActiveSpawner->Destroy(); }
	ActiveSpawner = nullptr;
	for (AAscendSkyCityPortal* Portal : ReturnPortals) { if (IsValid(Portal)) { Portal->Destroy(); } }
	ReturnPortals.Reset();
	for (AAscendSkyCityPortal* Portal : IslandPortals) { if (IsValid(Portal)) { Portal->Destroy(); } }
	IslandPortals.Reset(); NextPortalUseAt=0;
	// PIE duplicates actor-owned preview components even when the tracking array is transient.
	// Collect tagged copies as well, so no preview collision or foliage survives the runtime rebuild.
	TArray<UActorComponent*> ComponentsToRemove;
	GetComponents(ComponentsToRemove);
	for (UActorComponent* Component : ComponentsToRemove)
	{
		if (IsValid(Component) && (GeneratedComponents.Contains(Component) || Component->ComponentHasTag(TEXT("SkyCityGenerated"))))
		{ RemoveInstanceComponent(Component); Component->DestroyComponent(); }
	}
	GeneratedComponents.Reset(); ParticleSurfaces.Reset(); Rooms.Reset();
	CurrentRoomId = INDEX_NONE; LockedRoomId = INDEX_NONE;
	bRuntimeReady = false; bRunComplete = false; bTravelRequested = false;
	DeathReturnAt = 0.f; TrackedPawn.Reset();
}

void AAscendSkyCityDungeon::BuildPreview()
{
	if (!Config || !GetWorld() || GetWorld()->IsGameWorld()) { return; }
	ClearGeneratedContent();
	RunSeed = SeedOverride == 0 ? 20260922 : SeedOverride;
	Rooms = FAscendSkyCityLayout::Generate(*Config, RunSeed);
	BuildGeometry();
}

void AAscendSkyCityDungeon::StartNewRun(int32 Seed)
{
	if (!Config || !GetWorld() || !GetWorld()->IsGameWorld() || !HasAuthority()) { return; }
	ClearGeneratedContent();
	RunSeed = Seed;
	if (RunSeed == 0) { RunSeed = static_cast<int32>(GetTypeHash(FGuid::NewGuid()) & 0x7fffffff); if (RunSeed == 0) { RunSeed = 1; } }
	Rooms = FAscendSkyCityLayout::Generate(*Config, RunSeed);
	FString Error;
	if (!ValidateLayout(Error)) { UE_LOG(LogTemp, Error, TEXT("[SkyCity] Generation failed: %s"), *Error); EncounterMessage = Error; return; }
	BuildGeometry();
	CreateIslandPortals();
	CreateSceneElementResources();
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FBox RequiredBounds(ForceInit);
		const FVector Margin(700.f,700.f,1300.f);
		for (const FAscendSkyRoom& Room : Rooms)
		{
			for (const FVector2D& P : Room.Footprint)
			{
				const FVector Point=GetRoomWorldLocation(Room.Id)+SkyCityBlockout::Point(P);
				RequiredBounds+=Point-Margin; RequiredBounds+=Point+Margin;
			}
		}
		for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
		{
			// Fit the authored brush to this seed; long branches can exceed a fixed map-side nav box.
			const FVector OldExtent=It->GetComponentsBoundingBox(true).GetExtent();
			if (OldExtent.GetMin()>1.)
			{
				It->GetRootComponent()->SetMobility(EComponentMobility::Movable);
				It->SetActorScale3D(It->GetActorScale3D()*RequiredBounds.GetExtent()/OldExtent);
				It->SetActorLocation(It->GetActorLocation()+RequiredBounds.GetCenter()-It->GetComponentsBoundingBox(true).GetCenter());
			}
			Navigation->OnNavigationBoundsUpdated(*It);
			break;
		}
	}
	Rooms[0].State = EAscendSkyRoomState::Cleared;
	CurrentRoomId = 0;
	DiscoverRoom(0);
	SafePlayerLocation = GetRoomClearingLocation(0) + FVector(0,0,150);
	CreateReturnPortal(0, false);
	bRuntimeReady = true;
	EncounterMessage = TEXT("选择传送门探索本层；找到升层门可提前上行。");
	UE_LOG(LogTemp, Display, TEXT("[SkyCity] Started seed %d with %d connected rooms."), RunSeed, Rooms.Num());
}

UInstancedStaticMeshComponent* AAscendSkyCityDungeon::CreateMeshGroup(UStaticMesh* Mesh, bool bCollision, bool bCull)
{
	if (!Mesh) { return nullptr; }
	auto* Group = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
	Group->ComponentTags.Add(TEXT("SkyCityGenerated"));
	Group->SetupAttachment(RootComponent);
	Group->SetStaticMesh(Mesh);
	Group->SetMobility(EComponentMobility::Movable);
	Group->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	Group->SetCanEverAffectNavigation(bCollision);
	Group->SetGenerateOverlapEvents(false);
	if (bCull) { Group->SetCullDistances(15000, 23000); }
	AddInstanceComponent(Group); Group->RegisterComponent(); GeneratedComponents.Add(Group);
	return Group;
}

void AAscendSkyCityDungeon::AddMesh(UInstancedStaticMeshComponent* Group, const FVector& Location, const FVector& Scale, float Yaw)
{
	if (Group) { Group->AddInstance(FTransform(FRotator(0,Yaw,0), Location, Scale), true); }
}

void AAscendSkyCityDungeon::AddPerimeterCollision(const FVector& Center, const FVector& Extent, float Yaw)
{
	auto* Box = NewObject<UBoxComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
	Box->ComponentTags.Add(TEXT("SkyCityGenerated"));
	Box->SetupAttachment(RootComponent); Box->SetBoxExtent(Extent);
	Box->SetCollisionProfileName(TEXT("BlockAll")); Box->SetGenerateOverlapEvents(false);
	// The exact floor boundary supplies nav edges; protection prevents vaulting into the void.
	Box->SetCanEverAffectNavigation(false); Box->SetHiddenInGame(true);
	AddInstanceComponent(Box); Box->RegisterComponent(); Box->SetWorldLocationAndRotation(Center, FRotator(0,Yaw,0)); GeneratedComponents.Add(Box);
}

void AAscendSkyCityDungeon::BuildGeometry() { if(Config->bUseLandscapeComposition) { BuildComposedGeometry(); } else { BuildBlockoutGeometry(); } }

TArray<URuntimeVirtualTexture*> AAscendSkyCityDungeon::CreateMeadowVirtualTextures()
{
	int32 FloorCount=0;
	for (const auto& Room : Rooms) { FloorCount=FMath::Max(FloorCount,Room.FloorIndex+1); }
	TArray<URuntimeVirtualTexture*> Textures;
	Textures.Init(nullptr,FloorCount);
	auto* Template=Config->MeadowVirtualTexture.LoadSynchronous();
	if (!Template) { return Textures; }
	for (int32 Floor=0;Floor<FloorCount;++Floor)
	{
		FBox Bounds(ForceInit);
		for (const auto& Room : Rooms)
		{
			if (Room.FloorIndex!=Floor) { continue; }
			for (const FVector2D& P : Room.Footprint)
			{ Bounds+=GetRoomWorldLocation(Room.Id)+SkyCityBlockout::Point(P); }
		}
		if (!Bounds.IsValid) { continue; }
		Bounds=Bounds.ExpandBy(FVector(256,256,Config->bUseLandscapeComposition ? 700 : 100));
		// Each generation owns separate resources, including editor and PIE worlds.
		// Reusing one authored RVT for several volumes would make the last volume win.
		auto* Texture=DuplicateObject<URuntimeVirtualTexture>(Template,this);
		Texture->SetFlags(RF_Transient | RF_DuplicateTransient);
		Textures[Floor]=Texture;
		auto* Volume=NewObject<URuntimeVirtualTextureComponent>(this,NAME_None,RF_Transient | RF_DuplicateTransient);
		Volume->ComponentTags.Append({TEXT("SkyCityGenerated"),TEXT("SkyCityMeadowRVT"),FName(*FString::Printf(TEXT("SkyCityFloor%d"),Floor))});
		Volume->SetupAttachment(RootComponent);
		// RVT local bounds are [0,1], not a centered unit cube.
		Volume->SetWorldTransform(FTransform(FQuat::Identity,Bounds.Min,Bounds.GetSize()));
		Volume->SetVirtualTexture(Texture);
		AddInstanceComponent(Volume); Volume->RegisterComponent(); GeneratedComponents.Add(Volume);
	}
	return Textures;
}

void AAscendSkyCityDungeon::CreateMeadowVirtualTextureWriter(const TArray<FVector>& Vertices,const TArray<int32>& Indices,UMaterialInterface* Material,URuntimeVirtualTexture* VirtualTexture,int32 FloorIndex,const FAscendSkyRoom* SurfaceRoom)
{
	if (!VirtualTexture || !Material || Vertices.IsEmpty() || Indices.IsEmpty()) { return; }
	// ProceduralMeshComponent only submits dynamic batches, which RVT does not collect.
	// A tiny static render proxy writes the identical top surface and MID into RVT only.
	// The original procedural surface continues to own visible rendering and collision.
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description); Attributes.Register();
	Attributes.GetVertexInstanceUVs().SetNumChannels(1);
	const FPolygonGroupID PolygonGroup=Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[PolygonGroup]=TEXT("Meadow");
	for (int32 I=0;I<Indices.Num();I+=3)
	{
		TArray<FVertexInstanceID,TInlineAllocator<3>> Corners;
		for (int32 J : {0,2,1})
		{
			const FVector& P=Vertices[Indices[I+J]];
			const FVertexID Vertex=Description.CreateVertex();
			Attributes.GetVertexPositions()[Vertex]=FVector3f(P);
			const FVertexInstanceID Corner=Description.CreateVertexInstance(Vertex);
			Attributes.GetVertexInstanceNormals()[Corner]=SurfaceRoom ? FVector3f(FAscendSkyCityComposition::Normal(*SurfaceRoom,FVector2D(P.X,P.Y)-SurfaceRoom->PlanarCenter)) : FVector3f(0,0,1);
			Attributes.GetVertexInstanceTangents()[Corner]=FVector3f(1,0,0);
			Attributes.GetVertexInstanceBinormalSigns()[Corner]=1.f;
			Attributes.GetVertexInstanceColors()[Corner]=FVector4f(1,1,1,1);
			Attributes.GetVertexInstanceUVs().Set(Corner,0,FVector2f(P.X/100.,P.Y/100.));
			Corners.Add(Corner);
		}
		Description.CreateTriangle(PolygonGroup,Corners);
	}
	auto* Asset=NewObject<UStaticMesh>(this,NAME_None,RF_Transient | RF_DuplicateTransient);
	Asset->GetStaticMaterials().Add(FStaticMaterial(Material,TEXT("Meadow")));
	Asset->GetStaticMaterials()[0].UVChannelData=FMeshUVChannelInfo(100.f);
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bFastBuild=true; Params.bBuildSimpleCollision=false; Params.bCommitMeshDescription=false; Params.bMarkPackageDirty=false;
	if (!Asset->BuildFromMeshDescriptions({&Description},Params))
	{ UE_LOG(LogTemp,Error,TEXT("[SkyCity] Failed to build meadow RVT writer.")); return; }
	Asset->GetBodySetup()->CollisionTraceFlag=CTF_UseSimpleAsComplex;
	Asset->GetBodySetup()->bNeverNeedsCookedCollisionData=true;
	auto* Writer=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient | RF_DuplicateTransient);
	Writer->ComponentTags.Append({TEXT("SkyCityGenerated"),TEXT("SkyCityMeadowRVTWriter"),FName(*FString::Printf(TEXT("SkyCityFloor%d"),FloorIndex))});
	Writer->SetupAttachment(RootComponent); Writer->SetMobility(EComponentMobility::Movable);
	Writer->SetCollisionProfileName(TEXT("NoCollision")); Writer->SetCanEverAffectNavigation(false);
	Writer->SetGenerateOverlapEvents(false);
	Writer->SetStaticMesh(Asset); Writer->SetMaterial(0,Material);
	Writer->RuntimeVirtualTextures.Add(VirtualTexture);
	Writer->VirtualTextureRenderPassType=ERuntimeVirtualTextureMainPassType::Never;
	Writer->SetCastShadow(false); Writer->SetRenderInDepthPass(false);
	Writer->SetVisibleInRayTracing(false); Writer->SetAffectDistanceFieldLighting(false);
	AddInstanceComponent(Writer); Writer->RegisterComponent(); GeneratedComponents.Add(Writer);
}

void AAscendSkyCityDungeon::CreateCollisionMesh(const TArray<FVector>& Vertices,const TArray<int32>& Indices,UMaterialInterface* Material,bool bCollision,const FAscendSkyRoom* SurfaceRoom,const TArray<FVector2D>* AuthoredUVs)
{
	if (Vertices.IsEmpty() || Indices.IsEmpty()) { return; }
	if (bCollision && SurfaceRoom)
	{
		FAscendSkyParticleSurface Surface;
		if (FAscendSkyCityParticleSurfaceBuilder::Build(this, Vertices, Indices, *SurfaceRoom, GetActorLocation(), Surface))
		{
			ParticleSurfaces.RemoveAll([SurfaceRoom](const FAscendSkyParticleSurface& Existing) { return Existing.RoomId == SurfaceRoom->Id; });
			ParticleSurfaces.Add(MoveTemp(Surface));
		}
		else { UE_LOG(LogTemp, Warning, TEXT("[SkyCity] Could not build particle surface for room %d."), SurfaceRoom->Id); }
	}
	auto* Mesh=NewObject<UProceduralMeshComponent>(this,NAME_None,RF_Transient | RF_DuplicateTransient);
	Mesh->ComponentTags.Add(TEXT("SkyCityGenerated"));
	Mesh->SetupAttachment(RootComponent); Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->bUseComplexAsSimpleCollision=true; Mesh->bUseAsyncCooking=false;
	Mesh->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision")); Mesh->SetGenerateOverlapEvents(false); Mesh->SetCanEverAffectNavigation(bCollision);
	TArray<FVector> Normals; TArray<FVector2D> UVs; TArray<FLinearColor> Colors; TArray<FProcMeshTangent> Tangents;
	Normals.SetNumZeroed(Vertices.Num()); UVs.SetNumUninitialized(Vertices.Num());
	Colors.Init(FLinearColor::White,Vertices.Num()); Tangents.Init(FProcMeshTangent(1,0,0),Vertices.Num());
	for (int32 I=0;I<Indices.Num();I+=3)
	{
		const FVector N=FVector::CrossProduct(Vertices[Indices[I+1]]-Vertices[Indices[I]],Vertices[Indices[I+2]]-Vertices[Indices[I]]).GetSafeNormal();
		const FVector T=(Vertices[Indices[I+1]]-Vertices[Indices[I]]).GetSafeNormal();
		for (int32 J=0;J<3;++J)
		{
			const int32 V=Indices[I+J]; const FVector& P=Vertices[V];
			Normals[V]=SurfaceRoom ? FAscendSkyCityComposition::Normal(*SurfaceRoom,FVector2D(P.X,P.Y)-SurfaceRoom->PlanarCenter) : N;
			Tangents[V]=FProcMeshTangent(SurfaceRoom ? FVector(1,0,-Normals[V].X/FMath::Max(.01,Normals[V].Z)).GetSafeNormal() : T,false);
			UVs[V]=FMath::Abs(N.Z)>.5 ? FVector2D(P.X,P.Y)/100. : FVector2D(FMath::Abs(N.X)>.5 ? P.Y : P.X,P.Z)/100.;
		}
	}
	if(AuthoredUVs && AuthoredUVs->Num()==Vertices.Num()) { UVs=*AuthoredUVs; }
	// Builders use mathematical outward cross products for normals. UE procedural mesh front
	// faces use the opposite winding (see GenerateBoxMesh), so reverse render/collision indices
	// without changing those outward normals or their tangent frames.
	TArray<int32> ClockwiseIndices=Indices;
	for (int32 I=0;I<ClockwiseIndices.Num();I+=3) { Swap(ClockwiseIndices[I+1],ClockwiseIndices[I+2]); }
	Mesh->CreateMeshSection_LinearColor(0,Vertices,ClockwiseIndices,Normals,UVs,Colors,Tangents,bCollision);
	if (Material) { Mesh->SetMaterial(0,Material); }
	// Register only after geometry, cooked collision and material exist, avoiding an empty nav entry.
	AddInstanceComponent(Mesh); Mesh->RegisterComponent(); GeneratedComponents.Add(Mesh);
}

const FAscendSkyParticleSurface* AAscendSkyCityDungeon::GetParticleSurface(int32 RoomId) const
{
	return ParticleSurfaces.FindByPredicate([RoomId](const FAscendSkyParticleSurface& Surface) { return Surface.RoomId == RoomId; });
}

void AAscendSkyCityDungeon::BuildBlockoutGeometry()
{
    using namespace SkyCityBlockout;
    UMaterialInterface* Ground=Config->GroundMaterial.LoadSynchronous();
    if (!Ground) { Ground=Config->BlockoutMaterial.LoadSynchronous(); }
    UMaterialInterface* Cliff=Config->CliffMaterial.LoadSynchronous();
    UMaterialInterface* PathMaterial=Config->PathMaterial.LoadSynchronous();
    float IntegratedPaths=0.f;
    const bool bIntegratedPaths=Ground && Ground->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SkyIslandIntegratedPaths")),IntegratedPaths) && IntegratedPaths>.5f;
    const TArray<URuntimeVirtualTexture*> FloorTextures=CreateMeadowVirtualTextures();
    TArray<TArray<UInstancedStaticMeshComponent*>> FloorGrass,FloorGroundCover;
    FloorGrass.SetNum(FloorTextures.Num());
    FloorGroundCover.SetNum(FloorTextures.Num());
    TArray<UInstancedStaticMeshComponent*> Trees;
    TArray<UInstancedStaticMeshComponent*> Rocks,Shrubs,Ruins,Deadwood;
    auto SceneryGroups=[&](const TArray<TSoftObjectPtr<UStaticMesh>>& Assets,TArray<UInstancedStaticMeshComponent*>& Groups,const FName Tag)
    {
        for (const auto& Asset : Assets)
        {
            if (auto* Group=CreateMeshGroup(Asset.LoadSynchronous(),false))
            { Group->ComponentTags.Add(Tag); Group->SetCullDistances(18000,28000); Groups.Add(Group); }
        }
    };
    TArray<UInstancedStaticMeshComponent*> PaletteGroups;
    PaletteGroups.SetNumZeroed(Config->RockPalette.Num());
    bool bHasRockPalette=false;
    for (int32 I=0;I<Config->RockPalette.Num();++I)
    {
        const auto& Entry=Config->RockPalette[I];
        if (Entry.Weight<=0) { continue; }
        if (auto* Group=CreateMeshGroup(Entry.Mesh.LoadSynchronous(),false))
        {
            Group->ComponentTags.Append({TEXT("SkyCityRocks"),Entry.SelectionId});
            Group->SetCullDistances(18000,28000);
            PaletteGroups[I]=Group; bHasRockPalette=true;
        }
    }
    if (!bHasRockPalette) { SceneryGroups(Config->RockMeshes,Rocks,TEXT("SkyCityRocks")); }
    SceneryGroups(Config->ShrubMeshes,Shrubs,TEXT("SkyCityShrubs"));
    SceneryGroups(Config->RuinMeshes,Ruins,TEXT("SkyCityRuins"));
    SceneryGroups(Config->DeadwoodMeshes,Deadwood,TEXT("SkyCityDeadwood"));
    for (int32 Floor=0;Floor<FloorGrass.Num();++Floor)
    {
    auto PlantGroups=[&](const TArray<TSoftObjectPtr<UStaticMesh>>& Assets,TArray<UInstancedStaticMeshComponent*>& Groups,FName Tag)
    {
    for (const auto& Asset : Assets)
    {
        if (auto* Group=CreateMeshGroup(Asset.LoadSynchronous(),false,true))
        {
            Group->ComponentTags.Add(Tag); Group->SetCullDistances(6000,8500);
            if (Tag==TEXT("SkyCityGrass")) { Group->ComponentTags.AddUnique(TEXT("AscendCombustible")); }
            Group->SetCastShadow(Config->bGrassCastShadows);
            Group->bAffectDistanceFieldLighting=Config->bGrassCastShadows;
            Group->ComponentTags.Add(FName(*FString::Printf(TEXT("SkyCityFloor%d"),Floor)));
            for (int32 Slot=0;Slot<Group->GetNumMaterials();++Slot)
            {
                if (auto* Original=Group->GetMaterial(Slot))
                {
                    if (const auto* Override=Config->GrassMaterialOverrides.Find(Original->GetFName()))
                    { if (auto* Material=Override->LoadSynchronous()) { Group->SetMaterial(Slot,Material); } }
                    auto* Instance=Group->CreateDynamicMaterialInstance(Slot);
                    Instance->SetScalarParameterValue(TEXT("SkyIslandRVTEnabled"),FloorTextures[Floor] ? 1.f : 0.f);
                    if (FloorTextures[Floor]) { Instance->SetRuntimeVirtualTextureParameterValue(TEXT("SkyIslandGroundRVT"),FloorTextures[Floor]); }
                }
            }
            Groups.Add(Group);
        }
    }
    };
    PlantGroups(Config->GrassMeshes,FloorGrass[Floor],TEXT("SkyCityGrass"));
    PlantGroups(Config->GroundCoverMeshes,FloorGroundCover[Floor],TEXT("SkyCityGroundCover"));
    }
    for (const auto& Asset : Config->TreeMeshes)
    {
        if (auto* Group=CreateMeshGroup(Asset.LoadSynchronous(),false))
        { Group->ComponentTags.Add(TEXT("SkyCityTrees")); Group->SetCullDistances(18000,26000); Trees.Add(Group); }
    }
    for (const auto& Room : Rooms)
    {
        const auto Style=FAscendSkyCityLayout::GetStyle(*Config,Room);
        const auto& Grass=FloorGrass[Room.FloorIndex];
        const FVector2D C=Room.PlanarCenter; const float Z=Room.Elevation;
        TArray<FVector> Top,CliffVertices; TArray<int32> TopIndices,CliffIndices;
        const float Depth=FMath::Clamp(Config->IslandDepth*Style.DepthScale,600.f,1800.f);
        auto CliffRing=[&](const FVector2D& P,int32 Ring,int32 Index)
        {
            const float Wave=FMath::Sin(Index*1.7f+Room.EncounterSeed%29);
            if (Ring==0) { return Point(C+P*.98,Z-Depth*.10f); }
            if (Ring==1) { return Point(C+P*(1.015+Wave*.018),Z-Depth*(.24f+Wave*.025f)); }
            return Point(C+P*(.63+Wave*.05)+FVector2D(70,-45),Z-Depth*(.70f+Wave*.025f));
        };
        for (int32 I=0;I<Room.Footprint.Num();++I)
        {
            const FVector2D A=Room.Footprint[I],B=Room.Footprint[(I+1)%Room.Footprint.Num()];
            AddTriangle(Top,TopIndices,Point(C,Z),Point(C+A,Z),Point(C+B,Z),true);
            FVector LowU=Point(C+A,Z),LowV=Point(C+B,Z);
            for (int32 Ring=0;Ring<3;++Ring)
            {
                const FVector NextU=CliffRing(A,Ring,I),NextV=CliffRing(B,Ring,(I+1)%Room.Footprint.Num());
                AddQuad(CliffVertices,CliffIndices,LowU,LowV,NextV,NextU); LowU=NextU; LowV=NextV;
            }
            AddTriangle(CliffVertices,CliffIndices,LowU,LowV,Point(C+FVector2D(120,-100),Z-Depth));
            // Closed island edge; there are no bridge gaps or collision floors between islands.
            const FVector2D Edge=B-A,Middle=C+(A+B)*.5+FVector2D(Edge.Y,-Edge.X).GetSafeNormal()*30.;
            AddPerimeterCollision(GetActorLocation()+Point(Middle,Z+650),FVector(Edge.Size()*.5,30,650),FMath::RadiansToDegrees(FMath::Atan2(Edge.Y,Edge.X)));
        }
        const double HalfPath=FMath::Clamp(Config->PathWidth,100.f,350.f)*.5;
        // One opaque grass/earth surface. Per-island analytic paths do not need additional
        // ground triangles or a raised overlay, and stay aligned with the portal slots.
        auto ConfigureTerrain=[&](UMaterialInterface* Material)
        {
            if (!Material) { return Material; }
            auto* Instance=UMaterialInstanceDynamic::Create(Material,this);
            const FVector Origin=GetActorLocation()+Point(C,Z);
            Instance->SetVectorParameterValue(TEXT("IslandOrigin"),FLinearColor(Origin.X,Origin.Y,Origin.Z,1));
            Instance->SetScalarParameterValue(TEXT("PathHalfWidth"),HalfPath);
            Instance->SetScalarParameterValue(TEXT("PathBlendWidth"),FMath::Clamp(Config->PathBlendWidth,10.f,200.f));
            // The layout supports at most eight portal slots (eight islands per floor).
            for (int32 Slot=0;Slot<8;++Slot)
            {
                const FVector2D Gate=Room.GatePoints.IsValidIndex(Slot) ? Room.GatePoints[Slot]-C : FVector2D::ZeroVector;
                Instance->SetVectorParameterValue(FName(*FString::Printf(TEXT("PathGate%d"),Slot)),FLinearColor(Gate.X,Gate.Y,Room.GatePoints.IsValidIndex(Slot) ? 1.f : 0.f,0));
            }
            Instance->SetScalarParameterValue(TEXT("ReturnPad"),(Room.Kind==EAscendSkyRoomKind::Start || Room.Kind==EAscendSkyRoomKind::Boss) ? 1.f : 0.f);
            return static_cast<UMaterialInterface*>(Instance);
        };
        UMaterialInterface* IslandGround=bIntegratedPaths ? ConfigureTerrain(Ground) : Ground;
        CreateCollisionMesh(Top,TopIndices,IslandGround);
        CreateMeadowVirtualTextureWriter(Top,TopIndices,IslandGround,FloorTextures[Room.FloorIndex],Room.FloorIndex);
        CreateCollisionMesh(CliffVertices,CliffIndices,bIntegratedPaths ? ConfigureTerrain(Cliff ? Cliff : Ground) : (Cliff ? Cliff : Ground),false);
        // Keep the legacy overlay available for simple blockout materials.
        if (!bIntegratedPaths && PathMaterial)
        {
        TArray<FVector> Paths; TArray<int32> PathIndices;
        for (int32 I=0;I<24;++I)
        {
            const double A=I*2.*PI/24.,B=(I+1)*2.*PI/24.;
            AddTriangle(Paths,PathIndices,Point(C,Z+1.5),Point(C+FVector2D(FMath::Cos(A),FMath::Sin(A))*300.,Z+1.5),Point(C+FVector2D(FMath::Cos(B),FMath::Sin(B))*300.,Z+1.5),true);
        }
        for (const auto& Gate : Room.GatePoints)
        {
            const FVector2D Direction=(Gate-C).GetSafeNormal(),Side(-Direction.Y,Direction.X);
            AddQuad(Paths,PathIndices,Point(C+Side*HalfPath,Z+2),Point(C-Side*HalfPath,Z+2),Point(Gate+Direction*140.-Side*HalfPath,Z+2),Point(Gate+Direction*140.+Side*HalfPath,Z+2),true);
        }
        CreateCollisionMesh(Paths,PathIndices,PathMaterial,false);
        }
        FRandomStream Random(Room.EncounterSeed^0x531ea);
        double Radius=0; for (const auto& V : Room.Footprint) { Radius=FMath::Max(Radius,V.Size()); }
        auto OnPath=[&](const FVector2D& P,float Margin)
        {
            if (P.Size()<300.+Margin) { return true; }
            for (const auto& Gate : Room.GatePoints)
            { if (SegmentDistance(P,FVector2D::ZeroVector,Gate-C)<HalfPath+Margin || (P-(Gate-C)).Size()<260.+Margin) { return true; } }
            // Reserve the start/finish return portal too.
            return (Room.Kind==EAscendSkyRoomKind::Start || Room.Kind==EAscendSkyRoomKind::Boss) && (P-FVector2D(-400,-450)).Size()<380.+Margin;
        };
        TArray<FVector2D> Trunks;
        TArray<TPair<FVector2D,float>> Obstacles;
        const double GroveAngle=FMath::DegreesToRadians(Room.SilhouetteAngle+35.);
        const FVector2D GroveDirection(FMath::Cos(GroveAngle),FMath::Sin(GroveAngle));
        const int32 TreeTarget=FMath::Clamp(FMath::RoundToInt(Style.TreeCount*Config->TreesPerIsland/4.f),0,32);
        for (int32 Attempt=0,Count=0; !Trees.IsEmpty() && Count<TreeTarget && Attempt<1600; ++Attempt)
        {
            const float A=Random.FRand()*2.f*PI; const double R=Random.FRandRange(Room.SafeCoreRadius+120.f,Radius);
            const FVector2D P(FMath::Cos(A)*R,FMath::Sin(A)*R);
            if (!FAscendSkyCityLayout::ContainsPoint(Room,P,160) || OnPath(P,280)) { continue; }
            // Each grammar gathers its grove on one or two sides, leaving a readable vista.
            if (FVector2D::DotProduct(P.GetSafeNormal(),GroveDirection)<-.15 && Random.FRand()<.80f) { continue; }
            bool bCrowded=false; for (const auto& Other : Trunks) { if ((Other-P).Size()<380.) { bCrowded=true; } }
            if (bCrowded) { continue; }
            int32 TreeIndex=(Room.Theme==EAscendSkyIslandTheme::WindCrag || (Room.Theme==EAscendSkyIslandTheme::LongGrove && Count%3==0)) && Trees.Num()>1 ? 1 : 0;
            if (TreeIndex==0 && Trees.Num()>2 && Count%5==0) { TreeIndex=2+Random.RandRange(0,Trees.Num()-3); }
            auto* Group=Trees[TreeIndex]; const auto Bounds=Group->GetStaticMesh()->GetBounds();
            const float Scale=FMath::Clamp(Config->TreeHeight*Style.TreeScale,250.f,900.f)*Random.FRandRange(.85f,1.15f)/FMath::Max(1.,Bounds.BoxExtent.Z*2.);
            const FVector Position=GetActorLocation()+Point(C+P,Z-(Bounds.Origin.Z-Bounds.BoxExtent.Z)*Scale);
            AddMesh(Group,Position,FVector(Scale),Random.FRand()*360.); Trunks.Add(P); Obstacles.Emplace(P,90.f); ++Count;
            auto* Trunk=NewObject<UBoxComponent>(this,NAME_None,RF_Transient | RF_DuplicateTransient);
            Trunk->ComponentTags.Add(TEXT("SkyCityGenerated"));
            Trunk->SetupAttachment(RootComponent); Trunk->SetBoxExtent(FVector(50,50,160));
            Trunk->SetCollisionProfileName(TEXT("BlockAll")); Trunk->SetCanEverAffectNavigation(true); Trunk->SetGenerateOverlapEvents(false);
            Trunk->ComponentTags.Add(TEXT("SkyCityTreeCollision")); Trunk->SetHiddenInGame(true);
            AddInstanceComponent(Trunk); Trunk->RegisterComponent(); Trunk->SetWorldLocation(GetActorLocation()+Point(C+P,Z+160)); GeneratedComponents.Add(Trunk);
        }
        auto Scatter=[&](const TArray<UInstancedStaticMeshComponent*>& Groups,int32 Target,float Height,float MaxWidth,bool bSolid,const FName Tag,bool bReserve=true)
        {
            for (int32 Attempt=0,Count=0; !Groups.IsEmpty() && Count<Target && Attempt<1500; ++Attempt)
            {
                auto* Group=Groups[Random.RandRange(0,Groups.Num()-1)]; const auto Bounds=Group->GetStaticMesh()->GetBounds();
                const float Scale=FMath::Min(Height*Random.FRandRange(.7f,1.2f)/FMath::Max(1.,Bounds.BoxExtent.Z*2.),MaxWidth/FMath::Max(1.,FMath::Max(Bounds.BoxExtent.X,Bounds.BoxExtent.Y)*2.));
                const float FootRadius=FMath::Max(Bounds.BoxExtent.X,Bounds.BoxExtent.Y)*Scale;
                FVector2D P;
                if (!bSolid && !Trunks.IsEmpty() && Count%3!=0)
                {
                    const double Angle=Random.FRand()*2.*PI;
                    P=Trunks[Random.RandRange(0,Trunks.Num()-1)]+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Random.FRandRange(160.f,520.f);
                }
                else { const double Angle=Random.FRand()*2.*PI; P=FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Random.FRandRange(Room.SafeCoreRadius+100.f,Radius); }
                if (P.Size()<Room.SafeCoreRadius+FootRadius+50 || !FAscendSkyCityLayout::ContainsPoint(Room,P,FootRadius+50) || OnPath(P,FootRadius+150)) { continue; }
                bool Crowded=false;
                for (const auto& O : Obstacles) { if ((P-O.Key).Size()<FootRadius+O.Value+40) { Crowded=true; break; } }
                if (Crowded) { continue; }
                const float Yaw=Random.FRandRange(0,360);
                const FVector Center=GetActorLocation()+Point(C+P,Z+Bounds.BoxExtent.Z*Scale-8);
                const FVector Position=Center-FRotator(0,Yaw,0).RotateVector(Bounds.Origin*Scale);
                AddMesh(Group,Position,FVector(Scale),Yaw); ++Count;
                if (bReserve) { Obstacles.Emplace(P,FootRadius); }
                if (bSolid)
                {
                    auto* Block=NewObject<UBoxComponent>(this,NAME_None,RF_Transient|RF_DuplicateTransient);
                    Block->ComponentTags.Add(TEXT("SkyCityGenerated")); Block->ComponentTags.Add(Tag);
                    Block->SetupAttachment(RootComponent); Block->SetBoxExtent(Bounds.BoxExtent*Scale*.85);
                    Block->SetCollisionProfileName(TEXT("BlockAll")); Block->SetCanEverAffectNavigation(true); Block->SetGenerateOverlapEvents(false); Block->SetHiddenInGame(true);
                    AddInstanceComponent(Block); Block->RegisterComponent(); Block->SetWorldLocationAndRotation(Center,FRotator(0,Yaw,0)); GeneratedComponents.Add(Block);
                }
            }
        };
        Scatter(Ruins,FMath::Clamp(Style.RuinCount,0,6),400,450,true,TEXT("SkyCityRuinCollision"));
        // A dedicated stream keeps art selection reproducible without perturbing the layout,
        // encounters or grass. Large silhouettes reserve space before the smaller boulders.
        FRandomStream RockRandom(Room.EncounterSeed^0x4a817);
        TArray<int32> RockUses; RockUses.Init(0,Config->RockPalette.Num());
        auto PlaceRocks=[&](EAscendSkyRockRole RockRole,int32 Target)
        {
            int32 PendingIndex=INDEX_NONE;
            for (int32 Attempt=0,Count=0;Count<Target && Attempt<1800;++Attempt)
            {
                // Retry locations for the chosen asset before drawing again. Redrawing on
                // every rejection unintentionally weights the pool by footprint size.
                if (PendingIndex==INDEX_NONE || Attempt%64==0)
                {
                float TotalWeight=0.f;
                auto Eligible=[&](int32 I)
                {
                    const auto& E=Config->RockPalette[I];
                    return PaletteGroups[I] && E.Role==RockRole && E.Weight>0 && RockUses[I]<FMath::Clamp(E.MaxPerIsland,1,64)
                        && (E.Themes.IsEmpty() || E.Themes.Contains(Room.Theme));
                };
                for (int32 I=0;I<Config->RockPalette.Num();++I) { if (Eligible(I)) { TotalWeight+=Config->RockPalette[I].Weight; } }
                if (TotalWeight<=0.f) { break; }
                float Pick=RockRandom.FRand()*TotalWeight; int32 Index=INDEX_NONE;
                for (int32 I=0;I<Config->RockPalette.Num();++I)
                {
                    if (!Eligible(I)) { continue; }
                    Index=I; Pick-=Config->RockPalette[I].Weight;
                    if (Pick<=0.f) { break; }
                }
                if (Index==INDEX_NONE) { break; }
                PendingIndex=Index;
                }
                const int32 Index=PendingIndex;
                const auto& Entry=Config->RockPalette[Index]; auto* Group=PaletteGroups[Index];
                const auto Bounds=Group->GetStaticMesh()->GetBounds();
                const float MinHeight=FMath::Max(20.,Entry.HeightRange.X);
                const float Height=RockRandom.FRandRange(MinHeight,FMath::Max(double(MinHeight),Entry.HeightRange.Y));
                const float Scale=FMath::Min(Height/FMath::Max(1.,Bounds.BoxExtent.Z*2.),FMath::Max(50.f,Entry.MaxWidth)/FMath::Max(1.,FMath::Max(Bounds.BoxExtent.X,Bounds.BoxExtent.Y)*2.));
                // Circumscribed footprint remains safe at any yaw, including broad cliff shelves.
                const float FootRadius=FVector2D(Bounds.BoxExtent.X,Bounds.BoxExtent.Y).Size()*Scale;
                const double Angle=RockRandom.FRand()*2.*PI;
                const FVector2D Direction(FMath::Cos(Angle),FMath::Sin(Angle));
                float R;
                if (RockRole==EAscendSkyRockRole::Cliff)
                {
                    double Low=0,High=Radius+1;
                    for (int32 Step=0;Step<16;++Step)
                    {
                        const double Mid=(Low+High)*.5;
                        if (FAscendSkyCityLayout::ContainsPoint(Room,Direction*Mid,0)) { Low=Mid; } else { High=Mid; }
                    }
                    R=Low-FootRadius-RockRandom.FRandRange(55.f,100.f);
                }
                else { R=RockRandom.FRandRange(Room.SafeCoreRadius+FootRadius+60.f,Radius); }
                const FVector2D P=Direction*R;
                if (R<Room.SafeCoreRadius+FootRadius+50 || !FAscendSkyCityLayout::ContainsPoint(Room,P,FootRadius+40) || OnPath(P,FootRadius+170)) { continue; }
                bool bCrowded=false;
                for (const auto& O : Obstacles) { if ((P-O.Key).Size()<FootRadius+O.Value+50) { bCrowded=true; break; } }
                if (bCrowded) { continue; }
                const float Yaw=RockRole==EAscendSkyRockRole::Cliff ? FMath::RadiansToDegrees(Angle)+90.f+RockRandom.FRandRange(-18.f,18.f) : RockRandom.FRandRange(0,360);
                const float Embed=FMath::Clamp(Entry.EmbedDepth,0.f,float(Bounds.BoxExtent.Z*Scale*.6));
                const FVector Center=GetActorLocation()+Point(C+P,Z+Bounds.BoxExtent.Z*Scale-Embed);
                AddMesh(Group,Center-FRotator(0,Yaw,0).RotateVector(Bounds.Origin*Scale),FVector(Scale),Yaw);
                const int32 InstanceIndex=Group->GetInstanceCount()-1;
                Obstacles.Emplace(P,FootRadius); ++RockUses[Index]; ++Count; PendingIndex=INDEX_NONE;
                auto* Block=NewObject<UBoxComponent>(this,NAME_None,RF_Transient|RF_DuplicateTransient);
                Block->ComponentTags.Append({TEXT("SkyCityGenerated"),TEXT("SkyCityRockCollision"),Entry.SelectionId});
                Block->SetupAttachment(RootComponent); Block->SetBoxExtent(Bounds.BoxExtent*Scale*.85);
                Block->SetCollisionProfileName(TEXT("BlockAll")); Block->SetCanEverAffectNavigation(true);
                Block->SetGenerateOverlapEvents(false); Block->SetHiddenInGame(true);
                AddInstanceComponent(Block); Block->RegisterComponent(); Block->SetWorldLocationAndRotation(Center,FRotator(0,Yaw,0)); GeneratedComponents.Add(Block);
                if (RockRole==EAscendSkyRockRole::Boulder && Config->bSpawnSceneElementResources && HasAuthority() && GetWorld()->IsGameWorld())
                    if (auto* Resources=GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>(); Resources && Resources->GetSourceCount()<224)
                        if (auto* Source=Resources->SpawnSource(EAscendElement::Earth,Center,FMath::Clamp(Config->RockFragmentQuantity,1.f,6.f),80.f,0.f,this))
                        {
                            Source->Initialize(EAscendElement::Earth,FMath::Clamp(Config->RockFragmentQuantity,1.f,6.f),80.f,0.f,this,true,false,Room.Id);
                            Source->BindRockInstance(Group,InstanceIndex,Block);
                            Source->Tags.Add(TEXT("SkyCityNaturalBreakableRock"));
                        }
            }
        };
        if (bHasRockPalette)
        {
            PlaceRocks(EAscendSkyRockRole::Cliff,FMath::Clamp(Config->CliffRocksPerIsland,0,8));
            PlaceRocks(EAscendSkyRockRole::Landmark,FMath::Clamp(Config->LandmarkRocksPerIsland,0,8));
            PlaceRocks(EAscendSkyRockRole::Boulder,FMath::Clamp(Style.RockCount,0,64));
        }
        else { Scatter(Rocks,FMath::Clamp(Style.RockCount,0,64),FMath::Clamp(Style.RockHeight,60.f,600.f),420,true,TEXT("SkyCityRockCollision")); }
        Scatter(Deadwood,FMath::Clamp(Config->DeadwoodPerIsland,0,20),130,270,true,TEXT("SkyCityDeadwoodCollision"));
        Scatter(Shrubs,FMath::Clamp(Style.ShrubCount,0,80),125,290,false,NAME_None);
        // Understory inherits this floor's exact RVT and the same wind channels as the meadow.
        // It does not punch empty rings into the surrounding grass.
        Scatter(FloorGroundCover[Room.FloorIndex],FMath::Clamp(Config->GroundCoverPerIsland,0,400),
            FMath::Max(5.,(Config->GroundCoverHeight.X+Config->GroundCoverHeight.Y)*.5),210,false,NAME_None,false);
        // A separate stream keeps meadow scatter reproducible when large props are retuned.
        Random.Initialize(Room.EncounterSeed^0x741ac);
        const int32 GrassTarget=FMath::Clamp(Config->GrassPerIsland,0,6000);
        for (int32 Attempt=0,Count=0; !Grass.IsEmpty() && Count<GrassTarget && Attempt<FMath::Max(12000,GrassTarget*30); ++Attempt)
        {
            const FVector2D P(Random.FRandRange(-Radius,Radius),Random.FRandRange(-Radius,Radius));
            if (!FAscendSkyCityLayout::ContainsPoint(Room,P,45) || OnPath(P,-25)) { continue; }
            bool UnderRock=false; for (const auto& O : Obstacles) { if ((P-O.Key).Size()<O.Value*.8) { UnderRock=true; break; } }
            if (UnderRock) { continue; }
            const double Patch=.72+.24*FMath::Sin(P.X/480.+Room.Id)*FMath::Cos(P.Y/570.);
            if (Random.FRand()>Patch) { continue; }
            // Dense on the outside, sparse and short in the combat core.
            if (P.Size()<Room.SafeCoreRadius && Random.FRand()>FMath::Clamp(Config->GrassCoreDensity,0.f,1.f)) { continue; }
            auto* Group=Grass[Random.RandRange(0,Grass.Num()-1)]; const auto Bounds=Group->GetStaticMesh()->GetBounds();
            const FVector2D Heights=P.Size()<Room.SafeCoreRadius ? Config->GrassCoreHeight : Config->GrassRimHeight;
            const float DesiredHeight=Random.FRandRange(FMath::Max(5.,Heights.X),FMath::Max(FMath::Max(5.,Heights.X),Heights.Y));
            const float Scale=DesiredHeight/FMath::Max(1.,Bounds.BoxExtent.Z*2.);
            const float Width=FMath::Clamp(Config->GrassWidthScale,.5f,2.5f);
            AddMesh(Group,GetActorLocation()+Point(C+P,Z-(Bounds.Origin.Z-Bounds.BoxExtent.Z)*Scale-1.5f),FVector(Scale*Width,Scale*Width,Scale),Random.FRand()*360.); ++Count;
        }
    }
}

void AAscendSkyCityDungeon::CreateIslandPortals()
{
    for (const auto& Room : Rooms)
    {
        for (int32 Target : Room.Neighbours)
        {
            const FVector Location=GetPortalWorldLocation(Room.Id,Target);
            const FRotator Rotation(0,(Location-GetRoomClearingLocation(Room.Id)).Rotation().Yaw,0);
            const FTransform Transform(Rotation,Location);
            auto* Portal=GetWorld()->SpawnActorDeferred<AAscendSkyCityPortal>(AAscendSkyCityPortal::StaticClass(),Transform,this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            if (!Portal) { continue; }
            Portal->Dungeon=this; Portal->SourceRoomId=Room.Id; Portal->TargetRoomId=Target;
            Portal->DestinationMap=NAME_None; Portal->bRememberOrigin=false; Portal->bUseBlockout=!Config->bUsePortalPlatforms;
            Portal->BlockoutMesh=Config->BlockoutMesh; Portal->BlockoutMaterial=Config->PortalMaterial;
            Portal->PortalWidth=300; Portal->LabelHeight=390; Portal->LabelTextSize=25; Portal->InteractionRadius=FMath::Clamp(Config->PortalInteractionRadius,180.f,350.f);
            const int32 Floor=Rooms[Target].FloorIndex;
            Portal->PortalTitle=FText::FromString(Floor==Room.FloorIndex ? FString::Printf(TEXT("ISLAND %02d"),Target+1) : FString::Printf(TEXT("%s / FLOOR %d"),Floor>Room.FloorIndex ? TEXT("UP") : TEXT("DOWN"),Floor+1));
            UGameplayStatics::FinishSpawningActor(Portal,Transform); IslandPortals.Add(Portal);
        }
    }
}

FVector AAscendSkyCityDungeon::GetPortalWorldLocation(int32 SourceRoom,int32 TargetRoom) const
{
    if (!Rooms.IsValidIndex(SourceRoom)) { return GetActorLocation(); }
    const auto& Room=Rooms[SourceRoom]; const int32 Slot=Room.Neighbours.IndexOfByKey(TargetRoom);
    return Slot==INDEX_NONE ? GetRoomClearingLocation(SourceRoom) : GetRoomSurfaceLocation(SourceRoom,Room.GatePoints[Slot]-Room.PlanarCenter);
}

bool AAscendSkyCityDungeon::CanUseIslandPortal(int32 SourceRoom,int32 TargetRoom) const
{
    return bRuntimeReady && !bTravelRequested && GetWorld() && GetWorld()->GetTimeSeconds()>=NextPortalUseAt && LockedRoomId==INDEX_NONE
        && (!RoguelikeRun || !RoguelikeRun->IsBlockingProgress())
        && CurrentRoomId==SourceRoom && Rooms.IsValidIndex(SourceRoom) && Rooms.IsValidIndex(TargetRoom)
        && Rooms[SourceRoom].Neighbours.Contains(TargetRoom)
        && (Rooms[SourceRoom].State==EAscendSkyRoomState::Cleared
            || (Rooms[SourceRoom].State==EAscendSkyRoomState::Failed && Rooms[TargetRoom].State==EAscendSkyRoomState::Cleared));
}

bool AAscendSkyCityDungeon::TravelThroughIslandPortal(int32 SourceRoom,int32 TargetRoom)
{
    if (!CanUseIslandPortal(SourceRoom,TargetRoom)) { return false; }
    APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0); const auto* Hero=Cast<AAscendCharacterBase>(Pawn);
    if (!Pawn || (Hero && Hero->IsDead()) || FVector::Dist2D(Pawn->GetActorLocation(),GetPortalWorldLocation(SourceRoom,TargetRoom))>350.f
        || FMath::Abs(Pawn->GetActorLocation().Z-GetPortalWorldLocation(SourceRoom,TargetRoom).Z)>350.f) { return false; }
    const FVector Offset=(GetPortalWorldLocation(TargetRoom,SourceRoom)-GetRoomWorldLocation(TargetRoom))*.35;
    const auto* Character=Cast<ACharacter>(Pawn); const float HalfHeight=Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.f;
    FVector Location=GetSafeRoomLocation(TargetRoom,FVector2D(Offset.X,Offset.Y),250,HalfHeight+4);
    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()); FNavLocation Projected;
    if (!Nav || !Nav->ProjectPointToNavigation(Location,Projected,FVector(150,150,250)) || !IsInsideRoom(TargetRoom,Projected.Location,180))
    { EncounterMessage=TEXT("目的岛导航准备中，请稍后重试。"); return false; }
    Location=Projected.Location+FVector(0,0,HalfHeight+4);
    if (!GetWorld()->FindTeleportSpot(Pawn,Location,Pawn->GetActorRotation()) || !IsInsideRoom(TargetRoom,Location,150)) { return false; }
    NextPortalUseAt=GetWorld()->GetTimeSeconds()+FMath::Max(.3f,Config->PortalCooldown);
    RecoverPawn(Pawn,Location); SafePlayerLocation=Location;
    if (auto* PC=UGameplayStatics::GetPlayerController(this,0); PC && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
    EnterRoom(TargetRoom);
    return true;
}

bool AAscendSkyCityDungeon::CanUseReturnPortal(int32 SourceRoom) const
{
    return bRuntimeReady && !bTravelRequested && CurrentRoomId==SourceRoom && LockedRoomId==INDEX_NONE
        && (!RoguelikeRun || !RoguelikeRun->IsBlockingProgress())
        && GetWorld() && GetWorld()->GetTimeSeconds()>=NextPortalUseAt;
}

bool AAscendSkyCityDungeon::IsFloorExplored(int32 FloorIndex) const
{
    bool bAny=false; for (const auto& Room : Rooms) { if (Room.FloorIndex==FloorIndex) { bAny=true; if (!Room.bVisited) { return false; } } } return bAny;
}

FVector AAscendSkyCityDungeon::GetRoomWorldLocation(int32 RoomId) const
{
	if (!Rooms.IsValidIndex(RoomId)) { return GetActorLocation(); }
	return GetActorLocation()+SkyCityBlockout::Point(Rooms[RoomId].PlanarCenter,Rooms[RoomId].Elevation);
}

FVector AAscendSkyCityDungeon::GetRoomSurfaceLocation(int32 RoomId,FVector2D LocalPoint) const
{
	return GetRoomWorldLocation(RoomId)+SkyCityBlockout::Point(LocalPoint,Rooms.IsValidIndex(RoomId) ? FAscendSkyCityComposition::Height(Rooms[RoomId],LocalPoint) : 0);
}
FVector AAscendSkyCityDungeon::GetRoomClearingLocation(int32 RoomId) const
{
	return GetRoomSurfaceLocation(RoomId,Rooms.IsValidIndex(RoomId) ? Rooms[RoomId].ClearingCenter : FVector2D::ZeroVector);
}

TArray<FVector> AAscendSkyCityDungeon::GetConnectionPath(int32 A,int32 B) const
{
	TArray<FVector> Points;
	if (!Rooms.IsValidIndex(A) || !Rooms.IsValidIndex(B)) { return Points; }
	const FTransform Transform=GetActorTransform();
	for (const FVector2D& Point : FAscendSkyCityLayout::GetBridgePolyline(Rooms,A,B))
	{
		Points.Add(Transform.TransformPosition(SkyCityBlockout::Point(Point)));
	}
	return Points;
}

bool AAscendSkyCityDungeon::IsInsideRoom(int32 RoomId,const FVector& WorldPoint,float Inset) const
{
	if (!Rooms.IsValidIndex(RoomId)) { return false; }
	const FVector Offset=WorldPoint-GetRoomWorldLocation(RoomId);
	return FMath::Abs(Offset.Z-FAscendSkyCityComposition::Height(Rooms[RoomId],FVector2D(Offset.X,Offset.Y)))<1000.f && FAscendSkyCityLayout::ContainsPoint(Rooms[RoomId],FVector2D(Offset.X,Offset.Y),Inset) && !FAscendSkyCityComposition::DeepWater(Rooms[RoomId],FVector2D(Offset.X,Offset.Y),Inset);
}

float AAscendSkyCityDungeon::GetRoomCoreRadius(int32 RoomId) const
{
	if (!Rooms.IsValidIndex(RoomId)) { return 0.f; }
	if (Rooms[RoomId].bComposed) { return Rooms[RoomId].SafeCoreRadius; }
	const auto& P=Rooms[RoomId].Footprint; float Radius=MAX_flt;
	for (int32 I=0;I<P.Num();++I) { Radius=FMath::Min(Radius,SkyCityBlockout::SegmentDistance(FVector2D::ZeroVector,P[I],P[(I+1)%P.Num()])); }
	return P.Num()>2 ? Radius : 0.f;
}

FVector AAscendSkyCityDungeon::GetSafeRoomLocation(int32 RoomId,const FVector2D& PreferredOffset,float Inset,float Height) const
{
	FVector2D Offset=PreferredOffset;
	for (int32 Attempt=0;Attempt<12;++Attempt)
	{
		if (Rooms.IsValidIndex(RoomId) && FAscendSkyCityLayout::ContainsPoint(Rooms[RoomId],Offset,Inset) && !FAscendSkyCityComposition::DeepWater(Rooms[RoomId],Offset,Inset)) { return GetRoomSurfaceLocation(RoomId,Offset)+FVector(0,0,Height); }
		Offset=FMath::Lerp(Offset,Rooms.IsValidIndex(RoomId) ? Rooms[RoomId].ClearingCenter : FVector2D::ZeroVector,.25);
	}
	return GetRoomClearingLocation(RoomId)+FVector(0,0,Height);
}

void AAscendSkyCityDungeon::SetRoomLocked(int32 RoomId, bool bLocked)
{
	if (bLocked) { LockedRoomId=RoomId; }
	else if (LockedRoomId==RoomId) { LockedRoomId=INDEX_NONE; }
}

void AAscendSkyCityDungeon::DiscoverRoom(int32 RoomId)
{
	if (!Rooms.IsValidIndex(RoomId)) { return; }
	Rooms[RoomId].bDiscovered=true;
	Rooms[RoomId].bVisited=true;
	for (int32 N : Rooms[RoomId].Neighbours) { if (Rooms.IsValidIndex(N) && Rooms[N].FloorIndex==Rooms[RoomId].FloorIndex) { Rooms[N].bDiscovered=true; } }
}

void AAscendSkyCityDungeon::EnterRoom(int32 RoomId)
{
	if (RoguelikeRun && RoguelikeRun->IsBlockingProgress()) { return; }
	if (!Rooms.IsValidIndex(RoomId) || LockedRoomId!=INDEX_NONE) { return; }
	CurrentRoomId=RoomId; DiscoverRoom(RoomId); OnRoomEntered.Broadcast(RoomId);
	APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
	const FVector EntryOffset=Pawn ? Pawn->GetActorLocation()-GetRoomWorldLocation(RoomId) : FVector::ZeroVector;
	const auto* EnteringCharacter=Cast<ACharacter>(Pawn);
	const float SafeHeight=EnteringCharacter ? EnteringCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+12.f : 150.f;
	SafePlayerLocation=GetSafeRoomLocation(RoomId,FVector2D(EntryOffset.X,EntryOffset.Y),180.f,SafeHeight);
	FAscendSkyRoom& Room=Rooms[RoomId];
	if (Room.State==EAscendSkyRoomState::Cleared) { EncounterMessage=TEXT("Cleared. Choose the next portal."); return; }
	if (Room.Kind==EAscendSkyRoomKind::Rest || Room.Kind==EAscendSkyRoomKind::Start)
	{
		if (Room.Kind==EAscendSkyRoomKind::Rest)
		{
			if (auto* Character=Cast<AAscendCharacterBase>(Pawn))
			{
				if (UAbilitySystemComponent* ASC=Character->GetAbilitySystemComponent())
				{
					const float Max=ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute());
					const float Health=ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
					ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),FMath::Min(Max,Health+Max*FMath::Clamp(Config->RestHealFraction,0.f,1.f)));
				}
			}
		}
		FinishCurrentRoom();
		EncounterMessage=TEXT("Sanctuary: health restored. This blessing is used once.");
		return;
	}
	Room.State=EAscendSkyRoomState::Preparing;
	RoomPrepareStarted=GetWorld()->GetTimeSeconds(); NextSpawnAttempt=RoomPrepareStarted+.4f; SpawnAttempts=0;
	SetRoomLocked(RoomId,true);
	EncounterMessage=TEXT("Preparing encounter / waiting for navigation...");
}

bool AAscendSkyCityDungeon::IsRoomNavigationReady(int32 RoomId) const
{
	UNavigationSystemV1* Navigation=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation) { return false; }
	FNavLocation Projected;
	return Navigation->ProjectPointToNavigation(GetRoomClearingLocation(RoomId),Projected,FVector(200,200,350));
}

void AAscendSkyCityDungeon::TryStartEncounter()
{
	if (!Rooms.IsValidIndex(CurrentRoomId) || Rooms[CurrentRoomId].State!=EAscendSkyRoomState::Preparing) { return; }
	const float Now=GetWorld()->GetTimeSeconds();
	if (Now<NextSpawnAttempt) { return; }
	NextSpawnAttempt=Now+1.f;
	if (!IsRoomNavigationReady(CurrentRoomId))
	{
		if (Now-RoomPrepareStarted>FMath::Max(5.f,Config->NavigationWaitSeconds)) { FailCurrentRoom(TEXT("Navigation unavailable. Doors released; [R] retry or retreat.")); }
		return;
	}
	const FAscendSkyRoom& Room=Rooms[CurrentRoomId];
	if (!Config->Encounters.IsValidIndex(Room.EncounterIndex)) { FailCurrentRoom(TEXT("No encounter configured. Doors released; [R] retry or retreat.")); return; }
	const FAscendSkyEncounter& Encounter=Config->Encounters[Room.EncounterIndex];
	if (!ActiveSpawner)
	{
		UClass* Class=Config->SpawnerClass ? Config->SpawnerClass.Get() : AAscendMonsterSpawner::StaticClass();
		const FTransform Transform(FRotator::ZeroRotator,GetRoomClearingLocation(CurrentRoomId));
		ActiveSpawner=GetWorld()->SpawnActorDeferred<AAscendMonsterSpawner>(Class,Transform,this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!ActiveSpawner) { FailCurrentRoom(TEXT("Spawner unavailable. Doors released; [R] retry or retreat.")); return; }
		TArray<FAscendMonsterSpawnEntry> Entries=Encounter.Monsters;
		// The origin-centered inscribed disc lies inside the actual star-shaped footprint.
		// Reserve capsule clearance, then share the remaining radius between recipe offset and scatter.
		for (FAscendMonsterSpawnEntry& Entry : Entries)
		{
			const auto* Default=Entry.MonsterClass ? Entry.MonsterClass->GetDefaultObject<AAscendEnemyCharacter>() : nullptr;
			const float CapsuleRadius=Default ? Default->GetCapsuleComponent()->GetScaledCapsuleRadius() : 95.f;
			const float Core=FMath::Max(100.f,GetRoomCoreRadius(CurrentRoomId)-CapsuleRadius-100.f);
			Entry.LocalOffset=Entry.LocalOffset.GetClampedToMaxSize2D(Core*.3f); Entry.LocalOffset.Z=0;
			Entry.SpawnRadius=FMath::Clamp(Entry.SpawnRadius,0.f,FMath::Max(0.f,Core-static_cast<float>(Entry.LocalOffset.Size2D())));
		}
		ActiveSpawner->ConfigureEncounter(Entries,Room.EncounterSeed,false);
		ActiveSpawner->OnMonsterSpawned.AddDynamic(this,&ThisClass::HandleMonsterSpawned);
		UGameplayStatics::FinishSpawningActor(ActiveSpawner,Transform);
	}
	++SpawnAttempts;
	ActiveSpawner->SpawnConfiguredMonsters();
	const int32 Spawned=ActiveSpawner->GetAliveMonsterCount();
	if (Spawned>0)
	{
		Rooms[CurrentRoomId].State=EAscendSkyRoomState::Fighting;
		int32 Expected=0; for (const auto& Entry : Encounter.Monsters) { if (Entry.MonsterClass) { Expected+=FMath::Clamp(Entry.Count,1,200); } }
		EncounterMessage=Encounter.DisplayName.IsEmpty() ? Encounter.EncounterId.ToString() : Encounter.DisplayName.ToString();
		if (Spawned<Expected)
		{
			EncounterMessage+=FString::Printf(TEXT(" (partial placement: %d/%d; defeat the spawned enemies)"),Spawned,Expected);
			UE_LOG(LogTemp,Warning,TEXT("[SkyCity] Room %d started a partial encounter: %d / %d. Completion tracks actual living enemies."),CurrentRoomId,Spawned,Expected);
		}
		UE_LOG(LogTemp,Display,TEXT("[SkyCity] Room %d fight started with %d enemies."),CurrentRoomId,Spawned);
	}
	else
	{
		// A footprint rejection may have left destroyed entries in the spawner's one-shot array.
		// A fresh actor makes the next bounded attempt retryable without duplicating any living enemy.
		if (IsValid(ActiveSpawner)) { ActiveSpawner->Destroy(); } ActiveSpawner=nullptr;
		if (SpawnAttempts>=FMath::Max(1,Config->SpawnRetryCount)) { FailCurrentRoom(TEXT("Enemy placement failed. Doors released; [R] retry or retreat.")); }
		else { EncounterMessage=FString::Printf(TEXT("Retrying enemy placement (%d/%d)..."),SpawnAttempts,Config->SpawnRetryCount); }
	}
}

void AAscendSkyCityDungeon::HandleMonsterSpawned(AAscendEnemyCharacter* Monster, AActor* Spawner)
{
	if (Monster && Spawner==ActiveSpawner)
	{
		// Navigation projection must stay inside this island and at its floor elevation.
		if (!IsInsideRoom(CurrentRoomId,Monster->GetActorLocation(),Monster->GetCapsuleComponent()->GetScaledCapsuleRadius()+20.f))
		{
			UE_LOG(LogTemp,Warning,TEXT("[SkyCity] Rejected spawn projected outside room %d footprint."),CurrentRoomId);
			Monster->Destroy(); return;
		}
		EncounterEnemies.Add(Monster); Monster->Tags.AddUnique(TEXT("SkyCityEncounterEnemy"));
		if (Rooms.IsValidIndex(CurrentRoomId))
		{
			const auto Kind=Rooms[CurrentRoomId].Kind;
			if (Kind==EAscendSkyRoomKind::Elite && Monster->CharacterRewardKind==EAscendProgressionRewardKind::Normal)
			{ Monster->CharacterRewardKind=EAscendProgressionRewardKind::Elite; }
			// One leader receives the boss reward; accompanying normal enemies do not.
			else if (Kind==EAscendSkyRoomKind::Boss && EncounterEnemies.Num()==1)
			{ Monster->CharacterRewardKind=EAscendProgressionRewardKind::Boss; }
		}
		Monster->OnCharacterDied.AddDynamic(this,&ThisClass::HandleMonsterDied);
	}
}

void AAscendSkyCityDungeon::HandleMonsterDied(AAscendCharacterBase* Victim)
{
	// The final test runs in Tick. Other death listeners (including spawner bookkeeping) finish first.
	if (Victim) { Victim->OnCharacterDied.RemoveDynamic(this,&ThisClass::HandleMonsterDied); }
}

void AAscendSkyCityDungeon::FinishCurrentRoom()
{
	if (!Rooms.IsValidIndex(CurrentRoomId)) { return; }
	FAscendSkyRoom& Room=Rooms[CurrentRoomId];
	if (Room.State==EAscendSkyRoomState::Cleared) { return; }
	Room.State=EAscendSkyRoomState::Cleared; SetRoomLocked(CurrentRoomId,false);
	EncounterMessage=TEXT("Room cleared. Portals unlocked.");
	if (IsValid(ActiveSpawner)) { ActiveSpawner->Destroy(); } ActiveSpawner=nullptr;
	// Corpses keep their normal death presentation and energy pickups, with a bounded lifetime.
	for (AAscendEnemyCharacter* Enemy : EncounterEnemies) { if (IsValid(Enemy) && Enemy->GetLifeSpan()<=0.f) { Enemy->SetLifeSpan(12.f); } }
	EncounterEnemies.Reset();
	if (Room.Kind==EAscendSkyRoomKind::Boss)
	{
		EncounterMessage=TEXT("Sky City conquered. Return through the arch [E] / [A].");
		if(AAscendJourneyDirector::IsJourneyDungeon(this))
			if(auto* Journey=GetWorld()->GetGameInstance()->GetSubsystem<UAscendJourneySubsystem>())
			{
				if(!Journey->RecordDungeonVictory(Journey->GetDungeonContext().DungeonId))
					{ EncounterMessage=TEXT("通关保存失败，离开前将重试：")+Journey->GetLastError().ToString(); }
				else
				{
					EncounterMessage=FString::Printf(TEXT("第 %d 次通关已保存。返回营火配置已获得卷轴。"),Journey->GetCompletedDungeonRuns());
					if(auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0))
						if(auto* Magic=Pawn->FindComponentByClass<UAscendMagicScrollComponent>())
							if(auto* Book=Magic->GetSpellbook(); Book && Book->GetCatalog())
							{
								if(Book->GetCatalog()->bUnlockByLevelDrops)
								{
									EncounterMessage+=FString::Printf(TEXT("\n角色等级 %d · 已学卷轴 %d / %d。\n等级达标后才会掉落；通关不会直接学会卷轴。"),Book->GetCharacterLevel(),Book->GetLearnedScrolls().Num(),Book->GetCatalog()->Scrolls.Num());
								}
								else { EncounterMessage+=FString::Printf(TEXT("\n卷轴已解锁 %d / %d。"),Book->GetLearnedScrolls().Num(),Book->GetCatalog()->Scrolls.Num()); }
								if(!Book->GetLastError().IsEmpty()) { EncounterMessage+=TEXT("\n卷轴保存待重试：")+Book->GetLastError().ToString(); }
							}
				}
			}
		bRunComplete=true; CreateReturnPortal(CurrentRoomId,true);
	}
	UE_LOG(LogTemp,Display,TEXT("[SkyCity] Room %d cleared. Seed %d."),CurrentRoomId,RunSeed);
	if (RoguelikeRun) { RoguelikeRun->HandleRoomCleared(CurrentRoomId, Room.Kind); }
	OnRoomCleared.Broadcast(CurrentRoomId);
}

void AAscendSkyCityDungeon::FailCurrentRoom(const FString& Reason)
{
	if (!Rooms.IsValidIndex(CurrentRoomId)) { return; }
	Rooms[CurrentRoomId].State=EAscendSkyRoomState::Failed;
	SetRoomLocked(CurrentRoomId,false); EncounterMessage=Reason;
	if (IsValid(ActiveSpawner)) { ActiveSpawner->Destroy(); } ActiveSpawner=nullptr;
	UE_LOG(LogTemp,Warning,TEXT("[SkyCity] Room %d failed, not cleared: %s"),CurrentRoomId,*Reason);
}

void AAscendSkyCityDungeon::RetryCurrentEncounter()
{
	if (Rooms.IsValidIndex(CurrentRoomId) && Rooms[CurrentRoomId].State==EAscendSkyRoomState::Failed) { EnterRoom(CurrentRoomId); }
}

void AAscendSkyCityDungeon::RecoverPawn(APawn* Pawn,const FVector& Location)
{
	if (!Pawn) { return; }
	Pawn->SetActorLocation(Location,false,nullptr,ETeleportType::TeleportPhysics);
	if (auto* Character=Cast<ACharacter>(Pawn))
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		// Preserve combat state and movement locks; only reset a falling movement mode.
		if (Character->GetCharacterMovement()->IsFalling()) { Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking); }
	}
}

void AAscendSkyCityDungeon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bRuntimeReady || !HasAuthority() || bTravelRequested) { return; }
	APlayerController* PC=UGameplayStatics::GetPlayerController(this,0);
	if (PC && !bInputBound)
	{
		EnableInput(PC);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::R,IE_Pressed,this,&ThisClass::RetryCurrentEncounter).bConsumeInput=false;
			InputComponent->BindKey(EKeys::M,IE_Pressed,this,&ThisClass::ToggleExpandedMap).bConsumeInput=false;
			InputComponent->BindKey(EKeys::Tab,IE_Pressed,this,&ThisClass::ToggleExpandedMap).bConsumeInput=false;
			InputComponent->BindKey(EKeys::Gamepad_Special_Left,IE_Pressed,this,&ThisClass::ToggleExpandedMap).bConsumeInput=false;
			InputComponent->BindKey(EKeys::I,IE_Pressed,this,&ThisClass::ToggleBuildView).bConsumeInput=true;
			InputComponent->BindKey(EKeys::Gamepad_Special_Right,IE_Pressed,this,&ThisClass::ToggleBuildView).bConsumeInput=true;
			bInputBound=true;
		}
	}
	if (PC && Config->bShowRunHUD && !RunHUD)
	{
		RunHUD=CreateWidget<UAscendSkyCityHUD>(PC,UAscendSkyCityHUD::StaticClass());
		if (RunHUD) { RunHUD->Dungeon=this; RunHUD->AddToViewport(20); RunHUD->SetVisibility(ESlateVisibility::HitTestInvisible); }
	}
	APawn* Pawn=PC ? PC->GetPawn() : nullptr;
	const float Now=GetWorld()->GetTimeSeconds();
	if (Pawn && Pawn!=TrackedPawn.Get())
	{
		TrackedPawn=Pawn; DeathReturnAt=0;
		RecoverPawn(Pawn,SafePlayerLocation);
	}
	if (RoguelikeRun) { RoguelikeRun->TryInitializeForPawn(Pawn); }
	if (const auto* Hero=Cast<AAscendCharacterBase>(Pawn); Hero && Hero->IsDead())
	{
		if (RoguelikeRun && RoguelikeRun->HandlePlayerDeath()) { return; }
		if(AAscendJourneyDirector::IsJourneyDungeon(this)) { AAscendJourneyDirector::ReturnFromDungeon(this,true); return; }
		if (DeathReturnAt==0) { DeathReturnAt=Now+4.f; EncounterMessage=TEXT("Run ended. Returning to the main city..."); }
		if (Now>=DeathReturnAt) { ReturnToMainCity(); }
		return;
	}
	if (!Pawn)
	{
		if (RoguelikeRun && RoguelikeRun->IsHandlingRun() && RoguelikeRun->HandlePlayerDeath()) { return; }
		if (TrackedPawn.IsStale() || DeathReturnAt>0)
		{
			if (DeathReturnAt==0) { DeathReturnAt=Now+4.f; }
			if (Now>=DeathReturnAt) { ReturnToMainCity(); }
		}
		return;
	}
	if (RoguelikeRun && RoguelikeRun->IsBlockingProgress()) { return; }
	if (Pawn->GetActorLocation().Z<GetRoomWorldLocation(CurrentRoomId).Z-500.f) { RecoverPawn(Pawn,SafePlayerLocation); }
	// Only paired portals change the active island. Falling/jumping never bypasses progression.
    if (Rooms.IsValidIndex(CurrentRoomId) && !IsInsideRoom(CurrentRoomId,Pawn->GetActorLocation())) { RecoverPawn(Pawn,SafePlayerLocation); }

	TryStartEncounter();
	if (Rooms.IsValidIndex(CurrentRoomId) && Rooms[CurrentRoomId].State==EAscendSkyRoomState::Fighting)
	{
		for (AAscendEnemyCharacter* Enemy : EncounterEnemies)
		{
			if (IsValid(Enemy) && !Enemy->IsDead() && Enemy->GetActorLocation().Z<GetRoomWorldLocation(CurrentRoomId).Z-700.f) { Enemy->Die(); }
		}
		if (GetAliveEnemyCount()==0) { FinishCurrentRoom(); }
	}
}

void AAscendSkyCityDungeon::CreateReturnPortal(int32 RoomId,bool bBossPortal)
{
	const FVector2D Offset(-400,-450);
	const FTransform Transform(FRotator::ZeroRotator,GetSafeRoomLocation(RoomId,Offset,Config->DoorWidth*.5f+80.f,0));
	AAscendSkyCityPortal* Portal=GetWorld()->SpawnActorDeferred<AAscendSkyCityPortal>(AAscendSkyCityPortal::StaticClass(),Transform,this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Portal) { return; }
	Portal->DestinationMap=ReturnMap.IsNone() ? Config->MainCityMap : ReturnMap;
	Portal->SourceRoomId=RoomId;
	Portal->PortalTitle=FText::FromString(bBossPortal ? TEXT("VICTORY / RETURN TO CITY") : TEXT("RETURN TO CITY"));
	Portal->bRememberOrigin=false;
	Portal->PortalWidth=FMath::Clamp(Config->DoorWidth,500.f,1200.f);
	Portal->bUseBlockout=!Config->bUsePortalPlatforms;
	Portal->BlockoutMesh=Config->BlockoutMesh; Portal->BlockoutMaterial=Config->PortalMaterial;
	Portal->PortalWidth=300; Portal->InteractionRadius=FMath::Clamp(Config->PortalInteractionRadius,180.f,350.f); Portal->LabelHeight=390; Portal->LabelTextSize=25;
	UGameplayStatics::FinishSpawningActor(Portal,Transform); ReturnPortals.Add(Portal);
}

void AAscendSkyCityDungeon::ToggleExpandedMap()
{
	if (RoguelikeRun && RoguelikeRun->IsBlockingProgress()) { return; }
	if (RunHUD) { RunHUD->ToggleExpandedMap(); }
}

void AAscendSkyCityDungeon::ToggleBuildView()
{
	if (RoguelikeRun) { RoguelikeRun->ToggleBuildView(); }
}

void AAscendSkyCityDungeon::ReturnToMainCity()
{
	if (RoguelikeRun && RoguelikeRun->IsBlockingProgress()) { return; }
	if(AAscendJourneyDirector::IsJourneyDungeon(this)) { AAscendJourneyDirector::ReturnFromDungeon(this,false); return; }
	if (bTravelRequested || !Config) { return; }
	const FName Map=ReturnMap.IsNone() ? Config->MainCityMap : ReturnMap;
	if (!FPackageName::DoesPackageExist(Map.ToString())) { EncounterMessage=TEXT("Return map missing. Check Sky City config."); UE_LOG(LogTemp,Error,TEXT("[SkyCity] Return map missing: %s"),*Map.ToString()); return; }
	if (auto* Player = Cast<AAscendCharacterBase>(UGameplayStatics::GetPlayerPawn(this, 0)); Player && Player->Elements)
		Player->Elements->SaveForLevelTravel();
	bTravelRequested=true; UGameplayStatics::OpenLevel(this,Map);
}

void AAscendSkyCityDungeon::PrepareForJourneyDeparture()
{
	bTravelRequested=true;
	if(RoguelikeRun) { RoguelikeRun->ResetRun(); }
}

int32 AAscendSkyCityDungeon::GetAliveEnemyCount() const
{
	int32 Alive=0; for (const AAscendEnemyCharacter* Enemy : EncounterEnemies) { if (IsValid(Enemy) && !Enemy->IsDead()) { ++Alive; } } return Alive;
}

int32 AAscendSkyCityDungeon::GetClearedRoomCount() const
{
	int32 Cleared=0; for (const FAscendSkyRoom& Room : Rooms) { if (Room.State==EAscendSkyRoomState::Cleared) { ++Cleared; } } return Cleared;
}

bool AAscendSkyCityDungeon::AreCurrentDoorsLocked() const { return LockedRoomId!=INDEX_NONE; }
bool AAscendSkyCityDungeon::ValidateLayout(FString& Error) const { return FAscendSkyCityLayout::Validate(Rooms,Error); }

bool AAscendSkyCityDungeon::DebugVisitRoom(int32 RoomId)
{
	if (!bRuntimeReady || !Rooms.IsValidIndex(RoomId) || LockedRoomId!=INDEX_NONE) { return false; }
	APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0); if (!Pawn) { return false; }
	RecoverPawn(Pawn,GetSafeRoomLocation(RoomId,FVector2D(0,-EffectiveRoomSize()*.32f),Config->EntryInset,150));
	EnterRoom(RoomId); return true;
}

FString AAscendSkyCityDungeon::GetRunSummary() const
{
	return FString::Printf(TEXT("Seed=%d Rooms=%d Current=%d Cleared=%d Alive=%d Locked=%d Complete=%d Status=%s"),RunSeed,Rooms.Num(),CurrentRoomId,GetClearedRoomCount(),GetAliveEnemyCount(),AreCurrentDoorsLocked()?1:0,bRunComplete?1:0,*EncounterMessage);
}

FText AAscendSkyCityDungeon::GetCurrentRoomTitle() const
{
	if (!Rooms.IsValidIndex(CurrentRoomId)) { return FText::FromString(TEXT("SKY CITY")); }
	if (Config) { return FAscendSkyCityLayout::GetStyle(*Config,Rooms[CurrentRoomId]).DisplayName; }
	static const TCHAR* Names[]={TEXT("Arrival Court"),TEXT("Cloud Court"),TEXT("Guardian Court"),TEXT("Wind Sanctuary"),TEXT("Crown of the Sky")};
	return FText::FromString(Names[static_cast<uint8>(Rooms[CurrentRoomId].Kind)]);
}
