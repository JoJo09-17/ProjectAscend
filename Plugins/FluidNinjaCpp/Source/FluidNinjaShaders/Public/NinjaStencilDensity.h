#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"
#include "RenderGraphFwd.h"
struct IPooledRenderTarget;
class FSceneView;

FLUIDNINJASHADERS_API void DrawNinjaStencilDensity(FRHICommandListImmediate& Cmd, const FTextureRHIRef& Target,
    const TRefCountPtr<IPooledRenderTarget>& Stencil, EPixelFormat StencilFormat, const FMatrix& ViewProjection,
    const FIntRect& Rect, FVector Origin, FVector AxisU, FVector AxisV, uint8 ID, float Density);

FLUIDNINJASHADERS_API void DrawNinjaViewportFire(FRDGBuilder& Graph, FRDGTextureRef Color, FIntRect Rect,
    const FTextureRHIRef& Layer, const FSceneView& View);

FLUIDNINJASHADERS_API void DrawNinjaScreenFire(FRDGBuilder& Graph, FRDGTextureRef Color, FIntRect OutputRect, FIntRect DepthRect,
    const FTextureRHIRef& Sim, FRDGTextureRef Depth, FRDGTextureRef CustomDepth, FRDGTextureSRVRef Stencil,
    FVector4f Origin, FVector4f U, FVector4f V, FVector4f DepthTransform, float AnchorDepth, const FSceneView& View, uint32 ID);

FLUIDNINJASHADERS_API void DrawNinjaTrailDensity(FRHICommandListImmediate& Cmd, const FTextureRHIRef& Target, FVector4f Segment, float Radius, float Density);

FLUIDNINJASHADERS_API void ReprojectNinjaHistory(FRDGBuilder& Graph, const FTextureRHIRef& History, const FMatrix44f& CurrentToPrevious, float DeviceZ);
