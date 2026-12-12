#pragma once

#include "CoreMinimal.h"
#include "World/SkyCity/AscendSkyCityConfig.h"
#include "AscendSkyCityLayout.generated.h"

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendSkyGardenPath
{
	GENERATED_BODY()
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FVector2D> Points;
};

/** One independent island. Neighbours and GatePoints share variable portal-slot indices. */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendSkyRoom
{
	GENERATED_BODY()
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Id = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 FloorIndex = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float Elevation = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bFloorEntry = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bFloorExit = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FIntPoint Cell = FIntPoint::ZeroValue;
	/** Dungeon-local centimeters. Cell is a legacy debug address, not a physical grid. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector2D PlanarCenter = FVector2D::ZeroVector;
	/** Counterclockwise, star-shaped polygon in centimeters relative to PlanarCenter. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FVector2D> Footprint;
	/** Portal pads inside the footprint, in DUNGEON-LOCAL centimeters, one per Neighbour. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FVector2D> GatePoints;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 FootprintVariant = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) EAscendSkyIslandTheme Theme = EAscendSkyIslandTheme::Meadow;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 StyleIndex = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bUsedDefaultStyles = true;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 WFCBacktracks = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float SilhouetteAngle = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float SafeCoreRadius = 900.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float PassageWidth = 500.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float BridgeBendDistance = 320.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bMainPath = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<int32> Neighbours;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) EAscendSkyRoomKind Kind = EAscendSkyRoomKind::Combat;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) EAscendSkyRoomState State = EAscendSkyRoomState::Unvisited;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 DistanceFromStart = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 EncounterIndex = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 EncounterSeed = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bDiscovered = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bVisited = false;
	/** All composition points are ROOM-local centimeters. Tier elevation remains separate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bComposed = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector2D ClearingCenter = FVector2D::ZeroVector;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector2D MainSceneryAnchor = FVector2D::ZeroVector;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FVector2D> CompanionAnchors;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FAscendSkyGardenPath> GardenPaths;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<int32> RockSpecies;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector2D ViewBack = FVector2D(1,0);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float RollingHeight = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float TerraceHeight = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bWaterGarden = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) EAscendSkyWaterTerrain WaterTerrain = EAscendSkyWaterTerrain::DeepPond;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector2D PondCenter = FVector2D::ZeroVector;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector2D PondRadii = FVector2D(520,400);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float WaterLevel = 85.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float PondDepth = 100.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float StreamWidth = 120.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float StreamDepth = 18.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FVector2D> StreamPoints;
};

/** Pure deterministic graph generator, independently testable without a world or navigation. */
struct PROJECTASCEND_API FAscendSkyCityLayout
{
	static FIntPoint Direction(int32 DirectionIndex);
	static TArray<FAscendSkyRoom> Generate(const UAscendSkyCityConfig& Config, int32 Seed);
	static TArray<FAscendSkyIslandStyle> DefaultStyles();
	static FAscendSkyIslandStyle GetStyle(const UAscendSkyCityConfig& Config, const FAscendSkyRoom& Room);
	static bool Validate(const TArray<FAscendSkyRoom>& Rooms, FString& OutError);
	/** LocalPoint is relative to the ROOM center. Inset requires distance from every boundary edge. */
	static bool ContainsPoint(const FAscendSkyRoom& Room, const FVector2D& LocalPoint, float Inset = 0.f);
	/** Legacy compatibility: independent islands have no walkable connecting path; always empty. */
	static TArray<FVector2D> GetBridgePolyline(const TArray<FAscendSkyRoom>& Rooms, int32 A, int32 B);
};
