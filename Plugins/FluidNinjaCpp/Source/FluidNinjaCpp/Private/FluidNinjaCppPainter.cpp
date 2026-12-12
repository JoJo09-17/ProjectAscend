#include "FluidNinjaCppComponent.h"
#include "FluidNinjaTraceQuery.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "NiagaraComponent.h"
#include "NiagaraDataInterfaceArrayFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"

void UFluidNinjaCppComponent::InitializePainterV2()
{
    ActorInputCollection = false;
    if (!UsePAINTER_V2_ToTrackObjects || SingleTargetMode_LEGACY) return;
    const int32 Index = PV2_Connect_TrackpointsWithLines ? 1 : 0;
    if (!CoreNiagaraSystems.IsValidIndex(Index) || !CoreNiagaraSystems[Index])
    {
        InitDone = false;
        UE_LOG(LogTemp, Error, TEXT("FluidNinja: selected Painter V2 system is missing"));
        return;
    }
    const bool ReusingPainter = IsValid(NiagaraBasedPainter);
    if (!ReusingPainter)
    {
        const bool bEditorPreviewWorld = GetWorld()->WorldType == EWorldType::Editor;
        const FName PainterName = bEditorPreviewWorld
            ? MakeUniqueObjectName(GetOwner(), UNiagaraComponent::StaticClass(), TEXT("NiagaraBasedPainter"))
            : FName(TEXT("NiagaraBasedPainter"));
        NiagaraBasedPainter = NewObject<UNiagaraComponent>(GetOwner(), PainterName, bEditorPreviewWorld ? RF_Transient | RF_DuplicateTransient | RF_TextExportTransient : RF_NoFlags);
        NiagaraBasedPainter->SetAutoActivate(false);
        NiagaraBasedPainter->SetupAttachment(GetOwner()->GetRootComponent());
        GetOwner()->AddInstanceComponent(NiagaraBasedPainter);
        NiagaraBasedPainter->SetAsset(CoreNiagaraSystems[Index]);
        NiagaraBasedPainter->RegisterComponent();
    }
    // INIT PAINTER V2 closes its creation gate when this component already
    // exists. Replay retains the old input texture until the safety Delay binds
    // the new RT, and retains GenerateVelocity during that initial interval.
    // The original Niagara component ticks PrePhysics. Do not move it behind
    // the DuringPhysics solver: that changes startup dispatch and feedback age.
    if (ForceMaxSamplingFPS_ToNiagara)
    {
        NiagaraBasedPainter->SetForceSolo(true);
        NiagaraBasedPainter->SetComponentTickInterval(1.f / FMath::Max(1, MaxSamplingFPS));
    }
    NiagaraBasedPainter->SetAgeUpdateMode(ENiagaraAgeUpdateMode::TickDeltaTime);
    NiagaraBasedPainter->SetVariableVec2(TEXT("User.SimResolution"), FVector2D(ResolutionX, ResolutionY));
    NiagaraBasedPainter->SetVariableTextureRenderTarget(TEXT("User.PaintbufferOutput"), FindRenderTarget(TEXT("RT_Painter")));
    // Match Blueprint latent processing, not the later TimerManager tick group.
    // A timer binds one Niagara dispatch late when proximity activates PrePhysics.
    UKismetSystemLibrary::Delay(this, NiagaraVariableSetSafetyDelay, FLatentActionInfo(0, 11005, TEXT("CompletePainterInputBinding"), this));
    NiagaraBasedPainter->SetVariableBool(TEXT("User.Quantizer"), QuantizerStepSize > 0);
    NiagaraBasedPainter->SetVariableBool(TEXT("User.PosInterpol"), false);
    if (!ReusingPainter) NiagaraBasedPainter->SetVariableBool(TEXT("User.GenerateVelocity"), false);
    NiagaraBasedPainter->SetVariableFloat(TEXT("User.StopLineDrawAboveThisVelocity"), PV2_StopLineDrawingAboveThisVelocity);
    NiagaraBasedPainter->SetVariableFloat(TEXT("User.AmplifyV2BrushStrength"), AdjustPainter_V2_BrushStrength);
    NiagaraBasedPainter->SetVariableFloat(TEXT("User.BrushNoiseVelo"), AdjustPainter_V2_BrushVeloNoise);
    if (Painter_V2_BrushVeloNoiseTexture) NiagaraBasedPainter->SetVariableTexture(TEXT("User.BrushNoiseVeloTexture"), Painter_V2_BrushVeloNoiseTexture);
    // Despite its name, the Blueprint feeds MaxElement(RelativeScale3D), not bounds.
    if (TraceMeshComponent) NiagaraBasedPainter->SetVariableFloat(TEXT("User.TraceMeshMaxExtent"), TraceMeshComponent->GetRelativeScale3D().GetMax());
    PositionArray.Reset(); LastPositionArray.Reset(); VelocityArray.Reset(); BrushSizeArray.Reset();
    LastPainterTrackIds.Reset();
    if (ReusingPainter) NiagaraBasedPainter->ReinitializeSystem();
    else NiagaraBasedPainter->Activate(true);
    UKismetSystemLibrary::Delay(this, FMath::Max(0.0, 2.0 * PV2_LineDrawingFailCooldownTime), FLatentActionInfo(0, 11002, TEXT("CompletePainterStartup"), this));
}

void UFluidNinjaCppComponent::CompletePainterInputBinding(int32 Linkage)
{
    if (NiagaraBasedPainter) NiagaraBasedPainter->SetVariableTexture(TEXT("User.PaintbufferInput"), FindRenderTarget(TEXT("RT_Painter")));
}

void UFluidNinjaCppComponent::CompletePainterStartup(int32 Linkage)
{
    if (!NiagaraBasedPainter) return;
    NiagaraBasedPainter->SetVariableBool(TEXT("User.PosInterpol"), SamplingFPS == MaxSamplingFPS && PV2_Interpolation);
    NiagaraBasedPainter->SetVariableBool(TEXT("User.GenerateVelocity"), PV2_GenerateVelocity);
    PositionArray.Reset(); LastPositionArray.Reset(); VelocityArray.Reset(); BrushSizeArray.Reset(); LastPainterTrackIds.Reset();
    if (ForceMaxSamplingFPS_ToNiagara) NiagaraBasedPainter->ReinitializeSystem();
}

void UFluidNinjaCppComponent::UpdatePainterV2()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_UpdatePainterV2);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, UpdatePainterV2Ms);
    // Keep the reflected history equal to the preceding sample, as in the
    // Blueprint; Niagara consumes this history before the current sample.
    LastPositionArray = PositionArray;
    PositionArray.Reset(); VelocityArray.Reset(); BrushSizeArray.Reset();
    TArray<int32> TrackIds;
    for (const FFluidNinjaCppInjection& Brush : PendingInjections)
    {
        PositionArray.Add(Brush.UV);
        TrackIds.Add(Brush.TrackId);
        const FVector2D Velocity = (Brush.UV - Brush.PreviousUV) * 15.0;
        VelocityArray.Add(Brush.bExplicitVelocity ? Brush.ExplicitVelocity : FLinearColor(Velocity.X, Velocity.Y, 0, 1));
        BrushSizeArray.Add(Brush.Radius * GlobalBrushScale);
    }
    // A zero-brush sample still needs a Niagara particle to execute the feedback
    // stage. The source retains its last projected position with empty velocity/
    // radius arrays and zero strength; zero positions would freeze the old RT.
    // This belongs to the Actor's input builder, not to direct array injection.
    // An explicitly empty external array keeps the original array API semantics.
    if (ActorInputCollection && PendingInjections.IsEmpty()) PositionArray.Add(LastPositionArray.IsEmpty() ? FVector2D::ZeroVector : LastPositionArray.Last());
    const bool SameCount = LastPositionArray.Num() == PositionArray.Num();
    const bool SameTracks = SameCount && TrackIds == LastPainterTrackIds;
    const bool StableArea = QuantizerStepSize < 1 || FVector2D(TraceMeshPos) == FVector2D(TraceMeshLastPos);
    // Source tests array length for interpolation BEFORE repairing identity
    // changes. A moving quantized area disables interpolation, but keeps history.
    NiagaraBasedPainter->SetVariableBool(TEXT("User.PosInterpol"), PV2_Connect_TrackpointsWithLines && SameCount && StableArea && PV2_Interpolation && SamplingFPS == MaxSamplingFPS && HitValid);
    if (PositionArray.IsEmpty()) LastPositionArray.Reset();
    else if (LastPositionArray.IsEmpty() || !SameTracks) LastPositionArray = PositionArray;
    UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector2D(NiagaraBasedPainter, TEXT("User.PositionArray2D"), PositionArray);
    if (PV2_Connect_TrackpointsWithLines)
        UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector2D(NiagaraBasedPainter, TEXT("User.LastPositionArray2D"), LastPositionArray);
    UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayColor(NiagaraBasedPainter, TEXT("User.VelocityArray"), VelocityArray);
    TArray<float> Sizes; Sizes.Reserve(BrushSizeArray.Num());
    for (double Size : BrushSizeArray) Sizes.Add(Size);
    UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayFloat(NiagaraBasedPainter, TEXT("User.BrushSizeArray"), Sizes);
    // Same scalar forwarding used by the original painter; BrushSize is per tracked point.
    if (MI_CollisionPainterDot)
    {
        if (!SimplePainterMode && MI_CompositeAndGradient)
            MI_CompositeAndGradient->SetScalarParameterValue(TEXT("EraserSwitch"), EraserMode);
        MI_CollisionPainterDot->SetScalarParameterValue(TEXT("Multitarget"), 1.0f);
        MI_CollisionPainterDot->SetScalarParameterValue(TEXT("BrushStrength"), PendingInjections.IsEmpty() ? 0.0 : FMath::Min(double(PendingInjections.Last().Density), BrushStrengthTemp2));
        MI_CollisionPainterDot->SetScalarParameterValue(TEXT("BrushHardness"), FMath::Min(1.0, BrushHardness));
        MI_CollisionPainterDot->SetScalarParameterValue(TEXT("BrushPuncture"), BrushPuncture);
        MI_CollisionPainterDot->SetScalarParameterValue(TEXT("BrushNoise"), BrushNoise);
        MI_CollisionPainterDot->SetScalarParameterValue(TEXT("InputFeedback"), FMath::Min(InputFeedback, InputFeedbackInterface));
    }
    LastPainterTrackIds = MoveTemp(TrackIds);
    PendingInjections.Reset();
    ActorInputCollection = false;
}

void UFluidNinjaCppComponent::ForwardPainterScalars()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_ForwardPainterScalars);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, ForwardPainterScalarsMs);
    if (!NiagaraBasedPainter || !MI_CollisionPainterDot || !UsePAINTER_V2_ToTrackObjects || SingleTargetMode_LEGACY) return;
    for (const FScalarParameterValue& Parameter : MI_CollisionPainterDot->ScalarParameterValues)
        if (Parameter.ParameterInfo.Name != TEXT("BrushSize")) NiagaraBasedPainter->SetVariableFloat(Parameter.ParameterInfo.Name, Parameter.ParameterValue);
}
