#include "NinjaStencilDensity.h"
#include "Modules/ModuleManager.h"
#include "PixelShaderUtils.h"
#include "SceneView.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, FluidNinjaShaders)

class FNinjaStencilDensityPS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FNinjaStencilDensityPS);
    SHADER_USE_PARAMETER_STRUCT(FNinjaStencilDensityPS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE_SRV(Texture2D<uint2>, PlayerStencil)
        SHADER_PARAMETER(FVector4f, ClipOrigin)
        SHADER_PARAMETER(FVector4f, ClipU)
        SHADER_PARAMETER(FVector4f, ClipV)
        SHADER_PARAMETER(FVector4f, StencilRect)
        SHADER_PARAMETER(FVector2f, InvSimSize)
        SHADER_PARAMETER(uint32, StencilID)
        SHADER_PARAMETER(float, Density)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FNinjaStencilDensityPS, "/Project/PlayerStencilDensity.usf", "MainPS", SF_Pixel);

void DrawNinjaStencilDensity(FRHICommandListImmediate& Cmd, const FTextureRHIRef& Target,
    const TRefCountPtr<IPooledRenderTarget>& Stencil, EPixelFormat StencilFormat, const FMatrix& ViewProjection,
    const FIntRect& Rect, FVector Origin, FVector AxisU, FVector AxisV, uint8 ID, float Density)
{
    FRDGBuilder Graph(Cmd);
    auto* Output = Graph.RegisterExternalTexture(CreateRenderTarget(Target, TEXT("NinjaComposite")));
    auto* Input = Graph.RegisterExternalTexture(Stencil);
    auto Desc = FRDGTextureSRVDesc::Create(Input);
    Desc.Format = StencilFormat;
    auto* P = Graph.AllocParameters<FNinjaStencilDensityPS::FParameters>();
    P->PlayerStencil = Graph.CreateSRV(Desc);
    P->ClipOrigin = FVector4f(ViewProjection.TransformPosition(Origin));
    P->ClipU = FVector4f(ViewProjection.TransformVector(AxisU));
    P->ClipV = FVector4f(ViewProjection.TransformVector(AxisV));
    P->StencilRect = FVector4f(Rect.Min.X, Rect.Min.Y, Rect.Width(), Rect.Height());
    const FIntPoint Size = Output->Desc.Extent;
    P->InvSimSize = FVector2f(1.f / Size.X, 1.f / Size.Y);
    P->StencilID = ID;
    P->Density = Density;
    P->RenderTargets[0] = FRenderTargetBinding(Output, ERenderTargetLoadAction::ELoad);
    auto* Map = GetGlobalShaderMap(GMaxRHIFeatureLevel);
    TShaderMapRef<FNinjaStencilDensityPS> Shader(Map);
    FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("Ninja Player Stencil Density"),
        Shader, P, FIntRect(FIntPoint::ZeroValue, Size),
        TStaticBlendState<CW_BLUE, BO_Add, BF_One, BF_One>::GetRHI());
    Graph.Execute();
}

class FNinjaTrailDensityPS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FNinjaTrailDensityPS);
    SHADER_USE_PARAMETER_STRUCT(FNinjaTrailDensityPS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER(FVector4f, Segment)
        SHADER_PARAMETER(FVector4f, Brush)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FNinjaTrailDensityPS, "/Project/NinjaTrailDensity.usf", "MainPS", SF_Pixel);

void DrawNinjaTrailDensity(FRHICommandListImmediate& Cmd, const FTextureRHIRef& Target, FVector4f Segment, float Radius, float Density)
{
    if (!Target) return;
    FRDGBuilder Graph(Cmd);
    auto* Output = Graph.RegisterExternalTexture(CreateRenderTarget(Target, TEXT("NinjaComposite")));
    const FIntPoint Size = Output->Desc.Extent;
    auto* P = Graph.AllocParameters<FNinjaTrailDensityPS::FParameters>();
    P->Segment = Segment;
    P->Brush = FVector4f(Radius, Density, 1.f/Size.X, 1.f/Size.Y);
    P->RenderTargets[0] = FRenderTargetBinding(Output, ERenderTargetLoadAction::ELoad);
    auto* Map = GetGlobalShaderMap(GMaxRHIFeatureLevel);
    FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("Ninja Trail Density"),
        TShaderMapRef<FNinjaTrailDensityPS>(Map), P, FIntRect(FIntPoint::ZeroValue, Size),
        TStaticBlendState<CW_BLUE, BO_Add, BF_One, BF_One>::GetRHI());
    Graph.Execute();
}

class FNinjaScreenFirePS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FNinjaScreenFirePS);
    SHADER_USE_PARAMETER_STRUCT(FNinjaScreenFirePS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FireLayer)
        SHADER_PARAMETER_SAMPLER(SamplerState, SimSampler)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Depth)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CustomDepth)
        SHADER_PARAMETER_RDG_TEXTURE_SRV(Texture2D<uint2>, Stencil)
        SHADER_PARAMETER(FVector4f, ClipOrigin)
        SHADER_PARAMETER(FVector4f, ClipU)
        SHADER_PARAMETER(FVector4f, ClipV)
        SHADER_PARAMETER(FVector4f, OutputViewport)
        SHADER_PARAMETER(FVector4f, DepthViewport)
        SHADER_PARAMETER(FVector4f, DepthTransform)
        SHADER_PARAMETER(float, AnchorDepth)
        SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
        SHADER_PARAMETER(uint32, ID)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FNinjaScreenFirePS, "/Project/NinjaScreenFire.usf", "MainPS", SF_Pixel);

void DrawNinjaScreenFire(FRDGBuilder& Graph, FRDGTextureRef Color, FIntRect OutputRect, FIntRect DepthRect,
    const FTextureRHIRef& Sim, FRDGTextureRef Depth, FRDGTextureRef CustomDepth, FRDGTextureSRVRef Stencil,
    FVector4f Origin, FVector4f U, FVector4f V, FVector4f DepthTransform, float AnchorDepth, const FSceneView& View, uint32 ID)
{
    if (AnchorDepth <= 0 || !Stencil || !Depth || !CustomDepth) return;
    // Limit the post-process draw to the character's projected canvas.
    FVector2f MinPixel(OutputRect.Max), MaxPixel(OutputRect.Min);
    for (const FVector4f Clip : {Origin, Origin + U, Origin + V, Origin + U + V})
    {
        if (Clip.W <= UE_SMALL_NUMBER) return;
        const FVector2f UV(.5f + .5f * Clip.X / Clip.W, .5f - .5f * Clip.Y / Clip.W);
        const FVector2f Pixel = FVector2f(OutputRect.Min) + UV * FVector2f(OutputRect.Size());
        MinPixel = FVector2f::Min(MinPixel, Pixel);
        MaxPixel = FVector2f::Max(MaxPixel, Pixel);
    }
    FIntRect DrawRect(FMath::FloorToInt(MinPixel.X), FMath::FloorToInt(MinPixel.Y),
        FMath::CeilToInt(MaxPixel.X), FMath::CeilToInt(MaxPixel.Y));
    DrawRect.Clip(OutputRect);
    if (DrawRect.IsEmpty()) return;
    auto* P = Graph.AllocParameters<FNinjaScreenFirePS::FParameters>();
    P->FireLayer = Graph.RegisterExternalTexture(CreateRenderTarget(Sim, TEXT("NinjaFireMaterialHDR")));
    P->SimSampler = TStaticSamplerState<SF_Bilinear>::GetRHI();
    P->Depth = Depth;
    P->CustomDepth = CustomDepth;
    P->Stencil = Stencil;
    P->ClipOrigin = Origin;
    P->ClipU = U;
    P->ClipV = V;
    P->DepthTransform = DepthTransform;
    P->OutputViewport = FVector4f(OutputRect.Min.X, OutputRect.Min.Y, OutputRect.Width(), OutputRect.Height());
    P->DepthViewport = FVector4f(DepthRect.Min.X, DepthRect.Min.Y, DepthRect.Width(), DepthRect.Height());
    P->AnchorDepth = AnchorDepth;
    P->View = View.ViewUniformBuffer;
    P->ID = ID;
    P->RenderTargets[0] = FRenderTargetBinding(Color, ERenderTargetLoadAction::ELoad);
    auto* Map = GetGlobalShaderMap(GMaxRHIFeatureLevel);
    FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("Archer Screen Fire"),
        TShaderMapRef<FNinjaScreenFirePS>(Map), P, DrawRect,
        TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_InverseSourceAlpha>::GetRHI());
}

class FNinjaViewportFirePS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FNinjaViewportFirePS);
    SHADER_USE_PARAMETER_STRUCT(FNinjaViewportFirePS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FireLayer)
        SHADER_PARAMETER_SAMPLER(SamplerState, SimSampler)
        SHADER_PARAMETER(FVector4f, OutputViewport)
        SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FNinjaViewportFirePS, "/Project/NinjaScreenFire.usf", "ViewportPS", SF_Pixel);

void DrawNinjaViewportFire(FRDGBuilder& Graph, FRDGTextureRef Color, FIntRect Rect, const FTextureRHIRef& Layer, const FSceneView& View)
{
    auto* P = Graph.AllocParameters<FNinjaViewportFirePS::FParameters>();
    P->FireLayer = Graph.RegisterExternalTexture(CreateRenderTarget(Layer, TEXT("NinjaViewportFire")));
    P->SimSampler = TStaticSamplerState<SF_Bilinear>::GetRHI();
    P->OutputViewport = FVector4f(Rect.Min.X, Rect.Min.Y, Rect.Width(), Rect.Height());
    P->View = View.ViewUniformBuffer;
    P->RenderTargets[0] = FRenderTargetBinding(Color, ERenderTargetLoadAction::ELoad);
    auto* Map = GetGlobalShaderMap(GMaxRHIFeatureLevel);
    FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("Ninja Viewport Fire"), TShaderMapRef<FNinjaViewportFirePS>(Map),
        P, Rect, TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_InverseSourceAlpha>::GetRHI());
}

class FNinjaReprojectHistoryPS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FNinjaReprojectHistoryPS);
    SHADER_USE_PARAMETER_STRUCT(FNinjaReprojectHistoryPS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, History)
        SHADER_PARAMETER_SAMPLER(SamplerState, SimSampler)
        SHADER_PARAMETER(FMatrix44f, CurrentToPrevious)
        SHADER_PARAMETER(FVector2f, InvSize)
        SHADER_PARAMETER(float, DeviceZ)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FNinjaReprojectHistoryPS, "/Project/NinjaScreenFire.usf", "ReprojectHistoryPS", SF_Pixel);

void ReprojectNinjaHistory(FRDGBuilder& Graph, const FTextureRHIRef& History, const FMatrix44f& CurrentToPrevious, float DeviceZ)
{
    auto* Target = Graph.RegisterExternalTexture(CreateRenderTarget(History, TEXT("NinjaPreviousHistory")));
    auto* Result = Graph.CreateTexture(Target->Desc, TEXT("NinjaReprojectedHistory"));
    auto* P = Graph.AllocParameters<FNinjaReprojectHistoryPS::FParameters>();
    P->History = Target;
    P->SimSampler = TStaticSamplerState<SF_Bilinear>::GetRHI();
    P->CurrentToPrevious = CurrentToPrevious;
    P->InvSize = FVector2f(1.f/Target->Desc.Extent.X, 1.f/Target->Desc.Extent.Y);
    P->DeviceZ = DeviceZ;
    P->RenderTargets[0] = FRenderTargetBinding(Result, ERenderTargetLoadAction::ENoAction);
    auto* Map = GetGlobalShaderMap(GMaxRHIFeatureLevel);
    FPixelShaderUtils::AddFullscreenPass(Graph, Map, RDG_EVENT_NAME("Reproject Ninja History"),
        TShaderMapRef<FNinjaReprojectHistoryPS>(Map), P, FIntRect(FIntPoint::ZeroValue, Target->Desc.Extent));
    AddCopyTexturePass(Graph, Result, Target);
}
