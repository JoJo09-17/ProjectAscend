#include "FluidNinjaCppComponent.h"
#include "FluidNinjaTraceQuery.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "FluidNinjaCppActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "MediaTexture.h"
#include "MediaPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Components/VolumetricCloudComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Camera/PlayerCameraManager.h"

void UFluidNinjaCppComponent::CreateDynamicMaterialInstances()
{
    auto Create = [this](int32 Index) -> UMaterialInstanceDynamic*
    {
        return CoreSimMaterials.IsValidIndex(Index) && CoreSimMaterials[Index] ? UMaterialInstanceDynamic::Create(CoreSimMaterials[Index], this) : nullptr;
    };
    const int32 Flip = FlipRenderTargetsForMobile ? 1 : 0;
    const int32 Solver = UsePressureSolver1__DefaultIs2_ ? 1 : 0;
    MI_CollisionPainterDot = Create(0); MI_CollisionPainterLine = Create(1);
    MI_CompositeAndGradient = Create(2 + Flip); MI_Advection = Create(4 + Flip); MI_Divergence = Create(6 + Flip);
    MI_PressureCycle1 = Create(8 + Solver + Flip * 2); MI_PressureCycle2 = Create(12 + Solver + Flip * 2);
    MI_CollisionPainterOffset = Create(16 + Flip);
    MI_Null = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FluidNinjaLive/Core/Materials/M_SolidColor.M_SolidColor")), this);
    auto Bind = [this](UMaterialInstanceDynamic* M, const TCHAR* Parameter, const TCHAR* RT)
    {
        if (M) M->SetTextureParameterValue(Parameter, FindRenderTarget(RT));
    };
    Bind(MI_Advection, TEXT("Texture"), TEXT("RT_Composite"));
    Bind(MI_Divergence, TEXT("Texture"), TEXT("RT_Advection"));
    Bind(MI_Divergence, TEXT("Texture3"), TEXT("RT_Painter"));
    Bind(MI_PressureCycle1, TEXT("Texture"), TEXT("RT_PressureDivergence"));
    Bind(MI_PressureCycle2, TEXT("Texture"), TEXT("RT_PressureDivergenceTemp"));
    Bind(MI_CompositeAndGradient, TEXT("Texture"), TEXT("RT_Advection"));
    Bind(MI_CompositeAndGradient, TEXT("PressureTexture"), TEXT("RT_PressureDivergence"));
    Bind(MI_CompositeAndGradient, TEXT("VeloPainter"), TEXT("RT_Painter"));
    Bind(MI_CollisionPainterOffset, TEXT("Texture"), TEXT("RT_Painter"));
    CollisionMaskIsNonDefault = CollisionMask && CollisionMask->GetName() != TEXT("T_maskframe_256");
    if (MI_CompositeAndGradient)
    {
        MI_CompositeAndGradient->SetTextureParameterValue(TEXT("VeloInputTexture"), OverwritePresetVelocityInput ? OverwritePresetVelocityInput : VelocityInput);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("VeloInputSelect"), (OverwritePresetVelocityInput || VelocityInput) ? 1 : 0);
        MI_CompositeAndGradient->SetTextureParameterValue(TEXT("TextureAdd2"), UseRenderTargetAsInput ? static_cast<UTexture*>(Cast<UTextureRenderTarget2D>(InputRenderTarget)) : static_cast<UTexture*>(OverwritePresetDensityInput ? OverwritePresetDensityInput : DensityInput));
        MI_CompositeAndGradient->SetTextureParameterValue(TEXT("MaterialInput"), IsValid(InputMediaPlayer) ? static_cast<UTexture*>(MediaTexture) : static_cast<UTexture*>(FindRenderTarget(TEXT("RT_DensityInputMaterial"))));
        MI_CompositeAndGradient->SetTextureParameterValue(TEXT("CollisionMask"), CollisionMask);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("FlowFeedback"), FlowFeedback);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("RGBInputMaterial"), RGB_InputMaterial);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("RGBInputTexture"), UseRenderTargetAsInput);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("SignedVelocityRTInput"), UseRenderTargetAsInput && SignedVelocityRenderTargetInput);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("NullValue"), AllowAbsoluteBlackDensity ? 0.f : 0.000001f);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("EnablePainterOffset"), !EnablePainterDoubleBuffering);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("Randomize"), FMath::FRandRange(0.f, RandomizeNoiseOffsets ? 1.f : 0.f));
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("DensityTxtRandomOffset"), FMath::FRandRange(0.f, RandomizeDensityTextureOffset ? 1.f : 0.f));
    }
    for (UMaterialInstanceDynamic* M : {MI_Advection, MI_Divergence, MI_PressureCycle1, MI_PressureCycle2, MI_CompositeAndGradient})
        if (M) M->SetScalarParameterValue(TEXT("TexelSizeMult"), HalfResPressureAndDivergenceBuffers ? 1.0 : Speed);
    if (MI_Divergence) MI_Divergence->SetScalarParameterValue(TEXT("Divergence"), Divergence);
    for (UMaterialInstanceDynamic* M : {MI_PressureCycle1, MI_PressureCycle2})
    {
        if (!M) continue;
        M->SetScalarParameterValue(TEXT("Direction"), M == MI_PressureCycle1 ? 0.f : 1.f);
        M->SetScalarParameterValue(TEXT("KernelIndexOffset"), Experimental_PSolver2KernelIndexOffset);
        M->SetScalarParameterValue(TEXT("FeedbackDampening"), Experimental_PressureFeedback);
        M->SetScalarParameterValue(TEXT("DisablePressureEdgeMasking"), PressureEdgeMasking == 0.0);
        M->SetScalarParameterValue(TEXT("PressureEdgeMasking"), FMath::Max(0.01, PressureEdgeMasking));
        M->SetScalarParameterValue(TEXT("DivergenceFeedback"), Exp_DivergenceFeedbackComponent);
        M->SetScalarParameterValue(TEXT("PressureFeedback"), Exp_PressureFeedbackComponent);
    }
    const double MaxRes = FMath::Max(1, FMath::Max(ResolutionX, ResolutionY));
    for (UMaterialInstanceDynamic* M : {MI_CollisionPainterDot, MI_CollisionPainterLine})
    {
        if (!M) continue;
        M->SetVectorParameterValue(TEXT("PaintAspect"), FLinearColor(ResolutionX / MaxRes, ResolutionY / MaxRes, 1, 1));
        M->SetScalarParameterValue(TEXT("VeloNoiseFreq"), BrushVelocityNoiseFreq);
        M->SetScalarParameterValue(TEXT("DensityNoiseFreq"), BrushDensityNoiseFreq);
        M->SetScalarParameterValue(TEXT("VeloNoiseScale"), BrushVelocityNoiseScale);
        M->SetScalarParameterValue(TEXT("DensityNoiseScale"), BrushDensityNoiseScale);
        M->SetScalarParameterValue(TEXT("BrushSensitivityToVelocity"), DampenBrushFactor);
        M->SetScalarParameterValue(TEXT("KillBrushBelowThisVelocity"), UE5EAFLAG ? DampenBrushBelowThisVelocity : 0.0);
        M->SetScalarParameterValue(TEXT("BrushVelocityPow"), BrushVelocityPow);
        M->SetScalarParameterValue(TEXT("EdgeMaskValue"), QuantizerStepSize < 1);
        M->SetScalarParameterValue(TEXT("NoiseInWorldSpace"), BrushNoiseInWorldSpace);
    }
    if (MI_CollisionPainterOffset)
    {
        MI_CollisionPainterOffset->SetScalarParameterValue(TEXT("EdgeMask"), AdjustPainter_V2_EdgeMask);
        if (SimplePainterMode) MI_CollisionPainterOffset->SetTextureParameterValue(TEXT("TextureAdd2"), UseRenderTargetAsInput ? static_cast<UTexture*>(Cast<UTextureRenderTarget2D>(InputRenderTarget)) : static_cast<UTexture*>(OverwritePresetDensityInput ? OverwritePresetDensityInput : DensityInput));
    }
    MaterialInstacesDone = true;
}

void UFluidNinjaCppComponent::SetAdditionalFluidsimParams()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_SetAdditionalFluidsimParams);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, SetAdditionalFluidsimParamsMs);
    if (!MI_CompositeAndGradient || !MI_Divergence) return;
    auto S = [this](const TCHAR* Name, double Value) { MI_CompositeAndGradient->SetScalarParameterValue(Name, Value); };
    const FVector Motion = bFollowCanvasMovement && TraceMeshComponent ? TraceMeshComponent->GetComponentQuat().UnrotateVector((TraceMeshParentPos - TraceMeshParentLastPos) * (-0.2 * VeloFromSimAreaMotion)) : FVector::ZeroVector;
    S(TEXT("VeloFromBrushMotion"), VeloFromBrushMotion); S(TEXT("FlowFeedback"), FlowFeedback);
    S(TEXT("VeloOffsetX"), VeloOffsetX + Motion.X); S(TEXT("VeloOffsetY"), VeloOffsetY - Motion.Y);
    S(TEXT("VeloStrength"), VeloStrength); S(TEXT("VeloAmpNoise"), VeloAmpNoise);
    S(TEXT("VeloRotate"), VeloRotate); S(TEXT("VeloDirNoise"), VeloDirNoise);
    S(TEXT("DensityTxtMult"), DensityTxtMult);
    S(TEXT("SimEdgeBouncyness"), FMath::Max(SimEdgeBouncyness, CollisionMaskIsNonDefault ? 1.0 : 0.0));
    S(TEXT("FadeDensityAtSimEdge"), FadeDensityAtSimEdge); S(TEXT("VeloDirNoiseSize"), VeloDirNoiseSize); S(TEXT("VeloDirNoiseSpeed"), VeloDirNoiseSpeed);
    S(TEXT("EdgeMaskWidth"), EdgeMaskWidth); S(TEXT("DensityTxtOffsetX"), DensityTxtOffsetX); S(TEXT("DensityTxtOffsetY"), DensityTxtOffsetY); S(TEXT("DensityTxtScale"), DensityTxtScale);
    S(TEXT("VeloInputTile"), VeloInputTile); S(TEXT("VeloInputOffsetSpeed"), VeloInputOffsetSpeed);
    S(TEXT("DensityNoiseSpeed"), DensityInputNoiseOffset); S(TEXT("DensityNoiseAmount"), DensityInputNoiseAmp); S(TEXT("DensityNoiseTile"), DensityInputNoiseTile);
    MI_Divergence->SetScalarParameterValue(TEXT("Divergence"), Divergence);
    MI_Divergence->SetScalarParameterValue(TEXT("BrushPuncture"), BrushPuncture + Motion.Z);
}

void UFluidNinjaCppComponent::UpdateRaymarchLighting()
{
    if (!MI_Output || !TraceMeshComponent) return;
    const FRotator Rotation = TraceMeshComponent->GetComponentRotation();
    const FVector Position = TraceMeshComponent->GetComponentLocation();
    const FVector LightPosition = IsValid(LightDirectionProvider) ? LightDirectionProvider->GetActorLocation() : FVector::ZeroVector;
    if (EnableRayMarching)
    {
        FVector Direction(SunLatitude, SunLongitude, SunHeight);
        if (!ForceManualSunPosition)
        {
            if (LightDirectionSourceIsRotation_NOT_Pos)
            {
                Direction = Rotation.UnrotateVector(IsValid(LightDirectionProvider) ? -LightDirectionProvider->GetActorForwardVector() : FVector::ZeroVector);
                // OffsetVector_2 wraps signed direction coordinates in unit space.
                for (int32 Axis = 0; Axis < 3; ++Axis)
                    Direction[Axis] = (FMath::Fmod(Direction[Axis] * 0.5 + 0.5 + OffsetLightVector[Axis], 1.0) - 0.5) * 2.0;
            }
            else Direction = Rotation.UnrotateVector(LightPosition - Position);
            if (TwoSidedShading) Direction.Z *= FMath::Lerp(-1.0, 1.0, FMath::Pow(FMath::Max(Facing, 0.0), TwoSideBlendPow));
        }
        MI_Output->SetVectorParameterValue(TEXT("LightingDirection"), FLinearColor(Direction));
    }
    const double MaxScale = TraceMeshComponent->GetComponentScale().GetMax();
    const double PositionScale = MaxScale != 0 ? PointLightMovementMultiplier * double(0.01f) / MaxScale : 0.0;
    MI_Output->SetVectorParameterValue(TEXT("LightingPosition"), FLinearColor(Rotation.UnrotateVector((LightPosition - Position) * PositionScale + OffsetLightVector)));
    MI_Output->SetScalarParameterValue(TEXT("LightSource"), LightDirectionSourceIsRotation_NOT_Pos);
    MI_Output->SetScalarParameterValue(TEXT("AttenuationExponent"), DistanceBasedLightAttenuation ? AttenuationPower : 0.0);
    // The source updates Facing after material parameters, deliberately using the prior sample above.
    if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
        Facing = -FVector::DotProduct(TraceMeshComponent->GetUpVector(), (Position - Camera->GetCameraLocation()).GetSafeNormal(0.0001));
}

void UFluidNinjaCppComponent::CreateOutputMaterials(bool bReinitializeNiagara)
{
    auto Create = [this](const TArray<UMaterialInterface*>& List, int32 Index, bool Secondary) -> UMaterialInstanceDynamic*
    {
        if (List.IsEmpty()) return nullptr;
        Index = FMath::Clamp(Index, 0, List.Num() - 1);
        if (!List[Index]) return nullptr;
        UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(List[Index], this);
        UTextureRenderTarget2D* Packed = FindRenderTarget(Secondary && Make1stOutputAvailableFor2ndOutput ? TEXT("RT_Output") :
            (SimplePainterMode && !EnablePainterDoubleBuffering ? TEXT("RT_Painter") : TEXT("RT_Composite")));
        for (const TCHAR* Name : {TEXT("DensityBuffer"), TEXT("VelocityBuffer"), TEXT("VelocityDensityBuffer"), TEXT("VelocityDensityMap"), TEXT("CloudVelocity"), TEXT("CloudDensity")})
            M->SetTextureParameterValue(Name, Packed);
        M->SetTextureParameterValue(TEXT("PressureBuffer"), FindRenderTarget(TEXT("RT_PressureDivergence")));
        M->SetTextureParameterValue(TEXT("DivergenceBuffer"), FindRenderTarget(TEXT("RT_PressureDivergenceTemp")));
        M->SetTextureParameterValue(TEXT("PaintBuffer"), FindRenderTarget(TEXT("RT_Painter")));
        M->SetScalarParameterValue(TEXT("FlowMapUVOffsetRandomize"), RandomizeNoiseOffsets ? FMath::FRand() : 0.f);
        if (TraceMeshComponent)
        {
            M->SetVectorParameterValue(TEXT("TraceMeshPos"), FLinearColor(TraceMeshComponent->GetComponentLocation()));
            M->SetVectorParameterValue(TEXT("TraceMeshSize"), FLinearColor(TraceMeshComponent->GetComponentScale()));
        }
        return M;
    };
    MI_Output = Create(OutputMaterials, OutputMaterialSelected, false);
    MI_SecondaryOutput = Create(SecondaryOutputMaterials, SecondaryOutputMaterialSelected, true);
    MI_TertiaryOutput = Create(TertiaryOutputMaterials, TertiaryOutputMaterialSelected, false);
    SecondaryMaterialsPresent = MI_SecondaryOutput != nullptr; TertiaryMaterialsPresent = MI_TertiaryOutput != nullptr;
    if (TraceMeshComponent)
    {
        TraceMeshComponent->SetVisibility(true);
        const bool HideSurface = TraceMeshInvisible && (Cast<AFluidNinjaCppActor>(GetOwner()) || !ShowTraceMeshOnStandaloneOwner);
        TraceMeshComponent->SetMaterial(0, DisableComponent ? InactiveGrayMaterial : (HideSurface ? NullMaterial : static_cast<UMaterialInterface*>(MI_Output)));
        TraceMeshComponent->SetTranslucentSortPriority(TraceMeshTranslucentSortPrio);
    }
    const FName ActorTags[] = {Apply1stOutMatToActorsWithTag, Apply2ndOutMatToActorsWithTag, Apply3rdOutMatToActorsWithTag};
    const FName OutputComponentTags[] = {Apply1stOutMatToComponentsWithTag, Apply2ndOutMatToComponentsWithTag, Apply3rdOutMatToComponentsWithTag};
    UMaterialInstanceDynamic* Outputs[] = {MI_Output, MI_SecondaryOutput, MI_TertiaryOutput};
    for (int32 I = 0; I < 3; ++I)
    {
        if (!Outputs[I] || ActorTags[I].IsNone()) continue;
        TArray<AActor*> Targets; UGameplayStatics::GetAllActorsWithTag(this, ActorTags[I], Targets);
        for (AActor* Actor : Targets)
        {
            TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);
            for (UPrimitiveComponent* Primitive : Primitives)
                if (OutputComponentTags[I].IsNone() || Primitive->ComponentHasTag(OutputComponentTags[I])) Primitive->SetMaterial(0, Outputs[I]);
            if (UVolumetricCloudComponent* Cloud = Actor->FindComponentByClass<UVolumetricCloudComponent>()) Cloud->SetMaterial(Outputs[I]);
        }
    }
    MaterialCollectionPresent = SetInternalParamsToMaterialParamCollection != nullptr;
    if (MaterialCollectionPresent && TraceMeshComponent)
    {
        UKismetMaterialLibrary::SetVectorParameterValue(this, SetInternalParamsToMaterialParamCollection, TEXT("TraceMeshPos"), FLinearColor(TraceMeshComponent->GetComponentLocation()));
        UKismetMaterialLibrary::SetVectorParameterValue(this, SetInternalParamsToMaterialParamCollection, TEXT("TraceMeshSize"), FLinearColor(TraceMeshComponent->GetComponentScale()));
    }
    NiagaraSystemsToDrive.Reset();
    if (!FeedTaggedActorNiagaraComponent.IsNone())
    {
        TArray<AActor*> Targets; UGameplayStatics::GetAllActorsWithTag(this, FeedTaggedActorNiagaraComponent, Targets);
        for (AActor* Actor : Targets)
        {
            TInlineComponentArray<UNiagaraComponent*> Systems(Actor);
            for (UNiagaraComponent* N : Systems)
            {
                NiagaraSystemsToDrive.AddUnique(N);
                UTextureRenderTarget2D* Packed = FindRenderTarget(SimplePainterMode && !EnablePainterDoubleBuffering ? TEXT("RT_Painter") : TEXT("RT_Composite"));
                UNiagaraFunctionLibrary::SetTextureObject(N, TEXT("NinjaVelocityDensityBuffer"), Packed);
                N->SetVariableTexture(TEXT("User.NinjaVelocityDensityBufferRaw"), Packed);
                if (Make1stOutputAvailableForNiagara) UNiagaraFunctionLibrary::SetTextureObject(N, TEXT("NinjaOutputBuffer"), FindRenderTarget(TEXT("RT_Output")));
                if (MakePressureAvailableForNiagara)
                {
                    UNiagaraFunctionLibrary::SetTextureObject(N, TEXT("NinjaPressureDivergenceBuffer"), FindRenderTarget(TEXT("RT_PressureDivergenceTemp")));
                    N->SetVariableTexture(TEXT("User.NinjaPressureDivergenceBufferRaw"), FindRenderTarget(TEXT("RT_PressureDivergenceTemp")));
                }
                if (TraceMeshComponent)
                {
                    N->SetVectorParameter(TEXT("TraceMeshSize"), TraceMeshComponent->GetComponentScale());
                    if (!LWCSupport || !LWCAvoidNiagaraWarnings) N->SetVectorParameter(TEXT("TraceMeshPos"), TraceMeshComponent->GetComponentLocation());
                    if (LWCSupport) N->SetVariablePosition(TEXT("TraceMeshPosDouble"), TraceMeshComponent->GetComponentLocation());
                }
                if (ForceMaxSamplingFPS_ToNiagara) { N->SetForceSolo(true); N->SetComponentTickInterval(1.f / FMath::Max(1, MaxSamplingFPS)); if (bReinitializeNiagara) N->ReinitializeSystem(); }
            }
        }
    }
    NiagaraSystemsPresent = !NiagaraSystemsToDrive.IsEmpty();
}
