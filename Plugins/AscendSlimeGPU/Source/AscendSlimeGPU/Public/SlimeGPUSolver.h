#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "RenderGraphResources.h"

class FRHIGPUBufferReadback;

/** Simulation coordinates are Y-up. All packed structures match SlimeSolverCommon.ush. */
struct alignas(16) FSlimeGPUParticle
{
	FVector4f PositionBallistic = FVector4f(0, 0, 0, 0);
	FVector4f VelocityHitResponse = FVector4f(0, 0, 0, 0);
	/** X: group ID (UINT_MAX unowned), Y: flags (core/flash anchor/follows-main), Z: identity, W: hit token. */
	FUintVector4 Metadata = FUintVector4(0, 0, 0, 0);
};
static_assert(sizeof(FSlimeGPUParticle) == 48);

enum ESlimeGPUControllerFlags : uint32
{
	SlimeController_Player = 1u << 0,
	SlimeController_StrongVelocityMatch = 1u << 1,
	SlimeController_Puddle = 1u << 2,
	SlimeController_Airborne = 1u << 3,
	SlimeController_GentleRecover = 1u << 4,
	SlimeController_UnlimitedSpeed = 1u << 5,
	/** Center and velocity come from GPU particle reductions, for independent fragments. */
	SlimeController_ParticleDriven = 1u << 6,
};

struct alignas(16) FSlimeGPUController
{
	FVector4f CenterRadius = FVector4f(0, 0, 0, 1);
	FVector4f VelocityConcentration = FVector4f(0, 0, 0, 10);
	/** Grip radius, upward restore, wriggle amplitude, wriggle phase. */
	FVector4f GripRestoreWriggle = FVector4f(10, 0, 0, 0);
	/** Spread push, maximum spread radius, reserved, reserved. */
	FVector4f Spread = FVector4f(0, 0, 0, 0);
	FUintVector4 Flags = FUintVector4(0, 0, 0, 0);
};
static_assert(sizeof(FSlimeGPUController) == 80);

struct alignas(16) FSlimeGPUCollider
{
	FVector4f CenterRadius = FVector4f(0, 0, 0, 0);
	FVector4f Axis0HalfHeight = FVector4f(1, 0, 0, 0);
	FVector4f Axis1 = FVector4f(0, 1, 0, 0);
	FVector4f Axis2 = FVector4f(0, 0, 1, 0);
	FVector4f Extent = FVector4f(0, 0, 0, 0);
	FVector4f BoundsMin = FVector4f(0, 0, 0, 0);
	FVector4f BoundsMax = FVector4f(0, 0, 0, 0);
	/** Type: box=0/sphere=1/capsule=2/convex=3; plane start; plane count; flags (bit 0: terrain top only). */
	FUintVector4 Metadata = FUintVector4(0, 0, 0, 0);
};
static_assert(sizeof(FSlimeGPUCollider) == 128);

enum class ESlimeGPUCommand : uint32
{
	HitImpulse,
	Cut,
	Rebase,
	AssignGroup,
	Launch,
	Landing,
	Recall,
	RecallSnap,
	ConsumeBallistic,
	SpreadEnter,
	SpreadExit,
	SelectHitFlash,
};

/** Small ordered commands; never replace the GPU state with last frame's CPU snapshot. */
struct alignas(16) FSlimeGPUCommand
{
	/** Center and radius in simulation units. Rebase uses xyz as a translation. */
	FVector4f PointRadius = FVector4f(0, 0, 0, 0);
	/** Unit direction and strength in simulation units per solver second. */
	FVector4f DirectionStrength = FVector4f(1, 0, 0, 0);
	/** Hit: response/core/upward ratio/shear. Cut: response/half gap/upward speed/core multiplier.
	 * Launch: ballistic seconds/detach distance/radial separation/fraction. Landing: floor Y.
	 * Recall/Snap: seconds remaining/rest height/floor Y/position interpolation alpha.
	 * ConsumeBallistic: rest height/floor Y/home X/home Z. */
	FVector4f Extra = FVector4f(.72f, .35f, .12f, .18f);
	/** Command type, target group (UINT_MAX selects nearest), new group, options. */
	FUintVector4 Metadata = FUintVector4(0, MAX_uint32, 0, 0);
};
static_assert(sizeof(FSlimeGPUCommand) == 64);

/** A compact per-group observation; the final element is the total-body observation. */
struct alignas(16) FSlimeGPUGroupSummary
{
	FVector4f CenterCount = FVector4f(0, 0, 0, 0);
	FVector4f VelocityCoreCount = FVector4f(0, 0, 0, 0);
	/** Total-body record W is the farthest particle from the current main controller during fusion. */
	FVector4f BoundsMin = FVector4f(0, 0, 0, 0);
	FVector4f BoundsMax = FVector4f(0, 0, 0, 0);
};
static_assert(sizeof(FSlimeGPUGroupSummary) == 64);

struct FSlimeGPUFrameInput
{
	TArray<FSlimeGPUController> Controllers;
	TArray<FSlimeGPUCollider> Colliders;
	/** Plane xyz = normal; w = distance. */
	TArray<FVector4f> ConvexPlanes;
	TArray<FSlimeGPUCommand> Commands;
	uint32 SubstepCount = 0;
	int32 PlayerControllerIndex = 0;
	float FixedDeltaTime = .02f;
	float PredictStep = .02f;
	float Gravity = -5.f;
	float ViscosityStrength = 12.f;
	float FloorY = 1.f;
	float BodyCeilingY = 20.f;
	float ColliderFriction = .3f;
	float MaxParticleSpeed = 36.f;
	bool bDisableFlatFloorClamp = false;
	bool bSkipWorldCollision = false;
	/** Fusion attraction uses the main template without corrupting visible particle group IDs. */
	bool bForceAllToMain = false;
	/** Recompute fusion grip from all GPU particles; recall keeps its explicit long-range grip. */
	bool bFusionGathering = false;
	/** Optional previous GPU CCA output, uint[1]. No CPU group index is needed. */
	FRDGBufferRef ControlledGroup = nullptr;
	/** Continuous post-landing upward clamp, applied only to controlled non-hit particles. */
	bool bLandingSettle = false;
	/** GPU-derived group summaries can be requested at a gameplay rate such as 10 Hz. */
	bool bRequestSummaryReadback = false;
	/** Explicit debugging/validation only; production does not read every particle every frame. */
	bool bRequestParticleReadback = false;
	uint64 Revision = 0;
};

struct FSlimeGPUReadback
{
	uint64 Revision = 0;
	uint32 ParticleCount = 0;
	TArray<FSlimeGPUGroupSummary> Groups;
	TArray<FSlimeGPUParticle> DebugParticles;
};

/**
 * Render-thread-owned persistent PBF solver. Ordered updates within the same RDG
 * graph consume the previous update's output. The final buffer feeds reconstruction. The object
 * must remain alive through graph execution and until pending readbacks are retired.
 * No method flushes rendering commands, waits on a GPU fence, or reads back synchronously.
 */
class ASCENDSLIMEGPU_API FSlimeGPUSolver
{
public:
	FSlimeGPUSolver();
	~FSlimeGPUSolver();
	FSlimeGPUSolver(const FSlimeGPUSolver&) = delete;
	FSlimeGPUSolver& operator=(const FSlimeGPUSolver&) = delete;

	/** Initial upload/reset only. Must be called before scheduling this solver for the graph. */
	void Initialize_RenderThread(TArray<FSlimeGPUParticle> InParticles);
	FRDGBufferRef AddSimulationPasses_RenderThread(FRDGBuilder& GraphBuilder, const FSlimeGPUFrameInput& Input);
	/** Append donor's latest GPU state, including passes already queued in this graph. No readback.
	 * DestinationPos = SourcePos * Scale + Offset; velocity scales by Scale.
	 * Group offset must equal the pre-merge recipient particle count. Caller owns merged controllers.
	 */
	bool Absorb_RenderThread(FRDGBuilder& GraphBuilder, FSlimeGPUSolver& Donor,
		float OwnScale, const FVector3f& OwnOffset, float DonorScale, const FVector3f& DonorOffset, uint32 DonorGroupOffset);
	/** Nonblocking: returns completed requests only. Call on RT once per frame. */
	void PollReadbacks_RenderThread(TArray<FSlimeGPUReadback>& OutCompleted);
	uint32 GetParticleCount_RenderThread() const { return ParticleCount; }
	const TRefCountPtr<FRDGPooledBuffer>& GetPersistentParticles_RenderThread() const { return Particles; }
	/** Registers the latest persistent buffer without advancing simulation. */
	FRDGBufferRef RegisterParticles_RenderThread(FRDGBuilder& GraphBuilder);

private:
	struct FReadbackSlot;
	TRefCountPtr<FRDGPooledBuffer> Particles;
	TArray<FSlimeGPUParticle> InitialParticles;
	uint32 ParticleCount = 0;
	/** Absorption may create the first buffer in the current graph before simulation. */
	FRDGBufferRef PreparedParticles = nullptr;
	FRDGBuilder* PreparedGraph = nullptr;
	uint32 PreparedFrame = MAX_uint32;
	FRDGBufferRef PreparedControlledGroup = nullptr;
	TUniquePtr<FReadbackSlot> Readbacks[3];
};
