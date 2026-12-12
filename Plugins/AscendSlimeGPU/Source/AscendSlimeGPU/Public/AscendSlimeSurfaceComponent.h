#pragma once

#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "RenderGraphFwd.h"
#include "AscendSlimeSurfaceComponent.generated.h"

/** CPU density upload used for the rendering-only backend and A/B verification. */
struct ASCENDSLIMEGPU_API FAscendSlimeSurfaceFrame
{
    TArray<FIntVector> BlockKeys;
    TArray<int32> BlockOffsets;
    TArray<float> Density;
    FVector3f GridMin = FVector3f::ZeroVector;
    FVector SimOrigin = FVector::ZeroVector;
    FBox WorldBounds = FBox(ForceInit);
    float Threshold = 1.f;
    float CellSize = .5f;
    float SimScale = 12.f;
    float FloorY = 1.f;
    bool bFlipWinding = true;
};

/** All buffers belong to the current graph. Density is already blurred. */
struct ASCENDSLIMEGPU_API FAscendSlimeGPUSurfaceInput
{
    FRDGBufferRef Blocks = nullptr;         // int4, compact active block keys
    FRDGBufferRef Density = nullptr;        // float, 64 samples per compact block
    FRDGBufferRef HashSlots = nullptr;      // uint, candidate index (0xffffffff = empty)
    FRDGBufferRef CandidateKeys = nullptr;  // int4
    FRDGBufferRef HashToBlock = nullptr;    // uint, compact block index per hash slot
    FRDGBufferRef Counters = nullptr;       // uint, [0] active blocks, [1] overflow
    FRDGBufferRef CellRoots = nullptr;
    FRDGBufferRef RootMinParticle = nullptr;
    FRDGBufferRef HitFlashSelection = nullptr; // uint[2]: selected stable group, hit token
    uint32 HashCapacity = 0;
    uint32 MaxBlocks = 0;
    uint32 VertexCapacity = 262144;         // bounded output pool; overflow produces zero draw, never OOB
    FVector3f GridMin = FVector3f::ZeroVector;
    FVector SimOrigin = FVector::ZeroVector;
    float Threshold = 1.f;
    float CellSize = .5f;
    float SimScale = 12.f;
    float FloorY = 1.f;
    bool bFlipWinding = true;
};

/** Backend owns commands, solver/reconstruction state and asynchronous gameplay summaries. */
class ASCENDSLIMEGPU_API IAscendSlimeGPUSurfaceSource
{
public:
    virtual ~IAscendSlimeGPUSurfaceSource() = default;
    // A paused simulation retains the last generated buffers and indirect draw.
    virtual bool IsSurfaceFrozen_RenderThread() const { return false; }
    virtual bool BuildSurface_RenderThread(FRDGBuilder& GraphBuilder, FAscendSlimeGPUSurfaceInput& OutSurface) = 0;
    // Optional asynchronous diagnostic copy. uint[2]: requested vertex count, overflow flag.
    virtual void SurfaceGenerated_RenderThread(FRDGBuilder& GraphBuilder, FRDGBufferRef SurfaceCounters) {}
};

/** Persistent scene proxy: compute-generated vertices are drawn without CPU readback. */
UCLASS(ClassGroup=(Rendering), meta=(BlueprintSpawnableComponent))
class ASCENDSLIMEGPU_API UAscendSlimeSurfaceComponent : public UMeshComponent
{
    GENERATED_BODY()
public:
    UAscendSlimeSurfaceComponent();
    bool SubmitSurface(const FAscendSlimeSurfaceFrame& Frame);
    void BindGPUFrameSource(TSharedPtr<IAscendSlimeGPUSurfaceSource, ESPMode::ThreadSafe> Source);
    void SetSurfaceWorldBounds(const FBox& WorldBounds);
    UFUNCTION(BlueprintCallable, Category="Slime|GPU") void ClearSurface();
    UFUNCTION(BlueprintPure, Category="Slime|GPU") static bool IsGPUBackendSupported();
    UFUNCTION(BlueprintPure, Category="Slime|GPU") int64 GetSubmittedSurfaceSerial() const { return SubmittedSerial; }
    UFUNCTION(BlueprintPure, Category="Slime|GPU") bool IsSurfaceRegistered() const { return IsRegistered(); }
    virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
    virtual int32 GetNumMaterials() const override { return 1; }
    virtual void SendRenderDynamicData_Concurrent() override;
private:
    FBox SurfaceWorldBounds = FBox(ForceInit);
    TSharedPtr<const FAscendSlimeSurfaceFrame, ESPMode::ThreadSafe> PendingFrame;
    TSharedPtr<IAscendSlimeGPUSurfaceSource, ESPMode::ThreadSafe> GPUFrameSource;
    int64 SubmittedSerial = 0;
};
