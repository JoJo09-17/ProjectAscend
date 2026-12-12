#pragma once

#include "CoreMinimal.h"
#include "AscendSlimeSurfaceComponent.h"
#include "SlimeGPUSolver.h"
#include "SlimeGPUReconstruction.h"

/** A complete game-frame submission. No UObject is accessed on the rendering thread. */
struct FSlimeGPUBackendFrame
{
	FSlimeGPUFrameInput Simulation;
	FVector SimOrigin = FVector::ZeroVector;
	float SimScale = 12.f;
	float Threshold = 1.f;
	uint32 MinFragmentCells = 40;
	FVector3f CorePosition = FVector3f::ZeroVector;
	bool bAnisotropic = true;
	bool bFlipWinding = false;
	double WorldTime = 0;
};

struct FSlimeGPUBackendSnapshot
{
	FSlimeGPUReconstructionReadback Geometry;
	FVector SimOrigin = FVector::ZeroVector;
	float SimScale = 12.f;
	float FloorY = 1.f;
	double WorldTime = 0;
};

/** GT/RT mailbox. GPU resources and readbacks are owned exclusively by the RT. */
class FSlimeGPUBackend final : public IAscendSlimeGPUSurfaceSource
{
public:
	explicit FSlimeGPUBackend(TArray<FSlimeGPUParticle> InitialParticles);
	virtual ~FSlimeGPUBackend() override;
	void Submit(FSlimeGPUBackendFrame Frame);
	void QueueCommand(const FSlimeGPUCommand& Command);
	bool TryGetSnapshot(FSlimeGPUBackendSnapshot& Out);
	bool QueueAbsorb(TSharedPtr<FSlimeGPUBackend, ESPMode::ThreadSafe> Donor,
		float OwnScale, FVector3f OwnOffset, float DonorScale, FVector3f DonorOffset);
	void Stop();
	void SetPaused(bool bPause) { bPaused.Store(bPause); }
	virtual bool IsSurfaceFrozen_RenderThread() const override { return bPaused.Load() && !bStopped.Load(); }
	uint64 GetDispatchedSteps() const { return DispatchedSteps.Load(); }
	uint64 GetDispatchedRevision() const { return DispatchedRevision.Load(); }
	uint32 GetOverflowFlags() const { return OverflowFlags.Load(); }
	uint32 GetVertexCount() const { return VertexCount.Load(); }
	uint32 GetParticleCount() const { return ExpectedParticleCount.Load(); }
	virtual bool BuildSurface_RenderThread(FRDGBuilder& GraphBuilder, FAscendSlimeGPUSurfaceInput& OutSurface) override;
	virtual void SurfaceGenerated_RenderThread(FRDGBuilder& GraphBuilder, FRDGBufferRef SurfaceCounters) override;

private:
	struct FAbsorb
	{
		TSharedPtr<FSlimeGPUBackend, ESPMode::ThreadSafe> Donor;
		float OwnScale = 1, DonorScale = 1;
		FVector3f OwnOffset = FVector3f::ZeroVector, DonorOffset = FVector3f::ZeroVector;
		uint64 PrecedingRevision = 0;
	};
	FCriticalSection Mailbox;
	TArray<FSlimeGPUBackendFrame> PendingFrames;
	TArray<FSlimeGPUCommand> PendingCommands;
	TArray<FAbsorb> PendingAbsorbs;
	TOptional<FSlimeGPUBackendSnapshot> LatestSnapshot;
	TAtomic<bool> bStopped{false};
	TAtomic<bool> bPaused{false};
	TAtomic<uint64> DispatchedSteps{0};
	TAtomic<uint64> DispatchedRevision{0};
	TAtomic<uint32> OverflowFlags{0};
	TAtomic<uint32> VertexCount{0};
	TAtomic<uint32> ExpectedParticleCount{0};
	TUniquePtr<FSlimeGPUSolver> Solver;
	TUniquePtr<FSlimeGPUReconstruction> Reconstruction;
	TArray<FSlimeGPUParticle> Initial;
	TRefCountPtr<FRDGPooledBuffer> ControlledGroup;
	TMap<uint64, FSlimeGPUBackendFrame> SubmittedFrames;
	FSlimeGPUBackendFrame LastFrame;
	uint32 BlockCapacity = 1024;
	uint32 SummaryCapacity = 128;
	uint32 VertexCapacity = 262144;
	uint64 LastSubmittedRevision = 0;
	struct FSurfaceReadback;
	TUniquePtr<FSurfaceReadback> SurfaceReadbacks[3];
	bool bInitialized = false;
	bool bHaveFrame = false;
	void ProcessFrames_RenderThread(FRDGBuilder& GraphBuilder);
	void Poll_RenderThread();
};
