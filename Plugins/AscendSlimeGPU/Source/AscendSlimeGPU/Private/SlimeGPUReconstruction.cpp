#include "SlimeGPUReconstruction.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "GlobalShader.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "ShaderParameterStruct.h"

BEGIN_SHADER_PARAMETER_STRUCT(FSlimeReconstructionParameters, )
	SHADER_PARAMETER(uint32, DispatchThreadsX)
	SHADER_PARAMETER(uint32, ParticleCount)
	SHADER_PARAMETER(uint32, ParticleHashCapacity)
	SHADER_PARAMETER(uint32, HashCapacity)
	SHADER_PARAMETER(uint32, MaxBlocks)
	SHADER_PARAMETER(uint32, MaxCells)
	SHADER_PARAMETER(uint32, MaxSummaryFragments)
	SHADER_PARAMETER(uint32, MinFragmentCells)
	SHADER_PARAMETER(uint32, UseAnisotropic)
	SHADER_PARAMETER(float, Threshold)
	SHADER_PARAMETER(FVector3f, CorePosition)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FReconParticle>, Particles)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ParticleHeads)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ParticleNext)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float4>, MeanPositions)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float4>, Anisotropy)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<int4>, CandidateKeys)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, HashSlots)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, HashToBlock)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<int4>, Blocks)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, Counters)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, RawDensity)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, Density)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, Parents)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, CellRoots)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, RootList)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<int4>, RootMin)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<int4>, RootMax)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, RootMinParticle)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ParticleRoots)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, GroupHeads)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, GroupNext)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FReconGroup>, GroupSummaries)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint4>, GroupMetadata)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ControlledGroup)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, HitFlashSelection)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, PreviousControlledGroup)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FReconFragment>, CompactFragments)
END_SHADER_PARAMETER_STRUCT()

#define SLIME_RECONSTRUCTION_SHADER(Name) \
class FSlime##Name : public FGlobalShader \
{ \
	DECLARE_GLOBAL_SHADER(FSlime##Name); \
	SHADER_USE_PARAMETER_STRUCT(FSlime##Name, FGlobalShader); \
public: \
	using FParameters = FSlimeReconstructionParameters; \
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) \
	{ return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6); } \
}; \
IMPLEMENT_GLOBAL_SHADER(FSlime##Name, "/Plugin/AscendSlimeGPU/SlimeReconstruction.usf", #Name, SF_Compute)

SLIME_RECONSTRUCTION_SHADER(HashParticlesCS);
SLIME_RECONSTRUCTION_SHADER(MeanPositionsCS);
SLIME_RECONSTRUCTION_SHADER(CovarianceCS);
SLIME_RECONSTRUCTION_SHADER(CandidateBlocksCS);
SLIME_RECONSTRUCTION_SHADER(AllocateBlocksCS);
SLIME_RECONSTRUCTION_SHADER(SplatDensityCS);
SLIME_RECONSTRUCTION_SHADER(BlurDensityCS);
SLIME_RECONSTRUCTION_SHADER(ConnectCellsCS);
SLIME_RECONSTRUCTION_SHADER(InitializeRootsCS);
SLIME_RECONSTRUCTION_SHADER(RootBoundsCS);
SLIME_RECONSTRUCTION_SHADER(ParticleRootsCS);
SLIME_RECONSTRUCTION_SHADER(AssignGroupsCS);
SLIME_RECONSTRUCTION_SHADER(GroupSummaryCS);
SLIME_RECONSTRUCTION_SHADER(SelectControlledCS);
SLIME_RECONSTRUCTION_SHADER(FinalizeOwnershipCS);
SLIME_RECONSTRUCTION_SHADER(CompactSummaryCS);
SLIME_RECONSTRUCTION_SHADER(SummaryHeaderCS);
#undef SLIME_RECONSTRUCTION_SHADER

namespace
{
template <typename TShader>
void AddSlimeReconstructionPass(FRDGBuilder& GraphBuilder, const TCHAR* Name,
	const FSlimeReconstructionParameters& Common, uint32 Threads, uint32 GroupSize = 64)
{
	auto* Parameters = GraphBuilder.AllocParameters<FSlimeReconstructionParameters>();
	*Parameters = Common;
	const uint32 GroupCount = FMath::DivideAndRoundUp(Threads, GroupSize);
	const uint32 GroupsX = FMath::Min(GroupCount, 65535u);
	Parameters->DispatchThreadsX = GroupsX * GroupSize;
	TShaderMapRef<TShader> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
	ClearUnusedGraphResources(Shader, Parameters);
	FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SlimeGPU.%s", Name), Shader,
		Parameters, FIntVector(GroupsX, FMath::DivideAndRoundUp(GroupCount, GroupsX), 1));
}
}

struct FSlimeGPUReconstruction::FReadbackSlot
{
	TUniquePtr<FRHIGPUBufferReadback> Buffer = MakeUnique<FRHIGPUBufferReadback>(TEXT("SlimeGPU.VisibleFragments"));
	bool bPending = false;
	uint64 Revision = 0;
	uint32 Capacity = 0;
	uint32 ParticleCount = 0;
	uint32 SubmittedFrame = 0;
};

FSlimeGPUReconstruction::FSlimeGPUReconstruction()
{
	for (auto& Slot : Readbacks) { Slot = MakeUnique<FReadbackSlot>(); }
}

FSlimeGPUReconstruction::~FSlimeGPUReconstruction() = default;

FSlimeGPUReconstructionOutput FSlimeGPUReconstruction::AddPasses_RenderThread(FRDGBuilder& GraphBuilder,
	FRDGBufferRef ParticleBuffer, const FSlimeGPUReconstructionInput& Input)
{
	check(IsInRenderingThread());
	FSlimeGPUReconstructionOutput Output;
	// Reject unrepresentable allocations; never clamp particle counts or silently truncate mass.
	if (!ParticleBuffer || Input.ParticleCount == 0 || GMaxRHIFeatureLevel < ERHIFeatureLevel::SM6 ||
		!ensureMsgf(Input.ParticleCount <= (1u << 25) && Input.MaxBlocks > 0 && Input.MaxBlocks <= (1u << 20) &&
			Input.MaxSummaryFragments > 0 && Input.MaxSummaryFragments <= (1u << 20), TEXT("Slime GPU reconstruction capacity exceeds buffer representation")))
	{
		return Output;
	}
	const uint32 ParticleCount = Input.ParticleCount;
	const uint32 MaxBlocks = Input.MaxBlocks;
	const uint32 MaxCells = MaxBlocks * 64u;
	const uint32 HashCapacity = FMath::RoundUpToPowerOfTwo(MaxBlocks * 4u);
	const uint32 ParticleHashCapacity = FMath::RoundUpToPowerOfTwo(FMath::Max(ParticleCount * 2u, 64u));
	const uint32 SummaryCapacity = FMath::Min(Input.MaxSummaryFragments, ParticleCount);
	auto Buffer = [&](uint32 Stride, uint32 Count, const TCHAR* Name)
	{
		return GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(Stride, Count), Name);
	};
	auto UAV = [&](FRDGBufferRef Resource) { return GraphBuilder.CreateUAV(Resource); };
	FSlimeReconstructionParameters P;
	P.ParticleCount = ParticleCount;
	P.ParticleHashCapacity = ParticleHashCapacity;
	P.HashCapacity = HashCapacity;
	P.MaxBlocks = MaxBlocks;
	P.MaxCells = MaxCells;
	P.MaxSummaryFragments = SummaryCapacity;
	P.MinFragmentCells = FMath::Max(Input.MinFragmentCells, 1u);
	P.UseAnisotropic = Input.bUseAnisotropic ? 1u : 0u;
	P.Threshold = FMath::Max(Input.Threshold, UE_SMALL_NUMBER);
	P.CorePosition = Input.CorePosition;
	P.Particles = UAV(ParticleBuffer);
	P.ParticleHeads = UAV(Buffer(4, ParticleHashCapacity, TEXT("SlimeRecon.ParticleHeads")));
	P.ParticleNext = UAV(Buffer(4, ParticleCount, TEXT("SlimeRecon.ParticleNext")));
	P.MeanPositions = UAV(Buffer(16, ParticleCount, TEXT("SlimeRecon.MeanPositions")));
	P.Anisotropy = UAV(Buffer(16, ParticleCount * 3u, TEXT("SlimeRecon.Anisotropy")));
	Output.CandidateKeys = Buffer(16, ParticleCount * 8u, TEXT("SlimeRecon.CandidateKeys")); P.CandidateKeys = UAV(Output.CandidateKeys);
	Output.HashSlots = Buffer(4, HashCapacity, TEXT("SlimeRecon.HashSlots")); P.HashSlots = UAV(Output.HashSlots);
	Output.HashToBlock = Buffer(4, HashCapacity, TEXT("SlimeRecon.HashToBlock")); P.HashToBlock = UAV(Output.HashToBlock);
	Output.Blocks = Buffer(16, MaxBlocks, TEXT("SlimeRecon.Blocks")); P.Blocks = UAV(Output.Blocks);
	Output.Counters = Buffer(4, 8, TEXT("SlimeRecon.Counters")); P.Counters = UAV(Output.Counters);
	P.RawDensity = UAV(Buffer(4, MaxCells, TEXT("SlimeRecon.RawDensity")));
	Output.Density = Buffer(4, MaxCells, TEXT("SlimeRecon.Density")); P.Density = UAV(Output.Density);
	P.Parents = UAV(Buffer(4, MaxCells, TEXT("SlimeRecon.Parents")));
	Output.CellRoots = Buffer(4, MaxCells, TEXT("SlimeRecon.CellRoots")); P.CellRoots = UAV(Output.CellRoots);
	P.RootList = UAV(Buffer(4, MaxCells, TEXT("SlimeRecon.RootList")));
	P.RootMin = UAV(Buffer(16, MaxCells, TEXT("SlimeRecon.RootMin")));
	P.RootMax = UAV(Buffer(16, MaxCells, TEXT("SlimeRecon.RootMax")));
	Output.RootMinParticle = Buffer(4, MaxCells, TEXT("SlimeRecon.RootMinParticle")); P.RootMinParticle = UAV(Output.RootMinParticle);
	P.ParticleRoots = UAV(Buffer(4, ParticleCount, TEXT("SlimeRecon.ParticleRoots")));
	P.GroupHeads = UAV(Buffer(4, ParticleCount, TEXT("SlimeRecon.GroupHeads")));
	P.GroupNext = UAV(Buffer(4, ParticleCount, TEXT("SlimeRecon.GroupNext")));
	Output.GroupSummaries = Buffer(sizeof(FSlimeGPUGroupSummary), ParticleCount, TEXT("SlimeRecon.GroupSummaries")); P.GroupSummaries = UAV(Output.GroupSummaries);
	P.GroupMetadata = UAV(Buffer(16, ParticleCount, TEXT("SlimeRecon.GroupMetadata")));
	Output.ControlledGroup = Buffer(4, 1, TEXT("SlimeRecon.ControlledGroup")); P.ControlledGroup = UAV(Output.ControlledGroup);
	Output.HitFlashSelection = Buffer(4, 2, TEXT("SlimeRecon.HitFlashSelection")); P.HitFlashSelection = UAV(Output.HitFlashSelection);
	FRDGBufferRef PreviousControlled = Input.PreviousControlledGroup;
	if (!PreviousControlled)
	{
		PreviousControlled = Buffer(4, 1, TEXT("SlimeRecon.InitialControlledGroup"));
		AddClearUAVPass(GraphBuilder, UAV(PreviousControlled), 0u);
	}
	P.PreviousControlledGroup = GraphBuilder.CreateSRV(PreviousControlled);
	FRDGBufferRef Compact = Buffer(sizeof(FSlimeGPUVisibleFragment), SummaryCapacity + 1u, TEXT("SlimeRecon.CompactSummary"));
	P.CompactFragments = UAV(Compact);
	Output.HashCapacity = HashCapacity;
	Output.MaxBlocks = MaxBlocks;

	AddClearUAVPass(GraphBuilder, P.ParticleHeads, MAX_uint32);
	AddClearUAVPass(GraphBuilder, P.HashSlots, MAX_uint32);
	AddClearUAVPass(GraphBuilder, P.HashToBlock, MAX_uint32);
	AddClearUAVPass(GraphBuilder, P.Counters, 0u);
	AddClearUAVPass(GraphBuilder, P.GroupHeads, MAX_uint32);
	AddSlimeReconstructionPass<FSlimeHashParticlesCS>(GraphBuilder, TEXT("HashParticles"), P, ParticleCount);
	AddSlimeReconstructionPass<FSlimeMeanPositionsCS>(GraphBuilder, TEXT("MeanPositions"), P, ParticleCount);
	if (Input.bUseAnisotropic) { AddSlimeReconstructionPass<FSlimeCovarianceCS>(GraphBuilder, TEXT("AnisotropicCovariance"), P, ParticleCount); }
	AddSlimeReconstructionPass<FSlimeCandidateBlocksCS>(GraphBuilder, TEXT("BlockCandidates"), P, ParticleCount * 8u);
	AddSlimeReconstructionPass<FSlimeAllocateBlocksCS>(GraphBuilder, TEXT("AllocateSparseBlocks"), P, ParticleCount * 8u);
	AddSlimeReconstructionPass<FSlimeSplatDensityCS>(GraphBuilder, TEXT("SplatDensity"), P, MaxCells);
	AddSlimeReconstructionPass<FSlimeBlurDensityCS>(GraphBuilder, TEXT("BlurDensity"), P, MaxCells);
	AddSlimeReconstructionPass<FSlimeConnectCellsCS>(GraphBuilder, TEXT("VisibleConnectivity"), P, MaxCells);
	AddSlimeReconstructionPass<FSlimeInitializeRootsCS>(GraphBuilder, TEXT("InitializeVisibleRoots"), P, MaxCells);
	AddSlimeReconstructionPass<FSlimeRootBoundsCS>(GraphBuilder, TEXT("VisibleBounds"), P, MaxCells);
	AddSlimeReconstructionPass<FSlimeParticleRootsCS>(GraphBuilder, TEXT("ParticleVisibleOwnership"), P, ParticleCount);
	AddSlimeReconstructionPass<FSlimeAssignGroupsCS>(GraphBuilder, TEXT("StableParticleGroups"), P, ParticleCount);
	AddSlimeReconstructionPass<FSlimeGroupSummaryCS>(GraphBuilder, TEXT("GroupSummaries"), P, ParticleCount);
	AddSlimeReconstructionPass<FSlimeSelectControlledCS>(GraphBuilder, TEXT("ControlledVisibleGroup"), P, 1, 1);
	AddSlimeReconstructionPass<FSlimeFinalizeOwnershipCS>(GraphBuilder, TEXT("DetachNonMainCores"), P, ParticleCount);
	AddSlimeReconstructionPass<FSlimeCompactSummaryCS>(GraphBuilder, TEXT("CompactFragmentSummary"), P, ParticleCount);
	AddSlimeReconstructionPass<FSlimeSummaryHeaderCS>(GraphBuilder, TEXT("SummaryHeader"), P, 1, 1);
	if (Input.bRequestSummaryReadback)
	{
		for (auto& Slot : Readbacks)
		{
			if (Slot->bPending) { continue; }
			Slot->bPending = true;
			Slot->Revision = Input.Revision;
			Slot->ParticleCount = ParticleCount;
			Slot->Capacity = SummaryCapacity;
			Slot->SubmittedFrame = GFrameNumberRenderThread;
			AddEnqueueCopyPass(GraphBuilder, Slot->Buffer.Get(), Compact, (SummaryCapacity + 1u) * sizeof(FSlimeGPUVisibleFragment));
			break;
		}
	}
	return Output;
}

void FSlimeGPUReconstruction::PollReadbacks_RenderThread(TArray<FSlimeGPUReconstructionReadback>& OutCompleted)
{
	check(IsInRenderingThread());
	for (auto& Slot : Readbacks)
	{
		// A reused readback can still expose its old ready fence until this graph executes.
		if (!Slot->bPending || Slot->SubmittedFrame == GFrameNumberRenderThread
			|| !Slot->Buffer->IsReady()) { continue; }
		const uint32 Bytes = (Slot->Capacity + 1u) * sizeof(FSlimeGPUVisibleFragment);
		const auto* Records = static_cast<const FSlimeGPUVisibleFragment*>(Slot->Buffer->Lock(Bytes));
		FSlimeGPUReconstructionReadback Result;
		Result.Revision = Slot->Revision;
		Result.ParticleCount = Slot->ParticleCount;
		Result.ActiveBlockCount = Records[0].Metadata.X;
		Result.VisibleComponentCount = uint32(Records[0].Body.CenterCount.W);
		Result.BallisticParticleCount = uint32(Records[0].Body.BoundsMax.W);
		Result.OverflowFlags = Records[0].Metadata.Y;
		Result.RequiredSummaryFragments = Records[0].Metadata.Z;
		Result.ControlledGroup = Records[0].Metadata.W;
		if (Result.OverflowFlags == 0 && Result.RequiredSummaryFragments <= Slot->Capacity)
		{
			Result.Fragments.Append(Records + 1, Result.RequiredSummaryFragments);
			Result.Fragments.Sort([](const auto& A, const auto& B) { return A.Metadata.X < B.Metadata.X; });
		}
		else if (Result.RequiredSummaryFragments > Slot->Capacity) { Result.OverflowFlags |= 2u; }
		Slot->Buffer->Unlock();
		Slot->bPending = false;
		OutCompleted.Add(MoveTemp(Result));
	}
}
