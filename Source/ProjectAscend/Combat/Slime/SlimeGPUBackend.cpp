#include "SlimeGPUBackend.h"

#include "Misc/ScopeLock.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHIGPUReadback.h"
#include "RenderingThread.h"

struct FSlimeGPUBackend::FSurfaceReadback
{
	FRHIGPUBufferReadback Buffer{TEXT("SlimeSurfaceStatistics")};
	bool bPending = false;
	uint32 SubmittedFrame = 0;
};

FSlimeGPUBackend::FSlimeGPUBackend(TArray<FSlimeGPUParticle> InitialParticles)
	: Initial(MoveTemp(InitialParticles))
{
	ExpectedParticleCount.Store(Initial.Num());
}

FSlimeGPUBackend::~FSlimeGPUBackend()
{
	// Last reference normally belongs to the scene proxy. Also support an early
	// rejected registration without destroying in-flight RHI readbacks on the GT.
	if (!IsInRenderingThread())
	{
		ENQUEUE_RENDER_COMMAND(SlimeReleaseBackend)([S = MoveTemp(Solver), R = MoveTemp(Reconstruction),
			C = MoveTemp(ControlledGroup), A = MoveTemp(SurfaceReadbacks[0]), B = MoveTemp(SurfaceReadbacks[1]),
			D = MoveTemp(SurfaceReadbacks[2])](FRHICommandListImmediate&) mutable { S.Reset(); R.Reset(); C.SafeRelease(); A.Reset(); B.Reset(); D.Reset(); });
	}
}

void FSlimeGPUBackend::Submit(FSlimeGPUBackendFrame Frame)
{
	FScopeLock Lock(&Mailbox);
	if (bStopped.Load()) { return; }
	Frame.Simulation.Commands.Insert(PendingCommands, 0);
	PendingCommands.Reset();
	LastSubmittedRevision = Frame.Simulation.Revision;
	PendingFrames.Add(MoveTemp(Frame));
}

void FSlimeGPUBackend::QueueCommand(const FSlimeGPUCommand& Command)
{
	FScopeLock Lock(&Mailbox);
	if (!bStopped.Load()) { PendingCommands.Add(Command); }
}

bool FSlimeGPUBackend::TryGetSnapshot(FSlimeGPUBackendSnapshot& Out)
{
	FScopeLock Lock(&Mailbox);
	if (!LatestSnapshot.IsSet()) { return false; }
	Out = MoveTemp(LatestSnapshot.GetValue());
	LatestSnapshot.Reset();
	return true;
}

bool FSlimeGPUBackend::QueueAbsorb(TSharedPtr<FSlimeGPUBackend, ESPMode::ThreadSafe> Donor,
	float OwnScale, FVector3f OwnOffset, float DonorScale, FVector3f DonorOffset)
{
	if (!Donor || Donor.Get() == this || bStopped.Load() || Donor->bStopped.Load()) { return false; }
	const uint64 Combined = uint64(ExpectedParticleCount.Load()) + Donor->ExpectedParticleCount.Load();
	// Checked before health/donor ownership changes; never silently drop particles.
	if (Combined == 0 || Combined > 65536) { return false; }
	FScopeLock Lock(&Mailbox);
	FAbsorb& Op = PendingAbsorbs.AddDefaulted_GetRef();
	Op.Donor = MoveTemp(Donor);
	Op.OwnScale = OwnScale; Op.OwnOffset = OwnOffset;
	Op.DonorScale = DonorScale; Op.DonorOffset = DonorOffset;
	Op.PrecedingRevision = LastSubmittedRevision;
	ExpectedParticleCount.Store(uint32(Combined));
	LatestSnapshot.Reset();
	return true;
}

void FSlimeGPUBackend::Stop()
{
	bStopped.Store(true);
}

void FSlimeGPUBackend::Poll_RenderThread()
{
	for (TUniquePtr<FSurfaceReadback>& Slot : SurfaceReadbacks)
	{
		if (!Slot || !Slot->bPending || Slot->SubmittedFrame == GFrameNumberRenderThread || !Slot->Buffer.IsReady()) { continue; }
		const uint32* Counts = static_cast<const uint32*>(Slot->Buffer.Lock(2 * sizeof(uint32)));
		const bool bOverflow = Counts && Counts[1] != 0;
		VertexCount.Store(Counts && !bOverflow ? Counts[0] : 0u);
		Slot->Buffer.Unlock(); Slot->bPending = false;
		if (bOverflow)
		{
			VertexCapacity = FMath::Min(VertexCapacity * 2, 2097152u);
			OverflowFlags.Store(OverflowFlags.Load() | 16u);
		}
		else { OverflowFlags.Store(OverflowFlags.Load() & ~16u); }
	}
	if (!Reconstruction) { return; }
	TArray<FSlimeGPUReconstructionReadback> Completed;
	Reconstruction->PollReadbacks_RenderThread(Completed);
	for (FSlimeGPUReconstructionReadback& Result : Completed)
	{
		OverflowFlags.Store((OverflowFlags.Load() & 16u) | Result.OverflowFlags);
		if (Result.OverflowFlags & 1) { BlockCapacity = FMath::Min(BlockCapacity * 2, ExpectedParticleCount.Load() * 8); }
		if (Result.OverflowFlags & 2) { SummaryCapacity = FMath::Min(SummaryCapacity * 2, ExpectedParticleCount.Load()); }
		const FSlimeGPUBackendFrame* Frame = SubmittedFrames.Find(Result.Revision);
		if (!Frame || !Result.IsComplete() || Result.ParticleCount != ExpectedParticleCount.Load()) { continue; }
		FSlimeGPUBackendSnapshot Snapshot;
		Snapshot.SimOrigin = Frame->SimOrigin; Snapshot.SimScale = Frame->SimScale;
		Snapshot.FloorY = Frame->Simulation.FloorY; Snapshot.WorldTime = Frame->WorldTime;
		Snapshot.Geometry = MoveTemp(Result);
		FScopeLock Lock(&Mailbox);
		if (!LatestSnapshot.IsSet() || LatestSnapshot->Geometry.Revision < Snapshot.Geometry.Revision)
		{
			LatestSnapshot = MoveTemp(Snapshot);
		}
	}
	// Only transforms/time are retained; discard old command/collider payloads.
	const uint64 LatestRevision = DispatchedRevision.Load();
	for (auto It = SubmittedFrames.CreateIterator(); It; ++It)
	{
		if (It.Key() + 128 < LatestRevision) { It.RemoveCurrent(); }
	}
}

void FSlimeGPUBackend::ProcessFrames_RenderThread(FRDGBuilder& GraphBuilder)
{
	check(IsInRenderingThread());
	if (!bInitialized)
	{
		Solver = MakeUnique<FSlimeGPUSolver>();
		Reconstruction = MakeUnique<FSlimeGPUReconstruction>();
		Solver->Initialize_RenderThread(MoveTemp(Initial));
		bInitialized = true;
	}
	Poll_RenderThread();
	TArray<FSlimeGPUBackendFrame> Frames;
	TArray<FAbsorb> Absorbs;
	{
		FScopeLock Lock(&Mailbox);
		Swap(Frames, PendingFrames);
		Swap(Absorbs, PendingAbsorbs);
	}
	int32 NextFrame = 0;
	const auto RunFrame = [&](FSlimeGPUBackendFrame& Frame)
	{
		Frame.Simulation.ControlledGroup = ControlledGroup ? GraphBuilder.RegisterExternalBuffer(ControlledGroup) : nullptr;
		Solver->AddSimulationPasses_RenderThread(GraphBuilder, Frame.Simulation);
		DispatchedSteps.Store(DispatchedSteps.Load() + Frame.Simulation.SubstepCount);
		DispatchedRevision.Store(Frame.Simulation.Revision);
		LastFrame = MoveTemp(Frame);
		bHaveFrame = true;
	};
	for (FAbsorb& Op : Absorbs)
	{
		while (Frames.IsValidIndex(NextFrame) && Frames[NextFrame].Simulation.Revision <= Op.PrecedingRevision)
		{
			RunFrame(Frames[NextFrame++]);
		}
		Op.Donor->ProcessFrames_RenderThread(GraphBuilder);
		const uint32 Offset = Solver->GetParticleCount_RenderThread();
		const bool bAbsorbed = Solver->Absorb_RenderThread(GraphBuilder, *Op.Donor->Solver,
			Op.OwnScale, Op.OwnOffset, Op.DonorScale, Op.DonorOffset, Offset);
		ensureMsgf(bAbsorbed, TEXT("Validated slime GPU absorption was rejected"));
		// RDG extraction writes into solver members at Execute(), after this
		// temporary operation list has gone away and the donor actor is destroyed.
		GraphBuilder.AddPostExecuteCallback([Donor = Op.Donor]() {});
		ControlledGroup.SafeRelease();
	}
	while (Frames.IsValidIndex(NextFrame))
	{
		RunFrame(Frames[NextFrame++]);
	}
}

bool FSlimeGPUBackend::BuildSurface_RenderThread(FRDGBuilder& GraphBuilder, FAscendSlimeGPUSurfaceInput& Out)
{
	if (bStopped.Load()) { return false; }
	ProcessFrames_RenderThread(GraphBuilder);
	if (!bHaveFrame) { return false; }
	FRDGBufferRef Particles = Solver->RegisterParticles_RenderThread(GraphBuilder);
	if (!Particles) { return false; }
	FSlimeGPUReconstructionInput Settings;
	Settings.ParticleCount = Solver->GetParticleCount_RenderThread();
	Settings.MaxBlocks = BlockCapacity;
	Settings.MaxSummaryFragments = SummaryCapacity;
	Settings.Threshold = LastFrame.Threshold;
	Settings.MinFragmentCells = LastFrame.MinFragmentCells;
	Settings.CorePosition = LastFrame.CorePosition;
	Settings.PreviousControlledGroup = ControlledGroup ? GraphBuilder.RegisterExternalBuffer(ControlledGroup) : nullptr;
	Settings.bUseAnisotropic = LastFrame.bAnisotropic;
	Settings.bRequestSummaryReadback = true;
	Settings.Revision = LastFrame.Simulation.Revision;
	FSlimeGPUReconstructionOutput Surface = Reconstruction->AddPasses_RenderThread(GraphBuilder, Particles, Settings);
	if (!Surface.Blocks || !Surface.Density || !Surface.ControlledGroup) { OverflowFlags.Store(32u); return false; }
	GraphBuilder.QueueBufferExtraction(Surface.ControlledGroup, &ControlledGroup);
	FSlimeGPUBackendFrame Metadata;
	Metadata.SimOrigin = LastFrame.SimOrigin; Metadata.SimScale = LastFrame.SimScale;
	Metadata.Simulation.FloorY = LastFrame.Simulation.FloorY; Metadata.WorldTime = LastFrame.WorldTime;
	SubmittedFrames.Add(Settings.Revision, MoveTemp(Metadata));
	Out.Blocks = Surface.Blocks; Out.Density = Surface.Density;
	Out.HashSlots = Surface.HashSlots; Out.CandidateKeys = Surface.CandidateKeys;
	Out.HashToBlock = Surface.HashToBlock; Out.Counters = Surface.Counters;
	Out.CellRoots = Surface.CellRoots; Out.RootMinParticle = Surface.RootMinParticle;
	Out.HitFlashSelection = Surface.HitFlashSelection;
	Out.HashCapacity = Surface.HashCapacity; Out.MaxBlocks = Surface.MaxBlocks;
	Out.VertexCapacity = VertexCapacity;
	Out.GridMin = FVector3f::ZeroVector;
	Out.SimOrigin = LastFrame.SimOrigin; Out.SimScale = LastFrame.SimScale;
	Out.FloorY = LastFrame.Simulation.FloorY; Out.Threshold = LastFrame.Threshold;
	Out.CellSize = .5f; Out.bFlipWinding = LastFrame.bFlipWinding;
	return true;
}

void FSlimeGPUBackend::SurfaceGenerated_RenderThread(FRDGBuilder& GraphBuilder, FRDGBufferRef SurfaceCounters)
{
	for (TUniquePtr<FSurfaceReadback>& Slot : SurfaceReadbacks)
	{
		if (!Slot) { Slot = MakeUnique<FSurfaceReadback>(); }
		if (Slot->bPending) { continue; }
		AddEnqueueCopyPass(GraphBuilder, &Slot->Buffer, SurfaceCounters, 2 * sizeof(uint32));
		Slot->bPending = true;
		Slot->SubmittedFrame = GFrameNumberRenderThread;
		return;
	}
}
