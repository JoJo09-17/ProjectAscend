#pragma once
#include "CoreMinimal.h"
#include "RHIResources.h"

// Markers store cell-relative positions and velocities. Mass stores weight and remaining lifetime.
FLUIDNINJASHADERS_API void StepNinjaCanvasFlip(FRHICommandListImmediate& Cmd, const FTextureRHIRef& Canvas,
    const FTextureRHIRef& Markers, const FTextureRHIRef& Mass, FVector4f Step, float Gravity, int32 Iterations,
    const FTextureRHIRef& ParticleGrid = {}, const FTextureRHIRef& Feedback = {}, FVector4f Gather = FVector4f(0,0,0,0));
