#include "FluidNinjaCppComponent.h"
#include "FluidNinjaTraceQuery.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "NiagaraComponent.h"
#include "NinjaCanvasFlip.h"
#include "FluidNinjaWaterPreset.h"
#include "RHICommandList.h"

void UFluidNinjaCppComponent::CoreFluidsimOPs()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_CoreFluidsimOPs);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, CoreFluidsimOPsMs);
    // Order follows CoreFluidsimOPs in the reference graph. Composite deliberately uses
    // the previous advection/pressure; advection and pressure update afterwards.
    if (!InitDone) return;
    if (SimplePainterMode)
        for (UMaterialInstanceDynamic* Material : {MI_CollisionPainterDot, MI_CollisionPainterLine})
            if (Material) Material->SetScalarParameterValue(TEXT("VeloMult"), VeloFromBrushMotion);
    if (UseInputMaterials && InputMaterials.IsValidIndex(InputMaterialSelected)) Draw(InputMaterials[InputMaterialSelected], TEXT("RT_DensityInputMaterial"));
    WorldSpaceOffset.Broadcast(TraceMeshPos);
    if (QuantizerStepSize > 0 || MovementIsLockedOnThisAxis != EFluidNinjaQuantizerAxisIgnore::NewEnumerator5)
    {
        if (TraceMeshComponent) TraceMeshComponent->SetWorldLocation(TraceMeshPos, false, nullptr, ETeleportType::TeleportPhysics);
        if (InteractionVolumeIsPresent && InteractionVolume) InteractionVolume->SetWorldLocation(TraceMeshPos, false, nullptr, ETeleportType::TeleportPhysics);
    }
    for (UMaterialInstanceDynamic* M : {MI_Output, SecondaryMaterialsPresent ? MI_SecondaryOutput : MI_Output, TertiaryMaterialsPresent ? MI_TertiaryOutput : MI_Output})
    {
        if (!M) continue;
        M->SetVectorParameterValue(TEXT("TraceMeshPos"), FLinearColor(TraceMeshPos));
        if (LWCSupport) M->SetDoubleVectorParameterValue(TEXT("TraceMeshPosDouble"), FVector4(TraceMeshPos, 0));
    }
    if (MaterialCollectionPresent && SetInternalParamsToMaterialParamCollection)
        UKismetMaterialLibrary::SetVectorParameterValue(this, SetInternalParamsToMaterialParamCollection, TEXT("TraceMeshPos"), FLinearColor(TraceMeshPos));
    if (NiagaraSystemsPresent)
        for (UNiagaraComponent* N : NiagaraSystemsToDrive)
        {
            if (!N) continue;
            if (LWCSupport) N->SetVariablePosition(TEXT("TraceMeshPosDouble"), TraceMeshPos);
            if (!LWCSupport || !LWCAvoidNiagaraWarnings) N->SetVectorParameter(TEXT("TraceMeshPos"), TraceMeshPos);
        }
    if (EnablePainterDoubleBuffering && MI_CollisionPainterOffset)
    {
        MI_CollisionPainterOffset->SetTextureParameterValue(TEXT("Texture"), FindRenderTarget(TEXT("RT_Painter")));
        Draw(MI_CollisionPainterOffset, TEXT("RT_Composite"));
        MI_CollisionPainterOffset->SetScalarParameterValue(TEXT("WorldOffsetDeltaX"), 0);
        MI_CollisionPainterOffset->SetScalarParameterValue(TEXT("WorldOffsetDeltaY"), 0);
        MI_CollisionPainterOffset->SetTextureParameterValue(TEXT("Texture"), FindRenderTarget(TEXT("RT_Composite")));
        if (SimplePainterMode)
        {
            for (UMaterialInstanceDynamic* M : {MI_CollisionPainterDot, MI_CollisionPainterLine})
                if (M) M->SetScalarParameterValue(TEXT("VeloMult"), VeloFromBrushMotion);
            MI_CollisionPainterOffset->SetScalarParameterValue(TEXT("DensityTxtScale"), DensityTxtScale);
            MI_CollisionPainterOffset->SetScalarParameterValue(TEXT("DensityTxtMult"), DensityTxtMult);
        }
        Draw(MI_CollisionPainterOffset, TEXT("RT_Painter"));
    }
    // Painter V2's double-buffer shift writes RT_Painter above. Wind must be
    // applied after that shift so the composite and simple-painter output see it.
    ApplyWindMotors(DeltaSeconds);
    if (!SimplePainterMode)
    {
        Draw(MI_CompositeAndGradient, TEXT("RT_Composite"));
        InjectPlayerStencil();
    }
    else if (bScreenSpaceFire)
    {
        InjectPlayerStencil();
    }
    else
    {
        StencilView.Reset();
    }
    // FluidNinja Live: consume-once semantics for the shared capture RT. The composite above has
    // already sampled the input, so reset it here; capture systems accumulate their writes between
    // sim steps and the next step reads exactly one fresh batch.
    if (!SimplePainterMode && UseRenderTargetAsInput)
    {
        if (UTextureRenderTarget2D* InputRT = Cast<UTextureRenderTarget2D>(InputRenderTarget))
        {
            UKismetRenderingLibrary::ClearRenderTarget2D(this, InputRT, FLinearColor::Transparent);
        }
    }
    if (SimulationMode == EFluidNinjaSimulationMode::CanvasFLIP && WaterPreset)
    {
        auto* Composite = FindRenderTarget(TEXT("RT_Composite"))->GameThread_GetRenderTargetResource();
        auto* Markers = FindRenderTarget(TEXT("RT_FlipMarkers"))->GameThread_GetRenderTargetResource();
        auto* Mass = FindRenderTarget(TEXT("RT_FlipMass"))->GameThread_GetRenderTargetResource();
        const auto& Controls = WaterPreset->FlipSurface;
        const float Dt = FMath::Clamp(float(DeltaSeconds),.0001f,.05f);
        const FVector4f Step(Dt,Controls.Flip,FMath::Exp(-Controls.Damping*Dt),Controls.Life);
        ENQUEUE_RENDER_COMMAND(NinjaCanvasFLIP)([Composite,Markers,Mass,Step,Gather=FlipGather,G=Controls.Gravity,I=Controls.Iterations](FRHICommandListImmediate& Cmd)
        {
            StepNinjaCanvasFlip(Cmd,Composite->GetRenderTargetTexture(),Markers->GetRenderTargetTexture(),Mass->GetRenderTargetTexture(),Step,G,FMath::Clamp(I,1,48),{},{},Gather);
        });
        if (Make1stOutputAvailableFor2ndOutput || Make1stOutputAvailableForNiagara) Draw(MI_Output,TEXT("RT_Output"));
        return;
    }
    if (Make1stOutputAvailableFor2ndOutput || Make1stOutputAvailableForNiagara) Draw(MI_Output, TEXT("RT_Output"));
    if (SimplePainterMode) return;
    Draw(MI_Advection, TEXT("RT_Advection"));
    Draw(MI_Divergence, TEXT("RT_PressureDivergence"));
    const int32 Solver1 = LOD1_ReduceSimQuality ? FMath::Min(FluidSolver1Iterations, PressureSolver1_MaxIterations) : PressureSolver1_MaxIterations;
    const int32 Last = UsePressureSolver1__DefaultIs2_ ? FMath::Max(0, Solver1 - 2) : PressureSolver2_MaxIterations - 1;
    const float Kernel = PressureSolver2_KernelReduction * double(LODlevel) / FMath::Max(1, LOD_Steps);
    for (int32 I = 0; I <= Last; ++I)
    {
        const float SingleIterationFlag = !(Last > 0 && I != Last);
        MI_PressureCycle1->SetScalarParameterValue(TEXT("SingleIterationFlag"), SingleIterationFlag);
        MI_PressureCycle2->SetScalarParameterValue(TEXT("SingleIterationFlag"), SingleIterationFlag);
        Draw(MI_PressureCycle1, TEXT("RT_PressureDivergenceTemp"));
        MI_PressureCycle1->SetScalarParameterValue(TEXT("KernelMult"), Kernel);
        MI_PressureCycle2->SetScalarParameterValue(TEXT("KeepDivergenceBuffer"), I != Last);
        for (UMaterialInstanceDynamic* M : {MI_PressureCycle1, MI_PressureCycle2})
        {
            M->SetScalarParameterValue(TEXT("WorldOffsetDeltaX"), 0);
            M->SetScalarParameterValue(TEXT("WorldOffsetDeltaY"), 0);
        }
        Draw(MI_PressureCycle2, TEXT("RT_PressureDivergence"));
        MI_PressureCycle2->SetScalarParameterValue(TEXT("KernelMult"), Kernel);
    }
}

void UFluidNinjaCppComponent::StepExternalParticleGrid(float DeltaTime, UTextureRenderTarget2D* ParticleGrid,
    UTextureRenderTarget2D* Feedback, UTextureRenderTarget2D* Surface)
{
    if (!WaterPreset || SimulationMode != EFluidNinjaSimulationMode::CanvasFLIP || !ParticleGrid || !Feedback || !Surface) return;
    const auto& C = WaterPreset->FlipSurface;
    const float Dt = FMath::Clamp(DeltaTime,0.f,.05f);
    const FVector4f Step(Dt,C.Flip,FMath::Exp(-C.Damping*Dt),C.Life);
    auto* Input = ParticleGrid->GameThread_GetRenderTargetResource();
    auto* Output = Surface->GameThread_GetRenderTargetResource();
    auto* Delta = Feedback->GameThread_GetRenderTargetResource();
    ENQUEUE_RENDER_COMMAND(NinjaParticleGridProjection)([Input,Output,Delta,Step,G=C.Gravity,I=C.Iterations](FRHICommandListImmediate& Cmd)
    {
        StepNinjaCanvasFlip(Cmd,Output->GetRenderTargetTexture(),{},{},Step,G,FMath::Clamp(I,1,48),
            Input->GetRenderTargetTexture(),Delta->GetRenderTargetTexture());
    });
}
