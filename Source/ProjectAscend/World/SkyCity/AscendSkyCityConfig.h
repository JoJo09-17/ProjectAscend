#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Spawning/AscendMonsterSpawner.h"
#include "AscendSkyCityConfig.generated.h"

class UStaticMesh;
class UMaterialInterface;
class URuntimeVirtualTexture;
class UFluidNinjaPresetAsset;
class UAscendFoliageFXProfile;

UENUM(BlueprintType)
enum class EAscendSkyRoomKind : uint8 { Start, Combat, Elite, Rest, Boss };

UENUM(BlueprintType)
enum class EAscendSkyRoomState : uint8 { Unvisited, Preparing, Fighting, Cleared, Failed };

UENUM(BlueprintType)
enum class EAscendSkyIslandTheme : uint8 { Meadow, LongGrove, TwinCoves, RuinGarden, WindCrag, Crown };

UENUM(BlueprintType)
enum class EAscendSkyRockRole : uint8 { Boulder, Landmark, Cliff };

UENUM(BlueprintType)
enum class EAscendSkyWaterTerrain : uint8 { DeepPond, ShallowBasin, ShallowFord };

/** Grounded, Z-up art variants. Dimensions and frequency are tuned here, not in meshes. */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendSkyRockEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName SelectionId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) EAscendSkyRockRole Role = EAscendSkyRockRole::Boulder;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float Weight = 1.f;
	/** Empty allows all island themes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<EAscendSkyIslandTheme> Themes;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D HeightRange = FVector2D(120,220);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="50")) float MaxWidth = 420.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0",ClampMax="200")) float EmbedDepth = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1",ClampMax="64")) int32 MaxPerIsland = 3;
};

/** A WFC state controls silhouette and dressing together. Radial samples are CCW. */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendSkyIslandStyle
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) EAscendSkyIslandTheme Theme = EAscendSkyIslandTheme::Meadow;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.01")) float Weight = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<float> RadialProfile;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D Stretch = FVector2D(1,1);
	/** Empty means any OTHER theme. Explicit rules must agree in both directions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<EAscendSkyIslandTheme> AllowedNeighbours;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0",ClampMax="32")) int32 TreeCount = 4;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0",ClampMax="64")) int32 RockCount = 8;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0",ClampMax="80")) int32 ShrubCount = 8;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0",ClampMax="6")) int32 RuinCount = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.5",ClampMax="1.5")) float TreeScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.6",ClampMax="1.5")) float DepthScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="60",ClampMax="600")) float RockHeight = 160.f;
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendSkyEncounter
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter") FName EncounterId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter") EAscendSkyRoomKind RoomKind = EAscendSkyRoomKind::Combat;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0.01")) float Weight = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(TitleProperty="MonsterClass")) TArray<FAscendMonsterSpawnEntry> Monsters;
};

/** All room generation, encounter and visual tuning lives here; combat profiles remain untouched. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendSkyCityConfig : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Composition") bool bUseLandscapeComposition = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Composition") FVector2D CameraBackDirection = FVector2D(1,0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Composition", meta=(ClampMin="0",ClampMax="500")) float ClearingOffset = 340.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Composition", meta=(ClampMin="0.2",ClampMax="1")) float SceneryDensity = .67f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Composition", meta=(ClampMin="2",ClampMax="4")) int32 RockSpeciesPerIsland = 4;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Terrain") FVector2D RollingHeightRange = FVector2D(60,150);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Terrain") FVector2D TerraceHeightRange = FVector2D(200,300);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Terrain", meta=(ClampMin="60",ClampMax="200")) float TerrainCellSize = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water", meta=(ClampMin="0",ClampMax="2")) int32 WaterIslandsPerFloor = 2;
	/** Subset of WaterIslandsPerFloor; zero keeps the original deep pond selection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water|Shallows", meta=(ClampMin="0",ClampMax="2")) int32 ShallowWaterIslandsPerFloor = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water|Shallows") FVector2D ShallowBasinRadius = FVector2D(880,650);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water|Shallows", meta=(ClampMin="5",ClampMax="28")) float ShallowWaterDepth = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water|Shallows", meta=(ClampMin="160",ClampMax="360")) float ShallowFordHalfWidth = 240.f;
	/** Thin water uses normal/caustic interaction without deep-water vertex waves intersecting its bed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water|Shallows") TSoftObjectPtr<UMaterialInterface> ShallowWaterMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water") TSoftClassPtr<AActor> WaterActorClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water") TSoftObjectPtr<UFluidNinjaPresetAsset> WaterPreset;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water") TSoftObjectPtr<UMaterialInterface> WaterMaterial;
	/** Contact bones used by island water, independently of the demo BP's hand-only filter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water") TArray<FName> WaterContactBones={TEXT("foot_l"),TEXT("foot_r")};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water") TSoftObjectPtr<UMaterialInterface> WaterfallMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water") FVector2D PondRadius = FVector2D(520,400);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water", meta=(ClampMin="80",ClampMax="240")) float StreamHalfWidth = 120.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water", meta=(ClampMin="5",ClampMax="30")) float StreamDepth = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water", meta=(ClampMin="60",ClampMax="160")) float PondDepth = 100.f;
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Generation|WFC") void ResetIslandStylesToDefaults();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Floors", meta=(ClampMin="1", ClampMax="6")) int32 FloorCount = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Floors", meta=(ClampMin="4", ClampMax="8")) int32 MinIslandsPerFloor = 4;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Floors", meta=(ClampMin="4", ClampMax="8")) int32 MaxIslandsPerFloor = 6;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Floors", meta=(ClampMin="1800", ClampMax="6000")) float FloorHeight = 2600.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Floors", meta=(ClampMin="15", ClampMax="120")) float FloorRotationDegrees = 43.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Floors") FVector2D FloorOffset = FVector2D(-1700, 1000);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Floors", meta=(ClampMin="600", ClampMax="1800")) float IslandDepth = 1000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals", meta=(ClampMin="0.3", ClampMax="3")) float PortalCooldown = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance") bool bUsePortalPlatforms = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance") TSoftObjectPtr<UStaticMesh> PortalPlatformMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance") TSoftObjectPtr<UStaticMesh> PortalBeaconMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance") TSoftObjectPtr<UMaterialInterface> PortalStoneMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance") TSoftObjectPtr<UMaterialInterface> PortalRuneMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance") TSoftObjectPtr<UMaterialInterface> PortalBeamMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Feedback") TSoftObjectPtr<class USoundBase> PortalTravelSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Feedback") TSoftObjectPtr<class USoundBase> PortalReadySound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance", meta=(ClampMin="100",ClampMax="260")) float PortalPlatformRadius = 165.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance", meta=(ClampMin="8",ClampMax="40")) float PortalPlatformHeight = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Appearance", meta=(ClampMin="100",ClampMax="260")) float PortalBeaconHeight = 180.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Navigation", meta=(ClampMin="180",ClampMax="420")) float PortalInteractionRadius = 320.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Navigation", meta=(ClampMin="350",ClampMax="900")) float PortalPromptRadius = 560.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Navigation", meta=(ClampMin="1200",ClampMax="12000")) float PortalEdgeRange = 6500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Portals|Feedback", meta=(ClampMin="0.08",ClampMax="0.3")) float PortalTransitionSeconds = .12f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TSoftObjectPtr<UMaterialInterface> GroundMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TSoftObjectPtr<UMaterialInterface> CliffMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TSoftObjectPtr<UMaterialInterface> PathMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TSoftObjectPtr<UMaterialInterface> PortalMaterial;
	/** Duplicated per generated floor so vertically overlapping islands never share color pages. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|RVT") TSoftObjectPtr<URuntimeVirtualTexture> MeadowVirtualTexture;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TArray<TSoftObjectPtr<UStaticMesh>> GrassMeshes;
	/** Optional island-only variants keyed by the mesh's original material asset name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TMap<FName,TSoftObjectPtr<UMaterialInterface>> GrassMaterialOverrides;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TArray<TSoftObjectPtr<UStaticMesh>> TreeMeshes;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TArray<TSoftObjectPtr<UStaticMesh>> RockMeshes;
	/** When populated, replaces the legacy uniform RockMeshes scatter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Rocks", meta=(TitleProperty="SelectionId")) TArray<FAscendSkyRockEntry> RockPalette;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Rocks", meta=(ClampMin="0",ClampMax="8")) int32 LandmarkRocksPerIsland = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Rocks", meta=(ClampMin="0",ClampMax="8")) int32 CliffRocksPerIsland = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TArray<TSoftObjectPtr<UStaticMesh>> ShrubMeshes;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TArray<TSoftObjectPtr<UStaticMesh>> RuinMeshes;
	/** Wind/RVT-enabled ferns and broad groundcover, clustered at forest edges. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TArray<TSoftObjectPtr<UStaticMesh>> GroundCoverMeshes;
	/** Sparse clumps along water banks; never part of the general grass scatter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water|Reeds") TArray<TSoftObjectPtr<UStaticMesh>> ReedMeshes;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water|Reeds", meta=(ClampMin="0",ClampMax="60")) int32 ReedsPerWaterIsland = 18;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape|Water|Reeds") FVector2D ReedHeight = FVector2D(80,125);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") TArray<TSoftObjectPtr<UStaticMesh>> DeadwoodMeshes;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="0",ClampMax="400")) int32 GroundCoverPerIsland = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="0",ClampMax="20")) int32 DeadwoodPerIsland = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") FVector2D GroundCoverHeight = FVector2D(45,80);
	/** Empty uses the six built-in styles. Invalid/unsatisfiable custom sets fall back explicitly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generation|WFC") TArray<FAscendSkyIslandStyle> IslandStyles;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generation|WFC", meta=(ClampMin="256",ClampMax="100000")) int32 WFCSearchBudget = 20000;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="0", ClampMax="6000")) int32 GrassPerIsland = 600;
	/** Width independently tuned from blade height; retain broad painterly silhouettes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="0.5", ClampMax="2.5")) float GrassWidthScale = 1.35f;
	/** Small blades receive lighting; optionally cast shadows when their screen size warrants it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") bool bGrassCastShadows = false;
	/** Short meadow grass in the combat core; slightly taller around the island rim. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") FVector2D GrassCoreHeight = FVector2D(12, 22);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape") FVector2D GrassRimHeight = FVector2D(24, 42);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="0", ClampMax="1")) float GrassCoreDensity = .55f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="0", ClampMax="12")) int32 TreesPerIsland = 4;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="100", ClampMax="350")) float PathWidth = 220.f;
	/** Feather width for the integrated grass/earth material, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="10", ClampMax="200")) float PathBlendWidth = 95.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Landscape", meta=(ClampMin="250", ClampMax="800")) float TreeHeight = 520.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generation", meta=(ClampMin="6", ClampMax="40")) int32 MinRooms = 10;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generation", meta=(ClampMin="6", ClampMax="40")) int32 MaxRooms = 14;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generation", meta=(ClampMin="0", ClampMax="1")) float LoopChance = .18f;
	/** Fraction reserved for the start-to-boss spine before adding short side routes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generation", meta=(ClampMin="0.5", ClampMax="0.8")) float MainPathFraction = .65f;
	/** Extra links preserve the original BFS depths and never connect to the boss. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generation", meta=(ClampMin="0", ClampMax="4")) int32 MaxLoopEdges = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generation", meta=(ClampMin="0", ClampMax="5")) int32 EliteRooms = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="2800")) float RoomSize = 2800.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="3700")) float GridSpacing = 4500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="0", ClampMax="250")) float CenterJitter = 150.f;
	/** Every platform contains this unobstructed radius around its center. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="900")) float SafeCoreRadius = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="1", ClampMax="1.25")) float BossFootprintScale = 1.14f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="0", ClampMax="500")) float BridgeBendDistance = 320.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="500", ClampMax="1200")) float DoorWidth = 500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="100")) float FloorTileSize = 200.f;
	/** Human-scale parapets, independent of the source mesh's authored bounds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="60", ClampMax="180")) float WallHeight = 110.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="60", ClampMax="180")) float BridgeRailHeight = 110.f;
	/** Visible seal fits beneath the authored gate lintel; the invisible anti-jump guard is separate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="240", ClampMax="700")) float GateSealHeight = 320.f;
	/** Enter this far past the threshold before closing the room's gates. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Geometry", meta=(ClampMin="250", ClampMax="600")) float EntryInset = 350.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter") TSubclassOf<AAscendMonsterSpawner> SpawnerClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(TitleProperty="EncounterId")) TArray<FAscendSkyEncounter> Encounters;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="5", ClampMax="120")) float NavigationWaitSeconds = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="1", ClampMax="10")) int32 SpawnRetryCount = 5;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0", ClampMax="1")) float RestHealFraction = .35f;
	/** Finite props are generated once with the room, never when revisiting it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Resources") bool bSpawnSceneElementResources = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Resources") bool bSpawnRoomEnergyCrystal = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Resources", meta=(ClampMin="1", ClampMax="6")) int32 RoomBreakableRocks = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Resources", meta=(ClampMin="1", ClampMax="6")) float RockFragmentQuantity = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Resources", meta=(ClampMin="1", ClampMax="100")) float NaturalElementQuantity = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Resources", meta=(ClampMin="1", ClampMax="1000")) float WaterSurfaceQuantity = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Resources", meta=(ClampMin="0", ClampMax="12")) int32 RoomFuelTufts = 4;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Travel") FName MainCityMap = TEXT("/Game/Maps/StarterMap");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Travel") FName SkyCityMap = TEXT("/Game/Maps/SkyCity/L_SkyCity");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") bool bShowRunHUD = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UAscendFoliageFXProfile> FoliageFXProfile;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation", meta=(ClampMin="3000", ClampMax="20000")) float MinimapRange = 6500.f;
	/** Algorithm-first DevelopmentMap mode: actual polygon collision, simple neutral surfaces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Blockout") bool bUseDevelopmentBlockout = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Blockout") TSoftObjectPtr<UStaticMesh> BlockoutMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Blockout") TSoftObjectPtr<UMaterialInterface> BlockoutMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> FloorTileMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> BridgeMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> IslandMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> WallMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> GateMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> PillarMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> RockMeshA;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> RockMeshB;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> GrassMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> BushMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> TreeMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> CloudMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UStaticMesh> ObeliskMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Art") TSoftObjectPtr<UMaterialInterface> BarrierMaterial;
};
