#include "AscendSlimeSurfaceComponent.h"

#include "Engine/Engine.h"
#include "GlobalShader.h"
#include "LocalVertexFactory.h"
#include "Materials/Material.h"
#include "MaterialShared.h"
#include "MeshBatch.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveUniformShaderParametersBuilder.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "SceneManagement.h"
#include "SceneInterface.h"
#include "SceneViewExtension.h"
#include "ShaderParameterStruct.h"

DEFINE_LOG_CATEGORY_STATIC(LogAscendSlimeSurface, Log, All);

BEGIN_SHADER_PARAMETER_STRUCT(FAscendSlimeSurfaceParameters, )
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<int4>, Blocks)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, Density)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, HashSlots)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<int4>, CandidateKeys)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, HashToBlock)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, Counters)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, CellRoots)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, RootMinParticle)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, HitFlashSelection)
    SHADER_PARAMETER(uint32, HasHitFlashConnectivity)
    SHADER_PARAMETER_RDG_BUFFER_UAV(RWBuffer<float>, OutputPositions)
    SHADER_PARAMETER_RDG_BUFFER_UAV(RWBuffer<float4>, OutputTangents)
    SHADER_PARAMETER_RDG_BUFFER_UAV(RWBuffer<float2>, OutputUVs)
    SHADER_PARAMETER_RDG_BUFFER_UAV(RWBuffer<uint>, OutputIndices)
    SHADER_PARAMETER_RDG_BUFFER_UAV(RWBuffer<uint>, OutputArgs)
    SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, SurfaceCounters)
    SHADER_PARAMETER(uint32, HashCapacity)
    SHADER_PARAMETER(uint32, MaxBlocks)
    SHADER_PARAMETER(uint32, DispatchGroupsX)
    SHADER_PARAMETER(uint32, VertexCapacity)
    SHADER_PARAMETER(uint32, FlipWinding)
    SHADER_PARAMETER(float, Threshold)
    SHADER_PARAMETER(float, CellSize)
    SHADER_PARAMETER(float, SimScale)
    SHADER_PARAMETER(float, FloorY)
    SHADER_PARAMETER(FVector3f, GridMin)
    SHADER_PARAMETER(FVector3f, SimOrigin)
END_SHADER_PARAMETER_STRUCT()

class FAscendSlimeEmitSurfaceCS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FAscendSlimeEmitSurfaceCS);
    SHADER_USE_PARAMETER_STRUCT(FAscendSlimeEmitSurfaceCS, FGlobalShader);
    using FParameters = FAscendSlimeSurfaceParameters;
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6); }
};
class FAscendSlimeFinalizeSurfaceCS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FAscendSlimeFinalizeSurfaceCS);
    SHADER_USE_PARAMETER_STRUCT(FAscendSlimeFinalizeSurfaceCS, FGlobalShader);
    using FParameters = FAscendSlimeSurfaceParameters;
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM6); }
};
IMPLEMENT_GLOBAL_SHADER(FAscendSlimeEmitSurfaceCS, "/Plugin/AscendSlimeGPU/SlimeSurface.usf", "EmitSurfaceCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FAscendSlimeFinalizeSurfaceCS, "/Plugin/AscendSlimeGPU/SlimeSurface.usf", "FinalizeSurfaceCS", SF_Compute);

namespace AscendSlimeSurfacePrivate
{
    // Output allocations are explicit budgets; all counters and products are checked before use.
    constexpr uint32 MaxVertices = 2097152;
    constexpr uint32 MaxVerticesPerBlock = 125 * 15;
    class FSurfaceProxy;
    TSet<FSurfaceProxy*> Proxies; // render thread only
    TSharedPtr<FSceneViewExtensionBase, ESPMode::ThreadSafe> Extension;
    FDelegateHandle EngineInitHandle;

    uint32 HashKey(const FIntVector& Key)
    {
        // Must match SlimeReconstructionCommon.ush (verified by the shared reconstruction implementation).
        uint32 Hash = uint32(Key.X) * 73856093u ^ uint32(Key.Y) * 19349663u ^ uint32(Key.Z) * 83492791u;
        Hash ^= Hash >> 16;
        Hash *= 0x7feb352du;
        return Hash ^ (Hash >> 15);
    }

    FAscendSlimeGPUSurfaceInput UploadDensity(FRDGBuilder& Graph, const FAscendSlimeSurfaceFrame& Frame)
    {
        const int32 Count = Frame.BlockKeys.Num();
        const uint32 HashCapacity = FMath::RoundUpToPowerOfTwo(FMath::Max(4, Count * 2));
        TArray<FIntVector4> Keys;
        TArray<uint32> Slots, ToBlock, Counters;
        TArray<float> Density;
        Keys.Reserve(FMath::Max(Count, 1));
        Slots.Init(MAX_uint32, HashCapacity);
        ToBlock.Init(MAX_uint32, HashCapacity);
        Density.SetNumZeroed(FMath::Max(Count * 64, 1));
        for (int32 I = 0; I < Count; ++I)
        {
            const FIntVector& Key = Frame.BlockKeys[I];
            Keys.Emplace(Key.X, Key.Y, Key.Z, 0);
            FMemory::Memcpy(Density.GetData() + I * 64, Frame.Density.GetData() + Frame.BlockOffsets[I], 64 * sizeof(float));
            uint32 Slot = HashKey(Key) & (HashCapacity - 1);
            while (Slots[Slot] != MAX_uint32) { Slot = (Slot + 1) & (HashCapacity - 1); }
            Slots[Slot] = I;
            ToBlock[Slot] = I;
        }
        if (Keys.IsEmpty()) { Keys.Add(FIntVector4(0,0,0,0)); }
        Counters.Init(0u, 8);
        Counters[0] = Count;
        FAscendSlimeGPUSurfaceInput Input;
        Input.Blocks = CreateStructuredBuffer(Graph, TEXT("Slime.Surface.Blocks"), Keys);
        Input.CandidateKeys = Input.Blocks;
        Input.HashSlots = CreateStructuredBuffer(Graph, TEXT("Slime.Surface.HashSlots"), Slots);
        Input.HashToBlock = CreateStructuredBuffer(Graph, TEXT("Slime.Surface.HashToBlock"), ToBlock);
        Input.Counters = CreateStructuredBuffer(Graph, TEXT("Slime.Surface.Counters"), Counters);
        Input.Density = CreateStructuredBuffer(Graph, TEXT("Slime.Surface.Density"), Density);
        Input.HashCapacity = HashCapacity;
        Input.MaxBlocks = FMath::Max(Count, 1);
        Input.VertexCapacity = FMath::Max(3u, uint32(Count) * MaxVerticesPerBlock);
        Input.Threshold = Frame.Threshold;
        Input.CellSize = Frame.CellSize;
        Input.GridMin = Frame.GridMin;
        Input.SimOrigin = Frame.SimOrigin;
        Input.SimScale = Frame.SimScale;
        Input.FloorY = Frame.FloorY;
        Input.bFlipWinding = Frame.bFlipWinding;
        return Input;
    }

    class FSurfaceProxy final : public FPrimitiveSceneProxy
    {
    public:
        FSurfaceProxy(UAscendSlimeSurfaceComponent* Component,
            TSharedPtr<const FAscendSlimeSurfaceFrame, ESPMode::ThreadSafe> Frame,
            TSharedPtr<IAscendSlimeGPUSurfaceSource, ESPMode::ThreadSafe> Source)
            : FPrimitiveSceneProxy(Component), VertexFactory(GetScene().GetFeatureLevel(), "AscendSlimeSurface"),
              Material(Component->GetMaterial(0)), MaterialRelevance(Component->GetMaterialRelevance(GetScene().GetShaderPlatform())),
              PendingFrame(MoveTemp(Frame)), FrameSource(MoveTemp(Source))
        {
            if (!Material) { Material = UMaterial::GetDefaultMaterial(MD_Surface); }
            bWillEverBeLit = true;
        }
        virtual SIZE_T GetTypeHash() const override { static size_t Unique; return reinterpret_cast<SIZE_T>(&Unique); }
        virtual uint32 GetMemoryFootprint() const override { return sizeof(*this) + GetAllocatedSize(); }
        virtual void CreateRenderThreadResources(FRHICommandListBase& RHICmdList) override { Proxies.Add(this); }
        virtual void DestroyRenderThreadResources() override
        {
            Proxies.Remove(this);
            VertexFactory.ReleaseResource();
            PositionVertex.ReleaseResource();
            TangentVertex.ReleaseResource();
            UVVertex.ReleaseResource();
            IndexBuffer.ReleaseResource();
            Positions.SafeRelease(); Tangents.SafeRelease(); UVs.SafeRelease(); Indices.SafeRelease(); Args.SafeRelease();
            PendingFrame.Reset(); FrameSource.Reset();
        }
        void SetFrame(TSharedPtr<const FAscendSlimeSurfaceFrame, ESPMode::ThreadSafe> Frame,
            TSharedPtr<IAscendSlimeGPUSurfaceSource, ESPMode::ThreadSafe> Source)
        {
            PendingFrame = MoveTemp(Frame);
            FrameSource = MoveTemp(Source);
            bCPUFrameDirty = true;
        }
        void Render(FRDGBuilder& Graph, uint32 FrameNumber)
        {
            if (LastRenderFrame == FrameNumber) { return; }
            LastRenderFrame = FrameNumber;
            FAscendSlimeGPUSurfaceInput Input;
            if (FrameSource)
            {
                // A reset while inactive still needs its first surface. Once
                // generated, freezing keeps the same buffers and draw args.
                if (bHasSurface && FrameSource->IsSurfaceFrozen_RenderThread()) { return; }
                if (!FrameSource->BuildSurface_RenderThread(Graph, Input)) { bHasSurface = false; return; }
            }
            else
            {
                if (!bCPUFrameDirty) { return; }
                bCPUFrameDirty = false;
                if (!PendingFrame || PendingFrame->BlockKeys.IsEmpty()) { bHasSurface = false; return; }
                Input = UploadDensity(Graph, *PendingFrame);
            }
            if (!Input.Blocks || !Input.Density || !Input.CandidateKeys || !Input.HashSlots || !Input.HashToBlock || !Input.Counters
                || Input.MaxBlocks == 0 || uint64(Input.MaxBlocks) * MaxVerticesPerBlock > MAX_uint32 || Input.HashCapacity == 0
                || Input.VertexCapacity == 0 || Input.VertexCapacity > MaxVertices)
            {
                bHasSurface = false;
                return;
            }
            EnsureCapacity(Graph.RHICmdList, Input.VertexCapacity);
            FRDGBufferRef P = Graph.RegisterExternalBuffer(Positions);
            FRDGBufferRef T = Graph.RegisterExternalBuffer(Tangents);
            FRDGBufferRef U = Graph.RegisterExternalBuffer(UVs);
            FRDGBufferRef I = Graph.RegisterExternalBuffer(Indices);
            FRDGBufferRef A = Graph.RegisterExternalBuffer(Args);
            FRDGBufferRef Counts = Graph.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(uint32), 2), TEXT("Slime.Surface.EmissionCounters"));
            AddClearUAVPass(Graph, Graph.CreateUAV(Counts), 0u);
            FAscendSlimeSurfaceParameters* Parameters = Graph.AllocParameters<FAscendSlimeSurfaceParameters>();
            Parameters->Blocks = Graph.CreateSRV(Input.Blocks);
            Parameters->Density = Graph.CreateSRV(Input.Density);
            Parameters->HashSlots = Graph.CreateSRV(Input.HashSlots);
            Parameters->CandidateKeys = Graph.CreateSRV(Input.CandidateKeys);
            Parameters->HashToBlock = Graph.CreateSRV(Input.HashToBlock);
            Parameters->Counters = Graph.CreateSRV(Input.Counters);
            const bool bHasFlash = Input.CellRoots && Input.RootMinParticle && Input.HitFlashSelection;
            FRDGBufferRef EmptyFlash = nullptr;
            if (!bHasFlash)
            {
                EmptyFlash = Graph.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(4, 2), TEXT("Slime.Surface.NoHitFlash"));
                AddClearUAVPass(Graph, Graph.CreateUAV(EmptyFlash), MAX_uint32);
            }
            Parameters->CellRoots = Graph.CreateSRV(bHasFlash ? Input.CellRoots : EmptyFlash);
            Parameters->RootMinParticle = Graph.CreateSRV(bHasFlash ? Input.RootMinParticle : EmptyFlash);
            Parameters->HitFlashSelection = Graph.CreateSRV(bHasFlash ? Input.HitFlashSelection : EmptyFlash);
            Parameters->HasHitFlashConnectivity = bHasFlash ? 1u : 0u;
            Parameters->OutputPositions = Graph.CreateUAV(P, PF_R32_FLOAT);
            Parameters->OutputTangents = Graph.CreateUAV(T, PF_A32B32G32R32F);
            Parameters->OutputUVs = Graph.CreateUAV(U, PF_G32R32F);
            Parameters->OutputIndices = Graph.CreateUAV(I, PF_R32_UINT);
            Parameters->OutputArgs = Graph.CreateUAV(A, PF_R32_UINT);
            Parameters->SurfaceCounters = Graph.CreateUAV(Counts);
            Parameters->HashCapacity = Input.HashCapacity;
            Parameters->MaxBlocks = Input.MaxBlocks;
            Parameters->DispatchGroupsX = FMath::Min(Input.MaxBlocks, 65535u);
            Parameters->VertexCapacity = Capacity;
            Parameters->FlipWinding = Input.bFlipWinding;
            Parameters->Threshold = Input.Threshold;
            Parameters->CellSize = Input.CellSize;
            Parameters->GridMin = Input.GridMin;
            Parameters->SimOrigin = FVector3f(Input.SimOrigin);
            Parameters->SimScale = Input.SimScale;
            Parameters->FloorY = Input.FloorY;
            FAscendSlimeSurfaceParameters* Finalize = Graph.AllocParameters<FAscendSlimeSurfaceParameters>();
            *Finalize = *Parameters;
            TShaderMapRef<FAscendSlimeEmitSurfaceCS> Emit(GetGlobalShaderMap(GetScene().GetFeatureLevel()));
            FComputeShaderUtils::AddPass(Graph, RDG_EVENT_NAME("Slime.Surface.Emit"), Emit, Parameters,
                FIntVector(Parameters->DispatchGroupsX, FMath::DivideAndRoundUp(Input.MaxBlocks, Parameters->DispatchGroupsX), 1));
            TShaderMapRef<FAscendSlimeFinalizeSurfaceCS> FinalizeShader(GetGlobalShaderMap(GetScene().GetFeatureLevel()));
            FComputeShaderUtils::AddPass(Graph, RDG_EVENT_NAME("Slime.Surface.DrawArgs"), FinalizeShader, Finalize, FIntVector(1,1,1));
            if (FrameSource) { FrameSource->SurfaceGenerated_RenderThread(Graph, Counts); }
            // Mesh draws are external RDG consumers. Explicitly transition/retain compute output.
            Graph.UseExternalAccessMode(P, ERHIAccess::VertexOrIndexBuffer | ERHIAccess::SRVGraphics);
            Graph.UseExternalAccessMode(T, ERHIAccess::VertexOrIndexBuffer | ERHIAccess::SRVGraphics);
            Graph.UseExternalAccessMode(U, ERHIAccess::VertexOrIndexBuffer | ERHIAccess::SRVGraphics);
            Graph.UseExternalAccessMode(I, ERHIAccess::VertexOrIndexBuffer);
            Graph.UseExternalAccessMode(A, ERHIAccess::IndirectArgs);
            bHasSurface = true;
        }
        virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily,
            uint32 VisibilityMap, FMeshElementCollector& Collector) const override
        {
            if (!bHasSurface || !VertexFactory.IsInitialized() || !Args) { return; }
            for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ++ViewIndex)
            {
                if (!(VisibilityMap & (1u << ViewIndex))) { continue; }
                FMeshBatch& Mesh = Collector.AllocateMesh();
                Mesh.VertexFactory = &VertexFactory;
                Mesh.MaterialRenderProxy = Material->GetRenderProxy();
                Mesh.ReverseCulling = IsLocalToWorldDeterminantNegative();
                Mesh.Type = PT_TriangleList;
                Mesh.DepthPriorityGroup = SDPG_World;
                Mesh.bCanApplyViewModeOverrides = false;
                FMeshBatchElement& Element = Mesh.Elements[0];
                Element.IndexBuffer = &IndexBuffer;
                Element.IndirectArgsBuffer = Args->GetRHI();
                Element.IndirectArgsOffset = 0;
                Element.NumPrimitives = 0;
                Element.FirstIndex = 0;
                Element.MinVertexIndex = 0;
                Element.MaxVertexIndex = Capacity - 1;
                FDynamicPrimitiveUniformBuffer& Primitive = Collector.AllocateOneFrameResource<FDynamicPrimitiveUniformBuffer>();
                FPrimitiveUniformShaderParametersBuilder Builder;
                BuildUniformShaderParameters(Builder);
                Primitive.Set(Collector.GetRHICommandList(), Builder);
                Element.PrimitiveUniformBufferResource = &Primitive.UniformBuffer;
                Collector.AddMesh(ViewIndex, Mesh);
            }
        }
        virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
        {
            FPrimitiveViewRelevance Result;
            Result.bDrawRelevance = IsShown(View);
            Result.bDynamicRelevance = true;
            Result.bShadowRelevance = IsShadowCast(View);
            Result.bRenderInMainPass = ShouldRenderInMainPass();
            Result.bRenderCustomDepth = ShouldRenderCustomDepth();
            Result.bUsesLightingChannels = GetLightingChannelMask() != GetDefaultLightingChannelMask();
            Result.bTranslucentSelfShadow = bCastVolumetricTranslucentShadow;
            MaterialRelevance.SetPrimitiveViewRelevance(Result);
            Result.bVelocityRelevance = DrawsVelocity() && Result.bOpaque && Result.bRenderInMainPass;
            return Result;
        }
        virtual bool CanBeOccluded() const override { return !MaterialRelevance.bDisableDepthTest; }
    private:
        void EnsureCapacity(FRHICommandListBase& RHICmdList, uint32 Required)
        {
            if (Capacity >= Required) { return; }
            Capacity = FMath::Min(MaxVertices, FMath::RoundUpToPowerOfTwo(Required));
            AllocatePooledBuffer(FRDGBufferDesc::CreateBufferDesc(sizeof(float), Capacity * 3), Positions, TEXT("Slime.Surface.Positions"));
            AllocatePooledBuffer(FRDGBufferDesc::CreateBufferDesc(sizeof(FVector4f), Capacity * 2), Tangents, TEXT("Slime.Surface.Tangents"));
            AllocatePooledBuffer(FRDGBufferDesc::CreateBufferDesc(sizeof(FVector2f), Capacity), UVs, TEXT("Slime.Surface.UVs"));
            FRDGBufferDesc IndexDesc = FRDGBufferDesc::CreateBufferDesc(sizeof(uint32), Capacity);
            IndexDesc.Usage &= ~BUF_VertexBuffer;
            IndexDesc.Usage |= BUF_IndexBuffer;
            AllocatePooledBuffer(IndexDesc, Indices, TEXT("Slime.Surface.Indices"));
            AllocatePooledBuffer(FRDGBufferDesc::CreateIndirectDesc<FRHIDrawIndexedIndirectParameters>(), Args, TEXT("Slime.Surface.DrawArgs"));
            PositionVertex.VertexBufferRHI = Positions->GetRHI();
            TangentVertex.VertexBufferRHI = Tangents->GetRHI();
            UVVertex.VertexBufferRHI = UVs->GetRHI();
            IndexBuffer.IndexBufferRHI = Indices->GetRHI();
            // Mesh draw validation and depth/shadow streams require initialized
            // render-resource wrappers, even though RDG owns their RHI storage.
            if (!PositionVertex.IsInitialized()) { PositionVertex.InitResource(RHICmdList); }
            if (!TangentVertex.IsInitialized()) { TangentVertex.InitResource(RHICmdList); }
            if (!UVVertex.IsInitialized()) { UVVertex.InitResource(RHICmdList); }
            if (!IndexBuffer.IsInitialized()) { IndexBuffer.InitResource(RHICmdList); }
            FLocalVertexFactory::FDataType Data;
            Data.PositionComponent = FVertexStreamComponent(&PositionVertex, 0, sizeof(FVector3f), VET_Float3);
            Data.PositionComponentSRV = Positions->GetOrCreateSRV(RHICmdList, FRHIBufferSRVCreateInfo(PF_R32_FLOAT));
            Data.TangentBasisComponents[0] = FVertexStreamComponent(&TangentVertex, 0, 2*sizeof(FVector4f), VET_Float4);
            Data.TangentBasisComponents[1] = FVertexStreamComponent(&TangentVertex, sizeof(FVector4f), 2*sizeof(FVector4f), VET_Float4);
            Data.TangentsSRV = Tangents->GetOrCreateSRV(RHICmdList, FRHIBufferSRVCreateInfo(PF_A32B32G32R32F));
            Data.TextureCoordinates.Add(FVertexStreamComponent(&UVVertex, 0, sizeof(FVector2f), VET_Float2));
            Data.TextureCoordinatesSRV = UVs->GetOrCreateSRV(RHICmdList, FRHIBufferSRVCreateInfo(PF_G32R32F));
            Data.NumTexCoords = 1;
            Data.LightMapCoordinateIndex = 0;
            Data.ColorIndexMask = 0;
            VertexFactory.SetData(RHICmdList, Data);
            if (!VertexFactory.IsInitialized()) { VertexFactory.InitResource(RHICmdList); }
        }
        FLocalVertexFactory VertexFactory;
        FVertexBuffer PositionVertex, TangentVertex, UVVertex;
        FIndexBuffer IndexBuffer;
        TRefCountPtr<FRDGPooledBuffer> Positions, Tangents, UVs, Indices, Args;
        UMaterialInterface* Material;
        FMaterialRelevance MaterialRelevance;
        TSharedPtr<const FAscendSlimeSurfaceFrame, ESPMode::ThreadSafe> PendingFrame;
        TSharedPtr<IAscendSlimeGPUSurfaceSource, ESPMode::ThreadSafe> FrameSource;
        uint32 Capacity = 0;
        uint32 LastRenderFrame = MAX_uint32;
        bool bCPUFrameDirty = true;
        bool bHasSurface = false;
    };

    class FSurfaceExtension final : public FSceneViewExtensionBase
    {
    public:
        FSurfaceExtension(const FAutoRegister& AutoRegister) : FSceneViewExtensionBase(AutoRegister) {}
        virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override {}
        virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override {}
        virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override {}
        virtual void PreRenderViewFamily_RenderThread(FRDGBuilder& Graph, FSceneViewFamily& Family) override
        {
            for (FSurfaceProxy* Proxy : Proxies)
            {
                if (&Proxy->GetScene() == Family.Scene) { Proxy->Render(Graph, GFrameNumberRenderThread); }
            }
        }
    };
}

void StartAscendSlimeSurfaceRendering()
{
    using namespace AscendSlimeSurfacePrivate;
    EngineInitHandle = FCoreDelegates::OnPostEngineInit.AddLambda([]
    {
        if (FApp::CanEverRender()) { Extension = FSceneViewExtensions::NewExtension<FSurfaceExtension>(); }
    });
}
void StopAscendSlimeSurfaceRendering()
{
    FCoreDelegates::OnPostEngineInit.Remove(AscendSlimeSurfacePrivate::EngineInitHandle);
    AscendSlimeSurfacePrivate::Extension.Reset();
}

UAscendSlimeSurfaceComponent::UAscendSlimeSurfaceComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
    SetAbsolute(true, true, true);
    CastShadow = true;
    bVisibleInRayTracing = false; // Dynamic GPU topology has no CPU triangle count / BLAS in this backend.
}

bool UAscendSlimeSurfaceComponent::IsGPUBackendSupported()
{
    return FApp::CanEverRender() && GDynamicRHI && GMaxRHIFeatureLevel >= ERHIFeatureLevel::SM6;
}

bool UAscendSlimeSurfaceComponent::SubmitSurface(const FAscendSlimeSurfaceFrame& Frame)
{
    using namespace AscendSlimeSurfacePrivate;
    if (!IsGPUBackendSupported() || Frame.BlockOffsets.Num() != Frame.BlockKeys.Num()
        || uint64(Frame.BlockKeys.Num()) * MaxVerticesPerBlock > MaxVertices
        || !FMath::IsFinite(Frame.Threshold) || !FMath::IsFinite(Frame.CellSize) || Frame.CellSize <= 0
        || !FMath::IsFinite(Frame.SimScale) || Frame.SimScale <= 0 || !FMath::IsFinite(Frame.FloorY)
        || Frame.GridMin.ContainsNaN() || Frame.SimOrigin.ContainsNaN()) { return false; }
    for (const int32 Offset : Frame.BlockOffsets)
    {
        if (Offset < 0 || int64(Offset) + 64 > Frame.Density.Num()) { return false; }
    }
    PendingFrame = MakeShared<FAscendSlimeSurfaceFrame, ESPMode::ThreadSafe>(Frame);
    GPUFrameSource.Reset();
    ++SubmittedSerial;
    SetSurfaceWorldBounds(Frame.WorldBounds);
    MarkRenderDynamicDataDirty();
    return true;
}

void UAscendSlimeSurfaceComponent::BindGPUFrameSource(TSharedPtr<IAscendSlimeGPUSurfaceSource, ESPMode::ThreadSafe> Source)
{
    GPUFrameSource = MoveTemp(Source);
    PendingFrame.Reset();
    MarkRenderDynamicDataDirty();
}

void UAscendSlimeSurfaceComponent::SetSurfaceWorldBounds(const FBox& WorldBounds)
{
    SurfaceWorldBounds = WorldBounds;
    UpdateBounds();
    MarkRenderTransformDirty();
}

void UAscendSlimeSurfaceComponent::ClearSurface()
{
    PendingFrame.Reset();
    GPUFrameSource.Reset();
    ++SubmittedSerial;
    MarkRenderDynamicDataDirty();
}

FBoxSphereBounds UAscendSlimeSurfaceComponent::CalcBounds(const FTransform& LocalToWorld) const
{
    return SurfaceWorldBounds.IsValid ? FBoxSphereBounds(SurfaceWorldBounds) : FBoxSphereBounds(FSphere(FVector::ZeroVector, 1.0));
}

FPrimitiveSceneProxy* UAscendSlimeSurfaceComponent::CreateSceneProxy()
{
    if (!IsGPUBackendSupported()) { return nullptr; }
    return new AscendSlimeSurfacePrivate::FSurfaceProxy(this, PendingFrame, GPUFrameSource);
}

void UAscendSlimeSurfaceComponent::SendRenderDynamicData_Concurrent()
{
    Super::SendRenderDynamicData_Concurrent();
    if (SceneProxy)
    {
        auto* Proxy = static_cast<AscendSlimeSurfacePrivate::FSurfaceProxy*>(SceneProxy);
        ENQUEUE_RENDER_COMMAND(AscendSlimeUpdateSurface)(
            [Proxy, Frame = PendingFrame, Source = GPUFrameSource](FRHICommandListImmediate& RHICmdList) mutable
            { Proxy->SetFrame(MoveTemp(Frame), MoveTemp(Source)); });
    }
}
