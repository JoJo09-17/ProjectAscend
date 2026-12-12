#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/SkyCity/AscendSkyCityLayout.h"
#include "World/SkyCity/AscendSkyCityParticleSurface.h"
#include "AscendSkyCityDungeon.generated.h"

class UInstancedStaticMeshComponent;
class UBoxComponent;
class UStaticMeshComponent;
class AAscendSkyCityPortal;
class UAscendSkyCityHUD;
class AAscendCharacterBase;
class AAscendEnemyCharacter;
class APawn;
class URuntimeVirtualTexture;
class UAscendRoguelikeRunComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAscendSkyRoomChanged, int32, RoomId);

/** Generates a connected island dungeon, then owns one live room encounter at a time. */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendSkyCityDungeon : public AActor
{
	GENERATED_BODY()
public:
	AAscendSkyCityDungeon();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky City") TObjectPtr<UAscendSkyCityConfig> Config;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Run|Build") TObjectPtr<UAscendRoguelikeRunComponent> RoguelikeRun;
	/** 0 rolls a new seed on entering this world. A nonzero value reproduces a run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky City") int32 SeedOverride = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Run") int32 RunSeed = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Run") int32 CurrentRoomId = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Run") TArray<FAscendSkyRoom> Rooms;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Run") FString EncounterMessage;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Run") bool bRunComplete = false;
	UPROPERTY(BlueprintAssignable, Category="Run") FAscendSkyRoomChanged OnRoomEntered;
	UPROPERTY(BlueprintAssignable, Category="Run") FAscendSkyRoomChanged OnRoomCleared;
	/** Rebuilds geometry only in editor worlds; no monsters are spawned. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Sky City") void BuildPreview();
	UFUNCTION(BlueprintCallable, Category="Run") void StartNewRun(int32 Seed = 0);
	UFUNCTION(BlueprintCallable, Category="Run") void RetryCurrentEncounter();
	UFUNCTION(BlueprintCallable, Category="Run") void ReturnToMainCity();
	UFUNCTION(BlueprintPure, Category="Run") int32 GetAliveEnemyCount() const;
	UFUNCTION(BlueprintPure, Category="Run") int32 GetClearedRoomCount() const;
	UFUNCTION(BlueprintPure, Category="Run") FVector GetRoomWorldLocation(int32 RoomId) const;
	UFUNCTION(BlueprintPure, Category="Landscape") FVector GetRoomSurfaceLocation(int32 RoomId,FVector2D LocalPoint) const;
	UFUNCTION(BlueprintPure, Category="Landscape") FVector GetRoomClearingLocation(int32 RoomId) const;
	/** Legacy compatibility: always empty. Use GetPortalWorldLocation for portal destinations. */
	UFUNCTION(BlueprintPure, Category="Run") TArray<FVector> GetConnectionPath(int32 A, int32 B) const;
	UFUNCTION(BlueprintPure, Category="Run") bool AreCurrentDoorsLocked() const;
	UFUNCTION(BlueprintPure, Category="Run") bool ValidateLayout(FString& Error) const;
	/** Test helper; refuses to leave a live locked battle and never clears enemies. */
	UFUNCTION(BlueprintCallable, Category="Sky City|Debug") bool DebugVisitRoom(int32 RoomId);
	UFUNCTION(BlueprintPure, Category="Sky City|Debug") FString GetRunSummary() const;
	UFUNCTION(BlueprintPure, Category="Run") FText GetCurrentRoomTitle() const;
	UFUNCTION(BlueprintPure, Category="Run") bool CanUseIslandPortal(int32 SourceRoom, int32 TargetRoom) const;
	UFUNCTION(BlueprintCallable, Category="Run") bool TravelThroughIslandPortal(int32 SourceRoom, int32 TargetRoom);
	UFUNCTION(BlueprintPure, Category="Run") bool IsFloorExplored(int32 FloorIndex) const;
	UFUNCTION(BlueprintPure, Category="Run") FVector GetPortalWorldLocation(int32 SourceRoom, int32 TargetRoom) const;
	bool CanUseReturnPortal(int32 SourceRoom) const;
	FName GetReturnMap() const { return ReturnMap; }
	/** Stop encounter/result callbacks before a Journey return fade starts. */
	void PrepareForJourneyDeparture();
	/** Per-room procedural terrain for GPU foliage particles; never combines stacked floors. */
	const FAscendSkyParticleSurface* GetParticleSurface(int32 RoomId) const;
	const TArray<FAscendSkyParticleSurface>& GetParticleSurfaces() const { return ParticleSurfaces; }

private:
	friend class FAscendSkyCityPortalRulesTest;
	void ClearGeneratedContent();
	void BuildGeometry();
	void BuildBlockoutGeometry();
	void BuildComposedGeometry();
	void CreateGardenWater(const FAscendSkyRoom& Room,const TArray<FVector>& Vertices,const TArray<int32>& Indices);
	TArray<URuntimeVirtualTexture*> CreateMeadowVirtualTextures();
	void CreateMeadowVirtualTextureWriter(const TArray<FVector>& Vertices, const TArray<int32>& Indices, UMaterialInterface* Material, URuntimeVirtualTexture* VirtualTexture, int32 FloorIndex,const FAscendSkyRoom* SurfaceRoom=nullptr);
	void CreateCollisionMesh(const TArray<FVector>& Vertices, const TArray<int32>& Indices, UMaterialInterface* Material, bool bCollision = true,const FAscendSkyRoom* SurfaceRoom=nullptr,const TArray<FVector2D>* AuthoredUVs=nullptr);
	void CreateIslandPortals();
	void CreateSceneElementResources();
	void ClearSceneElementResources();
	bool IsInsideRoom(int32 RoomId, const FVector& WorldPoint, float Inset = 0.f) const;
	float GetRoomCoreRadius(int32 RoomId) const;
	FVector GetSafeRoomLocation(int32 RoomId, const FVector2D& PreferredOffset, float Inset, float Height = 150.f) const;
	void ToggleExpandedMap();
	void ToggleBuildView();
	UInstancedStaticMeshComponent* CreateMeshGroup(UStaticMesh* Mesh, bool bCollision, bool bCull = false);
	void AddMesh(UInstancedStaticMeshComponent* Group, const FVector& Location, const FVector& Scale, float Yaw = 0.f);
	void AddPerimeterCollision(const FVector& Center, const FVector& Extent, float Yaw);
	void SetRoomLocked(int32 RoomId, bool bLocked);
	void EnterRoom(int32 RoomId);
	void TryStartEncounter();
	void FinishCurrentRoom();
	void FailCurrentRoom(const FString& Reason);
	void DiscoverRoom(int32 RoomId);
	void RecoverPawn(class APawn* Pawn, const FVector& Location);
	void CreateReturnPortal(int32 RoomId, bool bBossPortal);
	bool IsRoomNavigationReady(int32 RoomId) const;
	float EffectiveRoomSize() const;
	UFUNCTION() void HandleMonsterSpawned(AAscendEnemyCharacter* Monster, AActor* Spawner);
	UFUNCTION() void HandleMonsterDied(AAscendCharacterBase* Victim);

	UPROPERTY(Transient) TArray<TObjectPtr<UActorComponent>> GeneratedComponents;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Landscape", meta=(AllowPrivateAccess="true")) TArray<FAscendSkyParticleSurface> ParticleSurfaces;
	UPROPERTY(Transient) TObjectPtr<AAscendMonsterSpawner> ActiveSpawner;
	UPROPERTY(Transient) TArray<TObjectPtr<AAscendEnemyCharacter>> EncounterEnemies;
	UPROPERTY(Transient) TArray<TObjectPtr<AAscendSkyCityPortal>> ReturnPortals;
	UPROPERTY(Transient) TArray<TObjectPtr<AAscendSkyCityPortal>> IslandPortals;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> GardenWaterActors;
	TArray<FVector> SceneFuelPositions;
	UPROPERTY(Transient) TObjectPtr<UAscendSkyCityHUD> RunHUD;
	TWeakObjectPtr<APawn> TrackedPawn;
	FName ReturnMap;
	FVector SafePlayerLocation = FVector::ZeroVector;
	float RoomPrepareStarted = 0.f;
	float NextSpawnAttempt = 0.f;
	float DeathReturnAt = 0.f;
	float NextPortalUseAt = 0.f;
	int32 SpawnAttempts = 0;
	int32 LockedRoomId = INDEX_NONE;
	bool bRuntimeReady = false;
	bool bInputBound = false;
	bool bTravelRequested = false;
};
