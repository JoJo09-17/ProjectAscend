#include "AscendWindRenderer.h"
#include "GlobalShader.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "ShaderParameterStruct.h"
#include "RHIStaticStates.h"

class FAscendWindVolumeCS final : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FAscendWindVolumeCS);
    SHADER_USE_PARAMETER_STRUCT(FAscendWindVolumeCS, FGlobalShader);
public:
    class FPass : SHADER_PERMUTATION_INT("WIND_PASS", 7);
    using FPermutationDomain = TShaderPermutationDomain<FPass>;
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture3D, InputVolume)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture3D<float4>, OutputVolume)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FWindMotor>, Motors)
        SHADER_PARAMETER(FIntVector, GridSize)
        SHADER_PARAMETER(FVector3f, HistoryMin)
        SHADER_PARAMETER(FVector3f, HistoryCellSize)
        SHADER_PARAMETER(FVector3f, CellSize)
        SHADER_PARAMETER(FVector3f, GridMin)
        SHADER_PARAMETER(FVector3f, EnvironmentWind)
        SHADER_PARAMETER(FVector3f, ShiftCells)
        SHADER_PARAMETER(float, DeltaSeconds)
        SHADER_PARAMETER(FVector3f, DiffusionFactors)
        SHADER_PARAMETER(uint32, MotorCount)
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FAscendWindVolumeCS, "/AscendWind/Private/WindField.usf", "MainCS", SF_Compute);

class FAscendWindPreviewCS final : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FAscendWindPreviewCS);
    SHADER_USE_PARAMETER_STRUCT(FAscendWindPreviewCS, FGlobalShader);
public:
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture3D, InputVolume)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputPreview)
        SHADER_PARAMETER(FIntVector, GridSize)
        SHADER_PARAMETER(float, PreviewVelocityScale)
        SHADER_PARAMETER(uint32, PreviewMode)
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FAscendWindPreviewCS, "/AscendWind/Private/WindPreview.usf", "MainCS", SF_Compute);

class FAscendWindNinjaPainterCS final : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FAscendWindNinjaPainterCS);
    SHADER_USE_PARAMETER_STRUCT(FAscendWindNinjaPainterCS, FGlobalShader);
public:
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, InputPainter)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputPainter)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FWindMotor>, Motors)
        SHADER_PARAMETER(FIntPoint, PainterSize)
        SHADER_PARAMETER(FVector3f, CanvasOrigin)
        SHADER_PARAMETER(FVector3f, CanvasAxisU)
        SHADER_PARAMETER(FVector3f, CanvasAxisV)
        SHADER_PARAMETER(float, DeltaSeconds)
        SHADER_PARAMETER(float, VelocityScale)
        SHADER_PARAMETER(uint32, MotorCount)
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FAscendWindNinjaPainterCS, "/AscendWind/Private/WindNinjaPainter.usf", "MainCS", SF_Compute);

void RenderAscendWindFrame(FRHICommandListImmediate& RHICmdList, FAscendWindFrame Frame)
{
    if (!Frame.Volumes[0].IsValid() || !Frame.Volumes[1].IsValid()) { return; }
    FRDGBuilder GraphBuilder(RHICmdList);
    FRDGTextureRef Volume[2] = {
        GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Frame.Volumes[0], TEXT("AscendWind.Output"))),
        GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Frame.Volumes[1], TEXT("AscendWind.Scratch")))
    };
    const FRDGBufferRef MotorBuffer = CreateStructuredBuffer(GraphBuilder, TEXT("AscendWind.Motors"), Frame.Motors);
    const FRDGBufferSRVRef MotorSRV = GraphBuilder.CreateSRV(MotorBuffer);
    const FIntVector GroupCount(FMath::DivideAndRoundUp(Frame.GridSize.X, 8), FMath::DivideAndRoundUp(Frame.GridSize.Y, 8), Frame.GridSize.Z);
    int32 Current = 0;
    auto AddVolumePass = [&](int32 Pass, bool bSwap)
    {
        const int32 Target = bSwap ? 1 - Current : Current;
        FAscendWindVolumeCS::FParameters* P = GraphBuilder.AllocParameters<FAscendWindVolumeCS::FParameters>();
        P->InputVolume = Volume[Pass == 1 ? 1 - Current : Current];
        if (Pass == 6 && Frame.History != Frame.Volumes[Current])
            P->InputVolume = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Frame.History, TEXT("AscendWind.History")));
        P->HistoryMin = Frame.HistoryMin;
        P->HistoryCellSize = Frame.HistoryCellSize;
        P->OutputVolume = GraphBuilder.CreateUAV(Volume[Target]);
        P->Motors = MotorSRV;
        P->GridSize = Frame.GridSize;
        P->CellSize = Frame.CellSize;
        P->GridMin = Frame.GridMin;
        P->EnvironmentWind = Frame.EnvironmentWind;
        P->ShiftCells = Frame.ShiftCells;
        P->DeltaSeconds = Frame.DeltaSeconds;
        P->DiffusionFactors = Frame.DiffusionFactors;
        P->MotorCount = Frame.Motors.Num();
        FAscendWindVolumeCS::FPermutationDomain Permutation;
        Permutation.Set<FAscendWindVolumeCS::FPass>(Pass);
        TShaderMapRef<FAscendWindVolumeCS> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel), Permutation);
        FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("AscendWind.Volume.%d", Pass), Shader, P, GroupCount);
        Current = Target;
    };

    if (Frame.History.IsValid()) { AddVolumePass(6, true); }
    else if (Frame.bInitialize) { AddVolumePass(1, false); }
    else if (Frame.bShift) { AddVolumePass(2, true); }
    if (Frame.bInjection && Frame.Motors.Num() > 0) { AddVolumePass(3, true); }
    if (Frame.bSimulation)
    {
        AddVolumePass(4, true);
        for (int32 I = 0; I < 3; ++I) { AddVolumePass(5, true); }
    }
    // Consumers always see Volume[0], regardless of internal pass parity.
    if (Current != 0) { AddVolumePass(0, true); }
    if (Frame.bPreview && Frame.Preview.IsValid())
    {
        FRDGTextureRef Preview = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Frame.Preview, TEXT("AscendWind.Preview")));
        FAscendWindPreviewCS::FParameters* P = GraphBuilder.AllocParameters<FAscendWindPreviewCS::FParameters>();
        P->InputVolume = Volume[0];
        P->OutputPreview = GraphBuilder.CreateUAV(Preview);
        P->GridSize = Frame.GridSize;
        P->PreviewVelocityScale = Frame.PreviewVelocityScale;
        P->PreviewMode = Frame.PreviewMode;
        TShaderMapRef<FAscendWindPreviewCS> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
        FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("AscendWind.Preview"), Shader, P,
            FIntVector(FMath::DivideAndRoundUp(Frame.GridSize.X * Frame.GridSize.Z, 8), FMath::DivideAndRoundUp(Frame.GridSize.Y, 8), 1));
    }
    GraphBuilder.Execute();
}

void RenderAscendWindNinjaPainter(FRHICommandListImmediate& RHICmdList, FAscendWindNinjaPainterFrame Frame)
{
    if (!Frame.Input.IsValid() || !Frame.Scratch.IsValid() || Frame.Size.X <= 0 || Frame.Size.Y <= 0 || Frame.Motors.IsEmpty()) { return; }
    FRDGBuilder GraphBuilder(RHICmdList);
    FRDGTextureRef Input = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Frame.Input, TEXT("AscendWind.NinjaPainter")));
    FRDGTextureRef Scratch = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Frame.Scratch, TEXT("AscendWind.NinjaScratch")));
    const FRDGBufferRef MotorBuffer = CreateStructuredBuffer(GraphBuilder, TEXT("AscendWind.NinjaMotors"), Frame.Motors);
    FAscendWindNinjaPainterCS::FParameters* P = GraphBuilder.AllocParameters<FAscendWindNinjaPainterCS::FParameters>();
    P->InputPainter = Input;
    P->OutputPainter = GraphBuilder.CreateUAV(Scratch);
    P->Motors = GraphBuilder.CreateSRV(MotorBuffer);
    P->PainterSize = Frame.Size;
    P->CanvasOrigin = Frame.Origin;
    P->CanvasAxisU = Frame.AxisU;
    P->CanvasAxisV = Frame.AxisV;
    P->DeltaSeconds = Frame.DeltaSeconds;
    P->VelocityScale = Frame.VelocityScale;
    P->MotorCount = Frame.Motors.Num();
    TShaderMapRef<FAscendWindNinjaPainterCS> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
    FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("AscendWind.NinjaPainter"), Shader, P,
        FIntVector(FMath::DivideAndRoundUp(Frame.Size.X, 8), FMath::DivideAndRoundUp(Frame.Size.Y, 8), 1));
    if (Frame.bCopyBack) AddCopyTexturePass(GraphBuilder, Scratch, Input);
    GraphBuilder.Execute();
}
