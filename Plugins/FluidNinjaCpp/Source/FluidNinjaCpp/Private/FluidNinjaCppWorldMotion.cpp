#include "FluidNinjaCppComponent.h"
#include "FluidNinjaTraceQuery.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/KismetSystemLibrary.h"

void UFluidNinjaCppComponent::DynamicSimspeedAndWorldOffsetAdjustment()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_DynamicSimspeedAndWorldOffsetAdjustment);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, DynamicSimspeedAndWorldOffsetAdjustmentMs);
    if (!TraceMeshComponent) return;
    TraceMeshLastPos = TraceMeshPos;
    TraceMeshParentLastPos = TraceMeshParentPos;
    TraceMeshParentPos = TraceMeshComponent->GetAttachParent() ? TraceMeshComponent->GetAttachParent()->GetComponentLocation() : TraceMeshComponent->GetComponentLocation();
    const int32 Lock = int32(MovementIsLockedOnThisAxis);
    FVector Position = QuantizerStepSize < 1 && Lock == 4 ? TraceMeshComponent->GetComponentLocation() : TraceMeshParentPos + TraceMeshPosInitialLocal;
    if (QuantizerStepSize > 0)
    {
        const double Grid = QuantizerStepSize * 100.0;
        FVector Mask = FVector::OneVector;
        const int32 Ignore = int32(MovementNotQuantizedToStepsOnAxis);
        if (Ignore < 3) Mask[Ignore] = 0;
        if (Ignore == 5) Mask = FVector::ZeroVector;
        // Axis modes use the same fractional-grid anchoring as KillFracOnGivenAxis.
        for (int32 Axis = 0; Axis < 3; ++Axis)
            Position[Axis] += (TraceMeshPosInitialFractionalPart[Axis] - FMath::Frac(Position[Axis] / Grid)) * Grid * Mask[Axis];
    }
    if (Lock < 3) Position[Lock] = TraceMeshPosInitialWorld[Lock];
    if (Lock == 5) Position = TraceMeshPosInitialWorld;
    TraceMeshPos = Position;
    const FVector Delta = TraceMeshPos - TraceMeshLastPos;
    const FVector Scale = TraceMeshComponent->GetComponentScale();
    const FVector SimScale(Scale.X, Scale.Y, Scale.X);
    FVector Offset;
    for (int32 Axis = 0; Axis < 3; ++Axis)
        Offset[Axis] = FMath::IsNearlyZero(SimScale[Axis]) ? 0.0 : Delta[Axis] / (100.0 * SimScale[Axis]);
    if (QuantizerStepSize < -1) Offset = Delta;
    if (QuantizerStepSize == -1)
    {
        const double MaxScale = SimScale.GetMax();
        const double Correction = FMath::Clamp((1.0 - FMath::Clamp(1.0 / FMath::Max(UE_SMALL_NUMBER, MaxScale * 0.5), 0.0, 0.9)) * MaxScale / FMath::Max(Delta.Size(), 0.001), 0.35, 1.0);
        Offset *= Correction;
    }
    Offset = TraceMeshComponent->GetComponentQuat().UnrotateVector(Offset);
    if (QuantizerStepSize == -2) Offset *= OffsetFromSimAreaMotion * 0.001;
    if (QuantizerStepSize == -3 || UsesViewportUV() || !bFollowCanvasMovement) Offset = FVector::ZeroVector;
    // Despite its name the Blueprint's TraceMeshDeltaPos is an accumulated UV offset.
    TraceMeshDeltaPos += Offset;
    if (bFollowCanvasMovement && !EnablePainterDoubleBuffering && !TraceMeshLastPos.IsNearlyZero(0.0001) && !TraceMeshPos.Equals(TraceMeshLastPos, 0.0001)) InputFeedback = 0;
    TArray<UMaterialInstanceDynamic*> Targets = {MI_CollisionPainterOffset, QuantizerStepSize < 1 ? MI_Null : MI_CollisionPainterLine, MI_CollisionPainterDot};
    if (!SimplePainterMode) Targets.Append({MI_CompositeAndGradient, MI_PressureCycle1, MI_PressureCycle2, MI_Divergence});
    for (UMaterialInstanceDynamic* M : Targets)
        if (M)
        {
            M->SetScalarParameterValue(TEXT("WorldOffsetDeltaX"), Offset.X);
            M->SetScalarParameterValue(TEXT("WorldOffsetDeltaY"), Offset.Y);
        }
    for (UMaterialInstanceDynamic* M : {MI_CompositeAndGradient, MI_Output})
        if (M)
        {
            M->SetScalarParameterValue(TEXT("WorldOffsetX"), TraceMeshDeltaPos.X);
            M->SetScalarParameterValue(TEXT("WorldOffsetY"), TraceMeshDeltaPos.Y);
        }
    if (MI_CollisionPainterDot) MI_CollisionPainterDot->SetScalarParameterValue(TEXT("WorldOffsetY"), TraceMeshDeltaPos.Y);
    const double Puncture = BrushPuncture - FMath::Abs(Offset.Z) * SimAreaMotionEffectsBrushPuncture * 20000.0;
    for (UMaterialInstanceDynamic* M : {MI_CollisionPainterDot, MI_CollisionPainterLine, MI_Divergence})
        if (M) M->SetScalarParameterValue(TEXT("BrushPuncture"), Puncture);
    if (!SimplePainterMode)
    {
        if (SingleTargetMode_LEGACY && SingleTargetModeSetSimSpeed_LEGACY)
            ApplyDelayedSimulationSpeed(0);
        else
            UKismetSystemLibrary::Delay(this, SimSpeedAdjustmentLatency, FLatentActionInfo(0, 11004, TEXT("ApplyDelayedSimulationSpeed"), this));
    }
}

void UFluidNinjaCppComponent::ApplyDelayedSimulationSpeed(int32 Linkage)
{
    // Blueprint Delay is non-retriggerable and reads the current LOD/speed on completion.
    double Multiplier = Speed * FMath::Max((MaxSamplingFPS / FMath::Max(1, SamplingFPS)) * 0.5, 1.0);
    if (SingleTargetMode_LEGACY && SingleTargetModeSetSimSpeed_LEGACY) Multiplier *= SpeedTemp * SingleTargetMode_SpeedInfluenceFactor_LEGACY + 1.0 - SingleTargetMode_SpeedInfluenceFactor_LEGACY;
    if (HalfResPressureAndDivergenceBuffers) Multiplier = 1.0;
    for (UMaterialInstanceDynamic* Material : {MI_Divergence, MI_PressureCycle1, MI_PressureCycle2, MI_Advection, MI_CompositeAndGradient})
        if (Material) Material->SetScalarParameterValue(TEXT("TexelSizeMult"), Multiplier);
}
