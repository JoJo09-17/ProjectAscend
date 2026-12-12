#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendJourneyTerrainDefinition.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UAscendSkyCityConfig;

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyLandPatch
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName PatchId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D Center = FVector2D::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D HalfSize = FVector2D(9000,7000);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ElevationOffset = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Relief = 650.f;
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyTrail
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FVector> Points;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Width = 450.f;
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyBridge
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Start = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector End = FVector(3000,0,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Width = 1100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float RailHeight = 115.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float SupportDepth = 5200.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Sag = 90.f;
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyTerrainPalette
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> GroundMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> CliffMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> PathMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> WaterMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> WaterfallMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> CloudMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> BridgeMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> TreeMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> GrassMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> RockMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> HouseMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> WindmillMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> RuinMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> LampMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> PlatformMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> CloudMesh;
};

/** Fixed authored terrain, optionally sharing SkyCity's meadow presentation. Units are centimeters. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendJourneyTerrainDefinition : public UDataAsset
{
    GENERATED_BODY()
public:
    UAscendJourneyTerrainDefinition();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Route") bool bMirrorTideEntry = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Route") TArray<FVector> MainPath;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Route") float MainPathWidth = 600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Route") TArray<FAscendJourneyTrail> Branches;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain") TArray<FAscendJourneyLandPatch> LandPatches;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain") TArray<FAscendJourneyBridge> Bridges;
    /** Continuous valley relief independent of the route. Disabled preserves the authored highlands. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain|Basin") bool bUseBasinLandscape = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain|Basin", meta=(EditCondition="bUseBasinLandscape")) FVector2D BasinCenter = FVector2D(45000,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain|Basin", meta=(EditCondition="bUseBasinLandscape", ClampMin="10000", ClampMax="100000")) FVector2D BasinHalfSize = FVector2D(50000,37000);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain|Basin", meta=(EditCondition="bUseBasinLandscape", Units="cm")) float BasinFloorHeight = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain|Basin", meta=(EditCondition="bUseBasinLandscape", Units="cm")) float BasinRimHeight = 11000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain", meta=(ClampMin="200", ClampMax="1000")) float GridSpacing = 300.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain") float CliffDepth = 3500.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain") float CloudSeaHeight = -4800.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain") FVector2D DescentWellCenter = FVector2D(102000,5000);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain") float DescentWellRadius = 1600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Terrain") int32 Seed = 76217;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") FAscendJourneyTerrainPalette Palette;
    /** Reuse this area's meadow meshes, materials and grass proportions without copying their settings.
     *  Empty keeps the palette above; geometry, paths and other scenery remain local to this definition. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TSoftObjectPtr<UAscendSkyCityConfig> SkyCityVisualSource;
    /** Keep architecture out of the terrain art pass until its separate placement pass. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") bool bGenerateArchitecture = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Budget", meta=(ClampMin="0", ClampMax="256")) int32 TreeBudget = 120;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Budget", meta=(ClampMin="0", ClampMax="2500000")) int32 GrassBudget = 100000;
    /** Fill every plantable meadow cell, including distant hills. A limited budget is spread across the whole terrain. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vegetation") bool bFullTerrainGrassCoverage = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vegetation", meta=(ClampMin="80", ClampMax="500")) float GrassSpacing = 125.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vegetation", meta=(ClampMin="20", ClampMax="180")) float GrassHeight = 65.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vegetation", meta=(EditCondition="!bFullTerrainGrassCoverage", ClampMin="1000", ClampMax="12000")) float GrassCoverageWidth = 4000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Budget", meta=(ClampMin="0", ClampMax="512")) int32 RockBudget = 140;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Budget") float GrassCullDistance = 6500.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Budget") float PropCullDistance = 65000.f;
    UFUNCTION(BlueprintPure, Category="Journey Terrain") bool IsValidDefinition() const;
    UFUNCTION(BlueprintPure, Category="Journey Terrain") float GetMainPathLength() const;
};
