#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/Journey/AscendJourneyTerrainDefinition.h"
#include "AscendJourneyTerrain.generated.h"

class UProceduralMeshComponent;
class UHierarchicalInstancedStaticMeshComponent;
class URuntimeVirtualTexture;

/** One fixed continuous chapter terrain; no teleport routing or enemy spawning. */
UCLASS(BlueprintType)
class PROJECTASCEND_API AAscendJourneyTerrain : public AActor
{
    GENERATED_BODY()
public:
    AAscendJourneyTerrain();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Journey Terrain") TObjectPtr<UAscendJourneyTerrainDefinition> Definition;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Journey Terrain") bool bPreviewInEditor = true;
    UFUNCTION(CallInEditor, BlueprintCallable, Category="Journey Terrain") bool BuildPreview();
    UFUNCTION(CallInEditor, BlueprintCallable, Category="Journey Terrain") void ClearPreview();
    /** Surface point at XY; returns the input unchanged when no terrain/bridge exists there. */
    UFUNCTION(BlueprintPure, Category="Journey Terrain") FVector GetGroundLocation(FVector WorldPoint) const;
    UFUNCTION(BlueprintPure, Category="Journey Terrain") bool FindGroundLocation(FVector WorldPoint, FVector& GroundPoint) const;
    UFUNCTION(BlueprintPure, Category="Journey Terrain") bool IsWalkableLocation(FVector WorldPoint) const;
    UFUNCTION(BlueprintPure, Category="Journey Terrain") TArray<FVector> GetMainPathWorld() const;
    UFUNCTION(BlueprintPure, Category="Journey Terrain") int32 GetVegetationInstanceCount() const;
    UFUNCTION(BlueprintPure, Category="Journey Terrain") int32 GetTerrainTriangleCount() const { return TriangleCount; }
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
private:
    struct FGroundCell
    {
        FVector4 Heights;
        FVector4 Boundary;
    };
    // Sparse, deterministic cells share their height interpolation with physics mesh generation.
    // Grass placement queries this cache instead of reevaluating every land patch per blade clump.
    TMap<FIntPoint,FGroundCell> GroundCells;
    float CachedGridSpacing = 0.f;
    bool LocalGround(FVector2D Point,float& Height,bool bIncludeBridge = true) const;
    bool InLand(FVector2D Point) const;
    float LandBoundaryDistance(FVector2D Point) const;
    bool InBridgeGap(FVector2D Point) const;
    float RoadHeight(FVector2D Point,float* Distance = nullptr) const;
    float LandHeight(FVector2D Point) const;
    float EffectiveGridSpacing() const;
    void BuildLand();
    void BuildBridges();
    void BuildRoads();
    void BuildScenery();
    void BuildTideEntry();
    void BuildGrassGroups();
    void BuildMeadowVirtualTexture(const TArray<FVector>& Vertices,const TArray<int32>& Indices,
        const TArray<FVector>& Normals,const TArray<FVector2D>& UVs,UMaterialInterface* Material);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Ground;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Cliffs;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Roads;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> BridgeCollision;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Atmosphere;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Water;
    UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Batches;
    UPROPERTY(Transient) TObjectPtr<UAscendSkyCityConfig> SharedVisualSource;
    UPROPERTY(Transient) TObjectPtr<URuntimeVirtualTexture> MeadowVirtualTexture;
    UPROPERTY(Transient) TArray<TObjectPtr<UActorComponent>> GeneratedVisualComponents;
    UPROPERTY(Transient) TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> GrassGroups;
    int32 TriangleCount = 0;
    bool bBuilt = false;
};
