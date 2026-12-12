#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"
#include "AscendWindTypes.h"

struct FAscendWindFrame
{
    FTextureRHIRef Volumes[2];
    FTextureRHIRef History;
    FVector3f HistoryMin = FVector3f::ZeroVector;
    FVector3f HistoryCellSize = FVector3f::OneVector;
    FTextureRHIRef Preview;
    FIntVector GridSize;
    FVector3f CellSize;
    FVector3f GridMin;
    FVector3f EnvironmentWind;
    FVector3f ShiftCells;
    float DeltaSeconds = 0;
    FVector3f DiffusionFactors = FVector3f::ZeroVector;
    float PreviewVelocityScale = 1000;
    bool bInitialize = false;
    bool bShift = false;
    bool bInjection = true;
    bool bSimulation = true;
    bool bPreview = true;
    uint32 PreviewMode = 0;
    TArray<FAscendWindMotorGPU> Motors;
};

void RenderAscendWindFrame(FRHICommandListImmediate& RHICmdList, FAscendWindFrame Frame);

struct FAscendWindNinjaPainterFrame
{
    FTextureRHIRef Input;
    FTextureRHIRef Scratch;
    FIntPoint Size = FIntPoint::ZeroValue;
    FVector3f Origin = FVector3f::ZeroVector;
    FVector3f AxisU = FVector3f::ZeroVector;
    FVector3f AxisV = FVector3f::ZeroVector;
    float DeltaSeconds = 0;
    float VelocityScale = .0005f;
    bool bCopyBack = true;
    TArray<FAscendWindMotorGPU> Motors;
};

void RenderAscendWindNinjaPainter(FRHICommandListImmediate& RHICmdList, FAscendWindNinjaPainterFrame Frame);
