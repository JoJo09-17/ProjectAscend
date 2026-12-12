#include "SlimeGPUSolver.h"

#include "GlobalShader.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "ShaderParameterStruct.h"

class FSlimeSolverCS final : public FGlobalShader
{
	DECLARE_GLOBAL_SHADER(FSlimeSolverCS);
	SHADER_USE_PARAMETER_STRUCT(FSlimeSolverCS, FGlobalShader);
public:
	class FStage : SHADER_PERMUTATION_INT("SLIME_STAGE", 10);
	using FPermutationDomain = TShaderPermutationDomain<FStage>;
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER(uint32, ParticleCount)
		SHADER_PARAMETER(uint32, ControllerCount)
		SHADER_PARAMETER(uint32, ColliderCount)
		SHADER_PARAMETER(uint32, PlaneCount)
		SHADER_PARAMETER(uint32, HashMask)
		SHADER_PARAMETER(uint32, GroupCount)
		SHADER_PARAMETER(uint32, SolverFlags)
		SHADER_PARAMETER(float, FixedDeltaTime)
		SHADER_PARAMETER(float, PredictStep)
		SHADER_PARAMETER(float, Gravity)
		SHADER_PARAMETER(float, ViscosityStrength)
		SHADER_PARAMETER(float, FloorY)
		SHADER_PARAMETER(float, BodyCeilingY)
		SHADER_PARAMETER(float, ColliderFriction)
		SHADER_PARAMETER(float, MaxParticleSpeed)
		SHADER_PARAMETER(FVector4f, CommandPointRadius)
		SHADER_PARAMETER(FVector4f, CommandDirectionStrength)
		SHADER_PARAMETER(FVector4f, CommandExtra)
		SHADER_PARAMETER(FUintVector4, CommandMetadata)
		SHADER_PARAMETER(uint32, OwnParticleCount)
		SHADER_PARAMETER(float, OwnScale)
		SHADER_PARAMETER(float, DonorScale)
		SHADER_PARAMETER(FVector3f, OwnOffset)
		SHADER_PARAMETER(FVector3f, DonorOffset)
		SHADER_PARAMETER(uint32, DonorGroupOffset)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FSlimeParticle>, InputParticles)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FSlimeParticle>, PredictedParticles)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FSlimeParticle>, OldParticles)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FSlimeParticle>, DonorParticles)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FSlimeController>, Controllers)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FSlimeCollider>, Colliders)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, ConvexPlanes)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FSlimeGroupSummary>, GroupSummaries)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, HashHeads)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, HashNext)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, Lambdas)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint4>, CommandInfo)
		SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FSlimeParticle>, OutputParticles)
		SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, OutHashHeads)
		SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, OutHashNext)
		SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, OutLambdas)
		SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FSlimeGroupSummary>, OutGroupSummaries)
		SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint4>, OutCommandInfo)
		SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ControlledGroup)
	END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FSlimeSolverCS, "/Plugin/AscendSlimeGPU/SlimeSolver.usf", "MainCS", SF_Compute);

namespace
{
	FRDGBufferRef MakeBuffer(FRDGBuilder& Graph, uint32 Stride, uint32 Count, const TCHAR* Name)
	{
		return Graph.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(Stride, FMath::Max(Count, 1u)), Name);
	}

	void Dispatch(FRDGBuilder& Graph, int32 Stage, FSlimeSolverCS::FParameters* Parameters, uint32 Threads)
	{
		FSlimeSolverCS::FPermutationDomain Permutation;
		Permutation.Set<FSlimeSolverCS::FStage>(Stage);
		TShaderMapRef<FSlimeSolverCS> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel), Permutation);
		FComputeShaderUtils::AddPass(Graph, RDG_EVENT_NAME("SlimeGPU.Solver.%d", Stage), Shader,
			Parameters, FIntVector(FMath::DivideAndRoundUp(Threads, 64u), 1, 1));
	}
}

struct FSlimeGPUSolver::FReadbackSlot
{
	FRHIGPUBufferReadback Summary{TEXT("SlimeSolverGroups")};
	FRHIGPUBufferReadback Debug{TEXT("SlimeSolverDebugParticles")};
	uint64 Revision = 0;
	uint32 ParticleCount = 0;
	uint32 SubmittedFrame = 0;
	bool bSummary = false;
	bool bDebug = false;
	bool bPending = false;
};

FSlimeGPUSolver::FSlimeGPUSolver() = default;
FSlimeGPUSolver::~FSlimeGPUSolver() = default;

void FSlimeGPUSolver::Initialize_RenderThread(TArray<FSlimeGPUParticle> InParticles)
{
	check(IsInRenderingThread());
	InitialParticles = MoveTemp(InParticles);
	ParticleCount = uint32(InitialParticles.Num());
	Particles.SafeRelease();
	PreparedParticles = nullptr;
	PreparedControlledGroup = nullptr;
	PreparedGraph = nullptr;
	PreparedFrame = MAX_uint32;
}

FRDGBufferRef FSlimeGPUSolver::RegisterParticles_RenderThread(FRDGBuilder& Graph)
{
	check(IsInRenderingThread());
	if (ParticleCount == 0) { return nullptr; }
	if (PreparedGraph == &Graph && PreparedFrame == GFrameNumberRenderThread && PreparedParticles)
	{
		return PreparedParticles;
	}
	PreparedControlledGroup = nullptr;
	PreparedGraph = &Graph;
	PreparedFrame = GFrameNumberRenderThread;
	if (!InitialParticles.IsEmpty())
	{
		// RDG owns a copy of the initialization data before the CPU array is released.
		PreparedParticles = CreateStructuredBuffer(Graph, TEXT("SlimeGPU.InitialParticles"), InitialParticles);
		InitialParticles.Reset();
		Graph.QueueBufferExtraction(PreparedParticles, &Particles);
	}
	else
	{
		PreparedParticles = Particles ? Graph.RegisterExternalBuffer(Particles) : nullptr;
	}
	return PreparedParticles;
}

FRDGBufferRef FSlimeGPUSolver::AddSimulationPasses_RenderThread(FRDGBuilder& Graph, const FSlimeGPUFrameInput& Input)
{
	check(IsInRenderingThread());
	FRDGBufferRef Current = RegisterParticles_RenderThread(Graph);
	if (!Current) { return nullptr; }
	const uint32 HashSize = FMath::RoundUpToPowerOfTwo(FMath::Max(ParticleCount * 2u, 64u));
	const FRDGBufferRef Heads = MakeBuffer(Graph, sizeof(uint32), FMath::Max(HashSize, ParticleCount), TEXT("SlimeGPU.HashHeads"));
	const FRDGBufferRef Next = MakeBuffer(Graph, sizeof(uint32), ParticleCount, TEXT("SlimeGPU.HashNext"));
	const FRDGBufferRef Lambda = MakeBuffer(Graph, sizeof(float), ParticleCount, TEXT("SlimeGPU.Lambda"));
	const FRDGBufferRef Groups = MakeBuffer(Graph, sizeof(FSlimeGPUGroupSummary), ParticleCount + 1u, TEXT("SlimeGPU.Groups"));
	const FRDGBufferRef CommandInfo = MakeBuffer(Graph, sizeof(FUintVector4), 2, TEXT("SlimeGPU.CommandInfo"));
	const FRDGBufferRef ControllerBuffer = CreateStructuredBuffer(Graph, TEXT("SlimeGPU.Controllers"), Input.Controllers);
	const FRDGBufferRef ColliderBuffer = CreateStructuredBuffer(Graph, TEXT("SlimeGPU.Colliders"), Input.Colliders);
	const FRDGBufferRef PlaneBuffer = CreateStructuredBuffer(Graph, TEXT("SlimeGPU.Planes"), Input.ConvexPlanes);
	if (!PreparedControlledGroup)
	{
		PreparedControlledGroup = MakeBuffer(Graph, sizeof(uint32), 1, TEXT("SlimeGPU.ControlledGroup"));
		if (Input.ControlledGroup) { AddCopyBufferPass(Graph, PreparedControlledGroup, Input.ControlledGroup); }
		else { AddClearUAVPass(Graph, Graph.CreateUAV(PreparedControlledGroup), uint32(FMath::Max(Input.PlayerControllerIndex, 0))); }
	}
	const auto Params = [&]()
	{
		auto* P = Graph.AllocParameters<FSlimeSolverCS::FParameters>();
		P->ParticleCount = ParticleCount;
		P->ControllerCount = uint32(Input.Controllers.Num());
		P->ColliderCount = uint32(Input.Colliders.Num());
		P->PlaneCount = uint32(Input.ConvexPlanes.Num());
		P->HashMask = HashSize - 1;
		P->GroupCount = ParticleCount;
		P->SolverFlags = (Input.bDisableFlatFloorClamp ? 1u : 0u) | (Input.bSkipWorldCollision ? 2u : 0u)
			| (Input.bForceAllToMain ? 4u : 0u) | (Input.bLandingSettle ? 8u : 0u)
			| (Input.bFusionGathering ? 16u : 0u);
		P->FixedDeltaTime = FMath::Max(Input.FixedDeltaTime, 1.e-6f);
		P->PredictStep = Input.PredictStep;
		P->Gravity = Input.Gravity;
		P->ViscosityStrength = Input.ViscosityStrength;
		P->FloorY = Input.FloorY;
		P->BodyCeilingY = Input.BodyCeilingY;
		P->ColliderFriction = Input.ColliderFriction;
		P->MaxParticleSpeed = Input.MaxParticleSpeed;
		P->Controllers = Graph.CreateSRV(ControllerBuffer);
		P->Colliders = Graph.CreateSRV(ColliderBuffer);
		P->ConvexPlanes = Graph.CreateSRV(PlaneBuffer);
		P->GroupSummaries = Graph.CreateSRV(Groups);
		P->ControlledGroup = Graph.CreateUAV(PreparedControlledGroup);
		return P;
	};
	const auto ReduceGroups = [&]()
	{
		AddClearUAVPass(Graph, Graph.CreateUAV(Heads), MAX_uint32);
		auto* List = Params();
		List->InputParticles = Graph.CreateSRV(Current);
		List->OutHashHeads = Graph.CreateUAV(Heads);
		List->OutHashNext = Graph.CreateUAV(Next);
		Dispatch(Graph, 6, List, ParticleCount);
		auto* Reduce = Params();
		Reduce->InputParticles = Graph.CreateSRV(Current);
		Reduce->HashHeads = Graph.CreateSRV(Heads);
		Reduce->HashNext = Graph.CreateSRV(Next);
		Reduce->OutGroupSummaries = Graph.CreateUAV(Groups);
		Dispatch(Graph, 5, Reduce, ParticleCount + 1u);
	};
	const auto NewParticles = [&]() { return MakeBuffer(Graph, sizeof(FSlimeGPUParticle), ParticleCount, TEXT("SlimeGPU.Particles")); };
	for (const FSlimeGPUCommand& Command : Input.Commands)
	{
		ReduceGroups();
		auto* Prepare = Params();
		Prepare->InputParticles = Graph.CreateSRV(Current);
		Prepare->OutCommandInfo = Graph.CreateUAV(CommandInfo);
		Prepare->CommandPointRadius = Command.PointRadius;
		Prepare->CommandDirectionStrength = Command.DirectionStrength;
		Prepare->CommandExtra = Command.Extra;
		Prepare->CommandMetadata = Command.Metadata;
		Dispatch(Graph, 7, Prepare, 1);
		FRDGBufferRef Output = NewParticles();
		auto* Apply = Params();
		Apply->InputParticles = Graph.CreateSRV(Current);
		Apply->OutputParticles = Graph.CreateUAV(Output);
		Apply->CommandInfo = Graph.CreateSRV(CommandInfo);
		Apply->CommandPointRadius = Command.PointRadius;
		Apply->CommandDirectionStrength = Command.DirectionStrength;
		Apply->CommandExtra = Command.Extra;
		Apply->CommandMetadata = Command.Metadata;
		Dispatch(Graph, 8, Apply, ParticleCount);
		Current = Output;
	}
	for (uint32 Step = 0; Step < Input.SubstepCount; ++Step)
	{
		ReduceGroups();
		FRDGBufferRef Predicted = NewParticles();
		auto* Force = Params();
		Force->InputParticles = Graph.CreateSRV(Current);
		Force->OutputParticles = Graph.CreateUAV(Predicted);
		Dispatch(Graph, 0, Force, ParticleCount);
		AddClearUAVPass(Graph, Graph.CreateUAV(Heads), MAX_uint32);
		auto* Hash = Params();
		Hash->InputParticles = Graph.CreateSRV(Predicted);
		Hash->OutHashHeads = Graph.CreateUAV(Heads);
		Hash->OutHashNext = Graph.CreateUAV(Next);
		Dispatch(Graph, 1, Hash, ParticleCount);
		auto* L = Params();
		L->PredictedParticles = Graph.CreateSRV(Predicted);
		L->HashHeads = Graph.CreateSRV(Heads);
		L->HashNext = Graph.CreateSRV(Next);
		L->OutLambdas = Graph.CreateUAV(Lambda);
		Dispatch(Graph, 2, L, ParticleCount);
		FRDGBufferRef Collided = NewParticles();
		auto* Delta = Params();
		Delta->PredictedParticles = Graph.CreateSRV(Predicted);
		Delta->OldParticles = Graph.CreateSRV(Current);
		Delta->HashHeads = Graph.CreateSRV(Heads);
		Delta->HashNext = Graph.CreateSRV(Next);
		Delta->Lambdas = Graph.CreateSRV(Lambda);
		Delta->OutputParticles = Graph.CreateUAV(Collided);
		Dispatch(Graph, 3, Delta, ParticleCount);
		FRDGBufferRef Output = NewParticles();
		auto* Viscosity = Params();
		Viscosity->InputParticles = Graph.CreateSRV(Collided);
		Viscosity->PredictedParticles = Graph.CreateSRV(Predicted);
		Viscosity->HashHeads = Graph.CreateSRV(Heads);
		Viscosity->HashNext = Graph.CreateSRV(Next);
		Viscosity->OutputParticles = Graph.CreateUAV(Output);
		Dispatch(Graph, 4, Viscosity, ParticleCount);
		Current = Output;
	}
	if (Input.bRequestSummaryReadback || Input.bRequestParticleReadback)
	{
		for (TUniquePtr<FReadbackSlot>& Slot : Readbacks)
		{
			if (!Slot) { Slot = MakeUnique<FReadbackSlot>(); }
			if (Slot->bPending) { continue; }
			Slot->Revision = Input.Revision;
			Slot->ParticleCount = ParticleCount;
			Slot->SubmittedFrame = GFrameNumberRenderThread;
			Slot->bSummary = Input.bRequestSummaryReadback;
			Slot->bDebug = Input.bRequestParticleReadback;
			if (Slot->bSummary)
			{
				ReduceGroups();
				AddEnqueueCopyPass(Graph, &Slot->Summary, Groups, (ParticleCount + 1u) * sizeof(FSlimeGPUGroupSummary));
			}
			if (Slot->bDebug) { AddEnqueueCopyPass(Graph, &Slot->Debug, Current, ParticleCount * sizeof(FSlimeGPUParticle)); }
			Slot->bPending = true;
			break; // Saturation skips a diagnostic snapshot; it never stalls simulation.
		}
	}
	PreparedParticles = Current;
	Graph.QueueBufferExtraction(Current, &Particles);
	return Current;
}

bool FSlimeGPUSolver::Absorb_RenderThread(FRDGBuilder& Graph, FSlimeGPUSolver& Donor,
	float OwnScale, const FVector3f& OwnOffset, float DonorScale, const FVector3f& DonorOffset, uint32 DonorGroupOffset)
{
	check(IsInRenderingThread());
	if (&Donor == this || ParticleCount == 0 || Donor.ParticleCount == 0
		|| uint64(ParticleCount) + Donor.ParticleCount > uint64(MAX_int32)
		|| DonorGroupOffset != ParticleCount || OwnScale <= 0.f || DonorScale <= 0.f) { return false; }
	FRDGBufferRef Own = RegisterParticles_RenderThread(Graph);
	FRDGBufferRef Source = Donor.RegisterParticles_RenderThread(Graph);
	if (!Own || !Source) { return false; }
	const uint32 Combined = ParticleCount + Donor.ParticleCount;
	FRDGBufferRef Output = MakeBuffer(Graph, sizeof(FSlimeGPUParticle), Combined, TEXT("SlimeGPU.FusedParticles"));
	auto* P = Graph.AllocParameters<FSlimeSolverCS::FParameters>();
	P->ParticleCount = Combined;
	P->OwnParticleCount = ParticleCount;
	P->InputParticles = Graph.CreateSRV(Own);
	P->DonorParticles = Graph.CreateSRV(Source);
	P->OutputParticles = Graph.CreateUAV(Output);
	P->OwnScale = OwnScale; P->OwnOffset = OwnOffset;
	P->DonorScale = DonorScale; P->DonorOffset = DonorOffset;
	P->DonorGroupOffset = DonorGroupOffset;
	Dispatch(Graph, 9, P, Combined);
	ParticleCount = Combined;
	PreparedParticles = Output;
	// Keep the recipient's valid main ID; the donor's IDs occupy the appended range.
	Graph.QueueBufferExtraction(Output, &Particles);
	Donor.ParticleCount = 0;
	Donor.PreparedParticles = nullptr;
	Donor.PreparedControlledGroup = nullptr;
	Donor.InitialParticles.Reset();
	return true;
}

void FSlimeGPUSolver::PollReadbacks_RenderThread(TArray<FSlimeGPUReadback>& OutCompleted)
{
	check(IsInRenderingThread());
	for (TUniquePtr<FReadbackSlot>& Slot : Readbacks)
	{
		if (!Slot || !Slot->bPending || Slot->SubmittedFrame == GFrameNumberRenderThread
			|| (Slot->bSummary && !Slot->Summary.IsReady()) || (Slot->bDebug && !Slot->Debug.IsReady())) { continue; }
		FSlimeGPUReadback& Out = OutCompleted.AddDefaulted_GetRef();
		Out.Revision = Slot->Revision; Out.ParticleCount = Slot->ParticleCount;
		if (Slot->bSummary)
		{
			const uint32 Bytes = (Slot->ParticleCount + 1u) * sizeof(FSlimeGPUGroupSummary);
			const void* Data = Slot->Summary.Lock(Bytes);
			if (Data) { Out.Groups.SetNumUninitialized(Slot->ParticleCount + 1u); FMemory::Memcpy(Out.Groups.GetData(), Data, Bytes); }
			Slot->Summary.Unlock();
		}
		if (Slot->bDebug)
		{
			const uint32 Bytes = Slot->ParticleCount * sizeof(FSlimeGPUParticle);
			const void* Data = Slot->Debug.Lock(Bytes);
			if (Data) { Out.DebugParticles.SetNumUninitialized(Slot->ParticleCount); FMemory::Memcpy(Out.DebugParticles.GetData(), Data, Bytes); }
			Slot->Debug.Unlock();
		}
		Slot->bPending = false;
	}
}
