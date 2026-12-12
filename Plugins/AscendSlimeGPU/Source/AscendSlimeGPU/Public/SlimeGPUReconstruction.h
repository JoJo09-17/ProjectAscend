#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "SlimeGPUSolver.h"

/** Same serial supplies the surface, visible ownership, controllers and gameplay observations. */
struct FSlimeGPUReconstructionInput
{
	uint32 ParticleCount = 0;
	uint32 MaxBlocks = 4096;
	uint32 MaxSummaryFragments = 128;
	uint32 MinFragmentCells = 40;
	float Threshold = 1.f;
	FVector3f CorePosition = FVector3f::ZeroVector;
	/** Preserve last valid ownership if this frame needs a larger sparse allocation. */
	FRDGBufferRef PreviousControlledGroup = nullptr;
	bool bUseAnisotropic = true;
	bool bRequestSummaryReadback = false;
	uint64 Revision = 0;
};

/** All positions/bounds are in Y-up simulation space, not owner/world space. */
struct alignas(16) FSlimeGPUVisibleFragment
{
	/** BoundsMin.W is max core distance to CorePosition (minimum 2); BoundsMax.W is ballistic count.
	 *  Exact CPU visible-box half extent is (BoundsMax.XYZ-BoundsMin.XYZ)/2 - .5.
	 *  Exact CPU visible-box center is (BoundsMax.XYZ+BoundsMin.XYZ)/2 + .25. */
	FSlimeGPUGroupSummary Body;
	/** Stable group (minimum particle index), particle count, core count, visible cell count. */
	FUintVector4 Metadata = FUintVector4(0, 0, 0, 0);
};
static_assert(sizeof(FSlimeGPUVisibleFragment) == 80);

struct FSlimeGPUReconstructionReadback
{
	uint64 Revision = 0;
	uint32 ParticleCount = 0;
	uint32 ActiveBlockCount = 0;
	/** Actual density-connected domains, including domains with no assigned particle. */
	uint32 VisibleComponentCount = 0;
	uint32 BallisticParticleCount = 0;
	/** 1: sparse block/hash capacity; 2: compact summary capacity; 4: invalid/unconverged ownership. */
	uint32 OverflowFlags = 0;
	uint32 RequiredSummaryFragments = 0;
	uint32 ControlledGroup = MAX_uint32;
	TArray<FSlimeGPUVisibleFragment> Fragments;
	bool IsComplete() const { return OverflowFlags == 0; }
};

struct FSlimeGPUReconstructionOutput
{
	/** int4 absolute block coordinates; cells have size .5 and each block is 4 cubed. */
	FRDGBufferRef Blocks = nullptr;
	/** float density after the CPU-equivalent 27-tap blur; index = blockIndex * 64 + localIndex. */
	FRDGBufferRef Density = nullptr;
	/** Sparse lookup: hash slot -> candidate index -> int4 key; matching slot -> compact block index. */
	FRDGBufferRef HashSlots = nullptr;
	FRDGBufferRef CandidateKeys = nullptr;
	FRDGBufferRef HashToBlock = nullptr;
	/** uint: active blocks, overflow flags, visible grid groups, particle groups, controlled ID, particle count, reserved x2. */
	FRDGBufferRef Counters = nullptr;
	/** 64B records indexed by stable particle group, with unused records having count zero. */
	FRDGBufferRef GroupSummaries = nullptr;
	FRDGBufferRef ControlledGroup = nullptr;
	/** Connectivity used directly by MC to encode the struck domain's token. */
	FRDGBufferRef CellRoots = nullptr;
	FRDGBufferRef RootMinParticle = nullptr;
	FRDGBufferRef HitFlashSelection = nullptr;
	uint32 HashCapacity = 0;
	uint32 MaxBlocks = 0;
};

/** RT-only sparse surface reconstruction. Reads back compact summaries, never grids/particles. */
class ASCENDSLIMEGPU_API FSlimeGPUReconstruction
{
public:
	FSlimeGPUReconstruction();
	~FSlimeGPUReconstruction();
	FSlimeGPUReconstruction(const FSlimeGPUReconstruction&) = delete;
	FSlimeGPUReconstruction& operator=(const FSlimeGPUReconstruction&) = delete;
	FSlimeGPUReconstructionOutput AddPasses_RenderThread(FRDGBuilder& GraphBuilder,
		FRDGBufferRef Particles, const FSlimeGPUReconstructionInput& Input);
	void PollReadbacks_RenderThread(TArray<FSlimeGPUReconstructionReadback>& OutCompleted);

private:
	struct FReadbackSlot;
	TUniquePtr<FReadbackSlot> Readbacks[3];
};
