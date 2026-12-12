// Orchestrates the PBF slime: fixed-step simulation, surface reconstruction,
// split/merge control and rendering (procedural mesh + instanced bubbles).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SlimeEffects.h"
#include "SlimeMarchingCubes.h"
#include "SlimeReconstruction.h"
#include "SlimeSimulation.h"
#include "SlimeSimulationComponent.generated.h"

class UProceduralMeshComponent;
class UPrimitiveComponent;
class AActor;
class UAscendSlimeSurfaceComponent;
class FSlimeGPUBackend;
struct FSlimeGPUCommand;

USTRUCT(BlueprintType)
struct FSlimeFragmentState
{
	GENERATED_BODY()
	/** Connectivity index for this snapshot; may change when topology changes. */
	UPROPERTY(BlueprintReadOnly) int32 Id = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly) int32 ParticleCount = 0;
	UPROPERTY(BlueprintReadOnly) FVector Center = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) FVector BoundsMin = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) FVector BoundsMax = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) FVector Velocity = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) bool bControlled = false;
};

UCLASS(ClassGroup=(Slime), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API USlimeSimulationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USlimeSimulationComponent();
	/** Compact jump anticipation without the fluid-spreading/puddle mode. */
	void SetHopCompression(bool bCompressed) { bHopCompressed = bCompressed; }

	// ---- Tunables ----
	/** Initial count only; resetting a fused body preserves its accumulated mass. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="128", ClampMax="8192"))
	int32 InitialParticleCount = SlimePBF::NumParticles;

	/** GPU PBF and surface generation. Unsupported rendering hardware uses the CPU implementation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|GPU")
	bool bUseGPU = true;

	UFUNCTION(BlueprintPure, Category="Slime|GPU")
	bool IsGPUActive() const { return bGPUActive; }

	/** Backend counters and asynchronous observation age, for performance captures and regression checks. */
	UFUNCTION(BlueprintPure, Category="Slime|GPU")
	FString GetGPUStatistics() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="1"))
	float SimScale = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="-10", ClampMax="10"))
	float Gravity = -5.0f;

	/** Shear viscosity — Unity scene uses ~10; higher = soft sticky jelly, lower = watery fluid */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0", ClampMax="100"))
	float ViscosityStrength = 12.0f;

	/** Cohesion force pulling particles to their blob controller (Unity scene ~30; higher = firmer jelly) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0.1", ClampMax="100"))
	float Concentration = 32.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0", ClampMax="100"))
	float SpreadConcentration = 4.0f;

	/** Dome height above the sim floor for the player blob (sim units ≈ world cm / SimScale) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0.5", ClampMax="10"))
	float RestHeight = 3.2f;

	/** Upward restore strength keeping the dome from collapsing into a puddle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0", ClampMax="50"))
	float UpwardRestore = 14.0f;

	/** Radial outward push while spreading (E), sim units/s^2 — makes the puddle flow flat like mud */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0", ClampMax="50"))
	float SpreadPushStrength = 3.5f;

	/** Max horizontal puddle radius while holding E (world cm). ~2m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="50", ClampMax="500"))
	float MaxSpreadRadiusWorld = 200.0f;

	/** Soft reform time after releasing E (seconds) — no explosive upward restore */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0.2", ClampMax="4"))
	float SpreadRecoverDuration = 1.4f;

	/** Soft ceiling relative to the capsule/core (world cm). Moves with jumps — not a world-floor clamp. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="50", ClampMax="500"))
	float MaxBodyHeightWorld = 200.0f;

	/** Min world fall speed (cm/s) for a landing to visibly squash the body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0"))
	float LandingSquashMinSpeed = 320.0f;

	/** Outward splash strength per unit of impact speed on landing (keep mild for soft-body feel) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0", ClampMax="2"))
	float LandingSquashStrength = 0.06f;

	/** Soft reform time after a landing squash (no splash) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0", ClampMax="6"))
	float LandingSettleDuration = 2.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0.05", ClampMax="0.9"))
	float CoreFraction = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Sim", meta=(ClampMin="0", ClampMax="1"))
	float CoreImpulseResistance = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Surface", meta=(ClampMin="0.05", ClampMax="5"))
	float Threshold = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Surface")
	bool bUseAnisotropic = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Surface")
	bool bFlipWinding = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="0"))
	float MergeDelay = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="0"))
	float SplitStunTime = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="2", ClampMax="16"))
	int32 MaxSplitPieces = 10;

	/** Optional combined-particle budget. Zero means no project budget; failed absorption changes neither body. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fusion", meta=(ClampMin="0"))
	int32 MaxFusionParticles = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="1"))
	int32 MinFragmentCells = 40;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="0"))
	float SplitCooldown = 1.0f;

	/** Cut-plane half-width in world cm — particles farther from the plane get weaker separation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="1"))
	float CutPlaneWidth = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="0.1"))
	float RecallDuration = 5.0f;

	/** Guaranteed absorb window while holding F — all fragments home within this many seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="1", ClampMax="30"))
	float RecallMaxTime = 5.0f;

	/** Minimum pull speed while holding F (sim units); actual speed scales with distance / time left */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="0.1"))
	float RecallSpeed = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="0.1"))
	float RecallConcentration = 48.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|SplitMerge", meta=(ClampMin="0.1"))
	float MergeRadius = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Collision", meta=(ClampMin="0", ClampMax="1"))
	float ColliderFriction = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Collision", meta=(ClampMin="1", ClampMax="128"))
	int32 MaxWorldColliders = 48;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Rendering")
	TObjectPtr<UMaterialInterface> SlimeMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Rendering")
	bool bCastShadow = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Debug")
	bool bDrawDebugComponents = false;

	// ---- Runtime API ----

	/** Surface vertices use world coordinates; the mesh must have an absolute identity transform. */
	void SetRenderComponents(UProceduralMeshComponent* InMesh);

	/** (Re)load and apply the slime material to the surface mesh. */
	void ApplyRenderMaterials();
	/** The mesh that actually displays this body, including the GPU backend. */
	UFUNCTION(BlueprintPure, Category="Slime|Presentation")
	class UMeshComponent* GetRenderedSurface() const;
	/** Per-instance effects share one MID across the CPU/GPU surfaces without changing the authored material. */
	void SetRenderMaterialOverride(class UMaterialInterface* Material);
	/** Select the struck connected body; returns its new material/vertex token. */
	UFUNCTION(BlueprintCallable, Category="Slime|Presentation")
	int32 SelectHitFlashTarget(FVector WorldPoint, float WorldRadius);

	void SetCoreState(const FVector& WorldPos, const FVector& WorldVelocity);

	/** Current visible pieces and their physical motion, in world coordinates. */
	UFUNCTION(BlueprintPure, Category="Slime|Fragments")
	TArray<FSlimeFragmentState> GetFragmentStates() const;

	void GetHitProxyWorldBounds(TArray<FBox>& OutBounds) const;
	bool ResolveHitPoint(const FVector& WorldPoint, FVector& OutPoint) const;
	FSimpleMulticastDelegate OnHitGeometryUpdated;

	/** Transfer a live body's particles without moving them in world space. The donor is consumed only on success. */
	UFUNCTION(BlueprintCallable, Category="Slime|Fusion")
	bool AbsorbSimulation(USlimeSimulationComponent* Other);

	/** Actual visual particles; dedicated servers deliberately allocate none. */
	UFUNCTION(BlueprintPure, Category="Slime|Fusion")
	int32 GetSimulationParticleCount() const { return bGPUActive ? MassParticleCount : Sim.Particles.Num(); }

	/** World-space linear volume scale relative to this component's initial body. */
	UFUNCTION(BlueprintPure, Category="Slime|Fusion")
	float GetSimulationVolumeScale() const;

	UFUNCTION(BlueprintCallable, Category="Slime")
	void RequestMerge();

	/** Hold-to-absorb: while true, fragments are slowly pulled back (same pattern as SetSpread). */
	UFUNCTION(BlueprintCallable, Category="Slime")
	void SetRecalling(bool bInRecall);

	UFUNCTION(BlueprintCallable, Category="Slime")
	void SetSpread(bool bInSpread);

	/** Squash-and-recover splat when the character lands from a fall. */
	UFUNCTION(BlueprintCallable, Category="Slime")
	void ApplyLandingSquash(float WorldImpactSpeed);

	/** Physical hit. GPU returns 1 when queued; CPU returns affected particles. Radius is cm, speed is cm/s. */
	UFUNCTION(BlueprintCallable, Category="Slime")
	int32 ApplyHitImpulse(const FVector& WorldHitPos, const FVector& WorldHitDir, float WorldRadius, float WorldSpeed);

	/** Cut-plane split from a contact point along HitDir into cohesive fragments. */
	UFUNCTION(BlueprintCallable, Category="Slime")
	void ApplyCutSplit(const FVector& WorldHitPos, const FVector& WorldHitDir, float WorldRadius, float Strength);

	/** @deprecated Prefer ApplyCutSplit — kept as a thin wrapper. */
	UFUNCTION(BlueprintCallable, Category="Slime")
	void ApplySplitImpulse(const FVector& WorldPos, const FVector& WorldDir, float WorldRadius, float Strength);

	UFUNCTION(BlueprintPure, Category="Slime")
	bool CanSplit() const;

	UFUNCTION(BlueprintPure, Category="Slime")
	int32 GetBlobCount() const { return bGPUActive ? GPUFragments.Num() : Effects.Components.Num(); }

	UFUNCTION(BlueprintPure, Category="Slime")
	bool IsRecalling() const { return RecallRemaining > 0.0f; }

	/** True when there are still detached fragments / stragglers worth absorbing. */
	UFUNCTION(BlueprintPure, Category="Slime")
	bool HasFragmentsToAbsorb() const;

	UFUNCTION(BlueprintPure, Category="Slime")
	FVector GetControlledCenterWorld() const;

	/** True when another chunk can still be launched (Q ability). */
	UFUNCTION(BlueprintPure, Category="Slime")
	bool CanLaunch() const;

	/** Eject a fraction of the controlled blob with the given world velocity. */
	UFUNCTION(BlueprintCallable, Category="Slime")
	bool LaunchChunk(const FVector& WorldVelocity, float Fraction = 0.2f);

	/** How many Q-launched ballistic particles currently exist. */
	UFUNCTION(BlueprintPure, Category="Slime")
	int32 GetBallisticParticleCount() const;

	/**
	 * Consume Q-launched ballistic particles inside a world sphere.
	 * Particles snap quietly into the main body (mass conserved) and return how many were taken.
	 */
	UFUNCTION(BlueprintCallable, Category="Slime")
	int32 ConsumeBallisticInSphere(FVector WorldCenter, float WorldRadius);

	/** True if any ballistic particle is inside the world sphere. */
	UFUNCTION(BlueprintPure, Category="Slime")
	bool HasBallisticInSphere(FVector WorldCenter, float WorldRadius) const;

	/**
	 * Force a cut-plane split (used by cut volumes). Ignores movement speed; optionally ignores cooldown.
	 */
	UFUNCTION(BlueprintCallable, Category="Slime")
	void ForceCutSplit(const FVector& WorldHitPos, const FVector& WorldHitDir, float WorldRadius, float Strength, bool bIgnoreCooldown = true);

	/** Rebuild the slime to the initial dome at the current capsule (R key). */
	UFUNCTION(BlueprintCallable, Category="Slime")
	void ResetSimulationToInitial();

	FVector SimToWorld(const FVector3f& Sim) const;
	FVector3f WorldToSim(const FVector& World) const;
	FVector3f WorldToSimVector(const FVector& World) const;
	FVector3f WorldToSimDirection(const FVector& WorldDir) const;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Activate(bool bReset = false) override;
	virtual void Deactivate() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	/** Call after in-place UpdateMeshSection edits that preserve bounds. Recreated collision or transforms invalidate automatically. */
	UFUNCTION(BlueprintCallable, Category="Slime|Collision")
	static void InvalidateProceduralTerrainCache(UProceduralMeshComponent* Terrain);

private:
	friend class FAscendSlimeHitImpulseTest;
	friend class FAscendSlimeCombatTest;
	friend class FAscendSlimeFusionSimulationTest;
	friend class FAscendSlimeFragmentTest;
	friend class FAscendSlimeHitRoutingTest;
	friend class FAscendSlimeGPULifecycleTest;
	friend class FAscendSlimeGPUControllerParityTest;
	friend class FAscendSlimeTerrainCollisionTest;
	friend class FAscendSlimeFlashIsolationTest;
	bool bHopCompressed = false;
	bool bGPUActive = false;
	int32 GPUBallisticCount = 0;
	int32 GPUControlledParticleCount = 0;
	float GPUCoreExtent = 2.f;
	TArray<FBox> GPUBallisticBounds;
	FString GPUFallbackReason;
	TSharedPtr<FSlimeGPUBackend, ESPMode::ThreadSafe> GPUBackend;
	UPROPERTY(Transient)
	TObjectPtr<UAscendSlimeSurfaceComponent> GPUSurface;
	TArray<FSlimeFragmentState> GPUFragments;
	uint64 GPURevision = 0;
	uint64 GPUCompletedRevision = 0;
	uint64 GPUResumeRevision = 0;
	uint64 CPUSolverSteps = 0;
	double GPUSnapshotTime = 0.0;
	bool InitializeGPU();
	void StopGPU();
	void TickGPU(float DeltaTime);
	void PollGPU();
	void QueueGPUCommand(const FSlimeGPUCommand& Command);
	bool AbsorbGPU(USlimeSimulationComponent* Other, float CombinedScale);
	SlimePBF::FController BuildGPUMainController() const;

	FSlimeSimulation Sim;
	FSlimeReconstruction Recon;
	FSlimeMarchingCubes MarchingCubes;
	FSlimeEffects Effects;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> MeshComponent;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> RenderMaterialOverride;

	FVector SimOrigin = FVector::ZeroVector;
	FVector3f CoreSimPos = FVector3f::ZeroVector;
	FVector3f CoreSimVel = FVector3f::ZeroVector;
	int32 ControlledComponentIndex = 0;

	float TimeAccumulator = 0.0f;
	float StunRemaining = 0.0f;
	float SpreadRecoverRemaining = 0.0f;
	float LandingSettleRemaining = 0.0f;
	float HitImpulseRemaining = 0.0f;
	float SplitElapsed = 0.0f;
	float SplitCooldownRemaining = 0.0f;
	float RecallRemaining = 0.0f;
	float RecallElapsed = 0.0f;
	float WrigglePhase = 0.0f;
	bool bWasSplit = false;
	bool bRecallHeld = false;
	bool bSpread = false;
	bool bSimulationInitialized = false;
	bool bFusionGathering = false;
	bool bConsumedByFusion = false;
	int32 MassParticleCount = SlimePBF::NumParticles;
	float InitialSimScale = 0.0f;
	uint32 FrameSeed = 0;
	uint32 HitFlashToken = 0;

	TWeakObjectPtr<UPrimitiveComponent> FloorComponent;
	uint32 TerrainCacheBuildCount = 0;

	TArray<FVector3f> MCVertices;
	TArray<FVector3f> MCNormals;
	TArray<FVector> MeshVertices;
	TArray<FVector> MeshNormals;
	TArray<int32> MeshIndices;

	void FixedStep();
	void UpdateSimFloor();
	int32 PickControlledComponent() const;
	void BuildControllers();
	void UpdateParticleOwnership();
	void GatherWorldColliders();
	void AddProceduralTerrainColliders(UProceduralMeshComponent* Terrain, const TArray<FBox>& QueryBounds);
	void UpdateSurfaceMesh();
	void ApplyRecallForces();
	bool AreFragmentsMerged() const;
	void SnapFragmentsHome();
	float GetEffectiveConcentration() const;
	float GetMassLinearScale() const;
	float GetBodyRestHeight() const;

	void AddBoxCollider(const FTransform& WorldXform, const FVector& LocalCenter, const FVector& HalfExtent);
	void AddSphereCollider(const FVector& WorldCenter, float WorldRadius);
	void AddCapsuleCollider(const FTransform& WorldXform, const FVector& LocalCenter, float WorldRadius, float WorldHalfHeight);
	void AddConvexCollider(const FTransform& WorldXform, const TArray<FPlane>& WorldPlanes, const FBox& WorldBounds, bool bSurfaceOnly = false);
	void FinalizeColliderAabb(SlimePBF::FSimCollider& Col);
};
