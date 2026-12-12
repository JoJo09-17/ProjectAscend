#include "FluidNinjaCppComponent.h"
#include "FluidNinjaCppActor.h"
#include "FluidNinjaPresetAsset.h"
#include "FluidNinjaWaterPreset.h"
#include "FluidNinjaWaterSimulation.h"
#include "FluidNinjaTraceQuery.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UnrealType.h"
#include "NiagaraComponent.h"
#include "Misc/PackageName.h"
#include "Engine/CollisionProfile.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/LatentActionManager.h"
#include "AscendWindNinjaBridge.h"
#include "SceneView.h"

UFluidNinjaCppComponent::UFluidNinjaCppComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_DuringPhysics;
    PrimaryComponentTick.TickInterval = 0.0083f;
    bAutoActivate = true;
}

void UFluidNinjaCppComponent::BeginPlay()
{
    Super::BeginPlay();
    // Source channel discovery precedes its delayed trace-mesh initialization
    // on normal startup. Proximity-suppressed components defer discovery until replay.
    if (!DisableComponent && !TickBlocker && !ComponentActivatedByPawnProximity) ResolveTraceChannels();
    // Blueprint components begin before their Actor binds TraceMeshComponent.
    // SetTraceMeshProperties retries that binding after a 0.1s latent delay.
    // Keep the same startup boundary for the native container, while explicit
    // InitializeSimulation calls (including controlled tests) stay synchronous.
    StartupPending = !bTraceMeshReadyAtSpawn || !TraceMeshComponent;
    SamplingFPS = MaxSamplingFPS;
    TickRateCustom = 1.0 / FMath::Max(1, MaxSamplingFPS);
    if (!StartupPending) return; // RunScheduledSimulation initializes on the first eligible tick.
    UKismetSystemLibrary::Delay(this, 0.1f, FLatentActionInfo(0, 11001, TEXT("CompleteStartup"), this));
}

void UFluidNinjaCppComponent::CompleteStartup(int32 Linkage)
{
    StartupPending = false;
    if (!DisableComponent && !TickBlocker && (!ComponentActivatedByPawnProximity || PawnInsideActivationBounds)) InitializeSimulation();
}

void UFluidNinjaCppComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    RestoreCameraFacingRotationInheritance();
    // GC can finish component teardown after a transient/preview world is gone.
    if (UWorld* World = GetWorld()) { World->GetLatentActionManager().RemoveActionsForObject(this); }
    StartupPending = false;
    CustomTickStarted = false;
    if (NiagaraBasedPainter) { NiagaraBasedPainter->DestroyComponent(); NiagaraBasedPainter = nullptr; }
    ComponentShutdownEvent.Broadcast();
    PendingInjections.Reset();
    RenderTargetsMap.Reset();
    WaterSimulation = nullptr;
    WindPainterScratch = nullptr;
    LastWindMotorCount = 0;
    OwnerTrackIds.Reset(); OwnerTrackPositions.Reset();
    InitDone = false;
    StopScreenFireCapture();
    StencilView.Reset();
    Super::EndPlay(Reason);
}

UTextureRenderTarget2D* UFluidNinjaCppComponent::FindRenderTarget(const TCHAR* Name) const
{
    UTextureRenderTarget2D* const* Found = RenderTargetsMap.Find(Name);
    return Found ? *Found : nullptr;
}

// Original material packs velocity and density into the same composite texture.
UTextureRenderTarget2D* UFluidNinjaCppComponent::GetDensityRenderTarget() const { return UsesWaterSolver() ? (WaterSimulation ? WaterSimulation->GetBuffer() : nullptr) : FindRenderTarget(SimplePainterMode && !EnablePainterDoubleBuffering ? TEXT("RT_Painter") : TEXT("RT_Composite")); }
UTextureRenderTarget2D* UFluidNinjaCppComponent::GetVelocityRenderTarget() const { return GetDensityRenderTarget(); }
UTextureRenderTarget2D* UFluidNinjaCppComponent::GetOutputRenderTarget() const { return FindRenderTarget(TEXT("RT_Output")); }
UTextureRenderTarget2D* UFluidNinjaCppComponent::GetWindInputRenderTarget() const { return WindPainterScratch; }

void UFluidNinjaCppComponent::LoadPreset(UDataTable* Table)
{
    if (!Table || !Table->GetRowStruct()) return;
    FStrProperty* Source = nullptr;
    for (TFieldIterator<FProperty> It(Table->GetRowStruct()); It; ++It)
        if (Table->GetRowStruct()->GetAuthoredNameForField(*It) == TEXT("SourceString")) Source = CastField<FStrProperty>(*It);
    if (!Source) { UE_LOG(LogTemp, Error, TEXT("FluidNinja preset has no SourceString field: %s"), *Table->GetPathName()); return; }
    TMap<FString, FString> Values;
    for (const auto& Row : Table->GetRowMap())
        Values.Add(Row.Key.ToString(), Source->GetPropertyValue_InContainer(Row.Value));
    LoadedDataTable = Table;
    LoadedPresetAsset = nullptr;
    ApplyPresetValues(Values, FPackageName::GetLongPackagePath(Table->GetOutermost()->GetName()), nullptr);
}

void UFluidNinjaCppComponent::LoadPresetAsset(UFluidNinjaPresetAsset* Asset)
{
    if (!Asset) return;
    LoadedDataTable = nullptr;
    LoadedPresetAsset = Asset;
    ApplyPresetValues(Asset->GetPresetValues(), Asset->SourceDirectory, Asset);
    ResolveScalarOverrides();
}

bool UFluidNinjaCppComponent::ApplyRuntimePreset(UFluidNinjaPresetAsset* Preset, UMaterialInterface* OutputMaterial, bool bClearSimulation)
{
    if (!IsValid(Preset) || !IsValid(OutputMaterial) || Cast<UMaterialInstanceDynamic>(OutputMaterial) ||
        SimulationMode != EFluidNinjaSimulationMode::SmokeFire) return false;
    DefaultPresetAsset = Preset;
    OutputMaterialSelected = OutputMaterials.AddUnique(OutputMaterial);
    LoadPresetAsset(Preset);
    if (!InitDone) return true; // CompleteStartup/StepSimulation applies this selection normally.

    // Refresh texture inputs as well as scalars. Do not reinitialize the simulation:
    // that would replace buffers, reset canvas motion and restart Niagara painters.
    CreateDynamicMaterialInstances();
    SetAdditionalFluidsimParams();
    ForwardPainterScalars();
    CreateOutputMaterials(false);
    if (bClearSimulation)
    {
        ResetSimulation();
        OwnerTrackIds.Reset(); OwnerTrackPositions.Reset();
        PositionArray.Reset(); LastPositionArray.Reset(); VelocityArray.Reset(); BrushSizeArray.Reset();
        LastPainterTrackIds.Reset();
        // The shared Niagara input is external to RenderTargetsMap. Discard the old
        // element's queued stamps, but keep the same RT and all producer bindings.
        if (UseRenderTargetAsInput && IsValid(InputRenderTarget))
            UKismetRenderingLibrary::ClearRenderTarget2D(this, Cast<UTextureRenderTarget2D>(InputRenderTarget),
                SignedVelocityRenderTargetInput ? FLinearColor::Transparent : FLinearColor(0.5f, 0.5f, 0.f, 0.f));
    }
    return true;
}

void UFluidNinjaCppComponent::ApplyPresetValues(const TMap<FString,FString>& Values, const FString& Directory, UFluidNinjaPresetAsset* Asset)
{
    PresetMap.Reset();
    for (const auto& Value : Values) PresetMap.Add(Value.Key, FCString::Atod(*Value.Value));
    // Exact ParsePresetMapAndSetVariables missing-key fallbacks, not arbitrary CDO defaults.
    const struct { const TCHAR* Name; double Fallback; } Numeric[] = {
        {TEXT("VeloOffsetX"),0}, {TEXT("VeloOffsetY"),0}, {TEXT("VeloFromBrushMotion"),0},
        {TEXT("VeloStrength"),0}, {TEXT("VeloRotate"),0}, {TEXT("VeloAmpNoise"),0},
        {TEXT("InputFeedback"),0}, {TEXT("FlowFeedback"),0}, {TEXT("Divergence"),0},
        {TEXT("BrushSize"),0}, {TEXT("BrushStrength"),0}, {TEXT("BrushHardness"),0},
        {TEXT("DensityTxtMult"),1}, {TEXT("BrushPuncture"),0}, {TEXT("VeloDirNoise"),0},
        {TEXT("Speed"),0}, {TEXT("VeloFromSimAreaMotion"),0}, {TEXT("SimEdgeBouncyness"),0.5},
        {TEXT("FadeDensityAtSimEdge"),0}, {TEXT("VeloDirNoiseSize"),1}, {TEXT("VeloDirNoiseSpeed"),1},
        {TEXT("EdgeMaskWidth"),0.25}, {TEXT("DensityTxtScale"),0}, {TEXT("DensityTxtOffsetX"),0},
        {TEXT("DensityTxtOffsetY"),0}, {TEXT("BrushNoise"),0}, {TEXT("VeloInputTile"),0},
        {TEXT("VeloInputOffsetSpeed"),0}, {TEXT("DensityInputNoiseAmp"),0}, {TEXT("DensityInputNoiseOffset"),0},
        {TEXT("DensityInputNoiseTile"),0}, {TEXT("BrushRnd"),0}, {TEXT("OffsetFromSimAreaMotion"),1}
    };
    for (const auto& Entry : Numeric)
    {
        if (UseRenderTargetAsInput && (FCString::Strcmp(Entry.Name, TEXT("DensityTxtScale")) == 0 || FCString::Strcmp(Entry.Name, TEXT("DensityTxtOffsetX")) == 0 || FCString::Strcmp(Entry.Name, TEXT("DensityTxtOffsetY")) == 0)) continue;
        const FString* Text = Values.Find(Entry.Name);
        const double Value = Text ? FCString::Atod(**Text) : Entry.Fallback;
        if (FNumericProperty* P = FindFProperty<FNumericProperty>(GetClass(), Entry.Name))
            P->SetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(this), Value);
    }
    EraserMode = FCString::Atod(*Values.FindRef(TEXT("EraserMode"))) > 0;
    MetaData = Values.FindRef(TEXT("MetaData"));
    if (MetaData.IsEmpty()) MetaData = TEXT("Add your notes, instructions, author data here.");
    LoadedDataTablePath = Directory;
    auto Texture = [&](const TCHAR* Key, const TCHAR* Fallback) -> UTexture2D*
    {
        if (Asset)
        {
            UTexture2D* Selected = FCString::Strcmp(Key, TEXT("DensityTemplate")) == 0 ? Asset->DensityTexture.Get() : Asset->VelocityTexture.Get();
            return Selected ? Selected : (Fallback ? LoadObject<UTexture2D>(nullptr, Fallback) : nullptr);
        }
        FString Path = Values.FindRef(Key);
        if (!Path.IsEmpty() && !Path.Equals(TEXT("None"), ESearchCase::IgnoreCase))
        {
            if (!Path.StartsWith(TEXT("/"))) Path = LoadedDataTablePath / Path;
            if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *Path)) return T;
        }
        return Fallback ? LoadObject<UTexture2D>(nullptr, Fallback) : nullptr;
    };
    DensityTemplate = Values.FindRef(TEXT("DensityTemplate")); VelocityTemplate = Values.FindRef(TEXT("VelocityTemplate"));
    DensityInput = OverwritePresetDensityInput ? OverwritePresetDensityInput : Texture(TEXT("DensityTemplate"), TEXT("/Game/FluidNinjaLive/Core/Assets/T_Black.T_Black"));
    VelocityInput = OverwritePresetVelocityInput ? OverwritePresetVelocityInput : Texture(TEXT("VelocityTemplate"), nullptr);
}

void UFluidNinjaCppComponent::ResolveTraceChannels()
{
    if (PreferredTraceChannelName.IsEmpty()) PreferredTraceChannelName = TEXT("FluidTrace");
    for (int32 I = 0; I < ECC_OverlapAll_Deprecated; ++I)
        if (UCollisionProfile::Get()->ReturnChannelNameFromContainerIndex(I).ToString() == PreferredTraceChannelName)
        {
            CollisionChannel = ECollisionChannel(I);
            TraceChannel = UEngineTypes::ConvertToTraceType(CollisionChannel);
            TraceChannelsSet = true;
            break;
        }
}

UStaticMeshComponent* UFluidNinjaCppComponent::ResolveTraceMesh() const
{
    AActor* Owner = GetOwner();
    if (!Owner) return nullptr;
    if (!TraceMeshReference.ComponentProperty.IsNone() || !TraceMeshReference.PathToComponent.IsEmpty() || TraceMeshReference.OverrideComponent.IsValid())
    {
        UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(TraceMeshReference.GetComponent(Owner));
        return IsValid(Mesh) && Mesh->GetOwner() == Owner ? Mesh : nullptr;
    }
    if (IsValid(TraceMeshComponent) && TraceMeshComponent->GetOwner() == Owner) return TraceMeshComponent;
    UStaticMeshComponent* Match = nullptr;
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);
    for (UStaticMeshComponent* Mesh : Meshes)
        if (Mesh->GetFName() == TEXT("TraceMesh") || Mesh->ComponentHasTag(TEXT("TraceMesh")))
        {
            if (Match) return nullptr; // Ambiguous: require an explicit selection.
            Match = Mesh;
        }
    return Match;
}

void UFluidNinjaCppComponent::InitializeSimulation()
{
    InitDone = false;
    WindPainterScratch = nullptr;
    LastWindMotorCount = 0;
    if (!GetWorld() || ResolutionX < 1 || ResolutionY < 1) return;
    OwnerTrackIds.Reset(); OwnerTrackPositions.Reset(); NextOwnerTrackId = 1000000;
    TraceMeshComponent = ResolveTraceMesh();
    if (!TraceMeshComponent)
    {
        UE_LOG(LogTemp, Warning, TEXT("FluidNinja %s: select a TraceMeshReference on the owning actor before initializing."), *GetPathName());
        return;
    }
    if (UsesWaterSolver())
    {
        if (NiagaraBasedPainter) { GetOwner()->RemoveInstanceComponent(NiagaraBasedPainter); NiagaraBasedPainter->DestroyComponent(); NiagaraBasedPainter = nullptr; }
        RenderTargetsMap.Reset(); PendingInjections.Reset();
        if (!WaterPreset) WaterPreset = LoadObject<UFluidNinjaWaterPreset>(nullptr, TEXT("/Game/FluidNinjaLive/Cpp/Water2D/DA_Water2D_DamBreak.DA_Water2D_DamBreak"));
        WaterSimulation = NewObject<UFluidNinjaWaterSimulation>(this, NAME_None, RF_Transient);
        ResolveTraceChannels();
        TraceMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        TraceMeshComponent->SetCollisionResponseToChannel(CollisionChannel, ECR_Block);
        TraceMeshInitialRotation = TraceMeshComponent->GetComponentRotation();
        TraceMeshSizeCoeff = BrushScaledInverselyByTraceMeshSize ? 1.0 / FMath::Max(0.000001, TraceMeshComponent->Bounds.BoxExtent.GetMax() * double(0.001f)) : 1.0;
        SamplingFPS = MaxSamplingFPS;
        TickRateCustom = 1.0 / FMath::Max(1, MaxSamplingFPS);
        LoadedPresetAsset = nullptr; LoadedDataTable = nullptr;
        InitDone = WaterSimulation->Initialize(WaterPreset, TraceMeshComponent, SimulationMode == EFluidNinjaSimulationMode::FLIPWater);
        MI_Output = WaterSimulation->GetMaterial();
        return;
    }
    WaterSimulation = nullptr;
    if (CameraFacingTraceMesh && int32(TraceMeshMovingInWorldSpace) > 3) TraceMeshMovingInWorldSpace = EFluidNinjaQuantizerMode::NewEnumerator5;
    static const int32 QuantizerSteps[] = {-3, -2, -1, 0, 1, 2, 3, 4, 5, 10, 20, 30, 50, 100, 500};
    QuantizerStepSize = QuantizerSteps[FMath::Clamp(int32(TraceMeshMovingInWorldSpace), 0, 14)];
    const double InitialFlowFeedback = FlowFeedback;
    const double InitialDivergence = Divergence;
    const double InitialSpeed = Speed;
    if (DefaultPresetAsset) LoadPresetAsset(DefaultPresetAsset);
    else if (DefaultPreset) LoadPreset(DefaultPreset); // Untouched legacy assets remain supported.
    else
    {
        DefaultPresetAsset = LoadObject<UFluidNinjaPresetAsset>(nullptr, TEXT("/Game/FluidNinjaLive/Presets/DA_NinjaLive_Default.DA_NinjaLive_Default"));
        LoadPresetAsset(DefaultPresetAsset);
    }
    // Signed wind forces need float painter channels. Do this after preset loading,
    // before targets are allocated; 8-bit simple painters would clip negative wind.
    if (bReceiveWindMotors && SimplePainterMode) { Force8bitSimplePainterBuffers = false; }
    ResolveTraceChannels();
    if (TraceMeshComponent)
    {
        TraceMeshPos = TraceMeshLastPos = TraceMeshPosInitialWorld = TraceMeshComponent->GetComponentLocation();
        TraceMeshParentPos = TraceMeshParentLastPos = TraceMeshComponent->GetAttachParent() ? TraceMeshComponent->GetAttachParent()->GetComponentLocation() : TraceMeshPos;
        TraceMeshPosInitialLocal = TraceMeshPos - TraceMeshParentPos;
        const double Grid = FMath::Max(QuantizerStepSize, 1) * 100.0;
        TraceMeshPosInitialFractionalPart = FVector(FMath::Frac(TraceMeshPos.X / Grid), FMath::Frac(TraceMeshPos.Y / Grid), FMath::Frac(TraceMeshPos.Z / Grid));
        if (QuantizerStepSize > 0 || MovementIsLockedOnThisAxis != EFluidNinjaQuantizerAxisIgnore::NewEnumerator5)
        {
            TraceMeshComponent->SetAbsolute(true, false, false);
            TraceMeshComponent->SetWorldLocation(TraceMeshPos);
        }
        TraceMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        TraceMeshComponent->SetCollisionObjectType(TraceMeshIsAlsoInteractionVolume ? ECC_WorldDynamic : ECC_WorldStatic);
        TraceMeshComponent->SetCollisionResponseToAllChannels(TraceMeshIsAlsoInteractionVolume ? ECR_Overlap : ECR_Ignore);
        TraceMeshComponent->SetCollisionResponseToChannel(CollisionChannel, ECR_Block);
        TraceMeshComponent->SetGenerateOverlapEvents(TraceMeshIsAlsoInteractionVolume);
        const double MaxExtent = TraceMeshComponent->Bounds.BoxExtent.GetMax();
        // The migrated Blueprint bytecode retains the original float literal, then
        // promotes it to double. Preserve it: the tiny brush-size error accumulates
        // visibly in the half-float pressure/advection feedback loop.
        TraceMeshSizeCoeff = BrushScaledInverselyByTraceMeshSize ? 1.0 / FMath::Max(0.000001, MaxExtent * double(0.001f)) : 1.0;
    }
    SamplingFPS = MaxSamplingFPS;
    // FPS-PRECISION-RESOLUTION preserves the authored line flag for interpolation,
    // then selects the line-capable system whenever velocity generation needs it.
    PV2_Interpolation = PV2_Connect_TrackpointsWithLines;
    PV2_Connect_TrackpointsWithLines |= PV2_GenerateVelocity;
    TraceMeshInitialRotation = TraceMeshComponent->GetComponentRotation();
    LODlevel = FMath::Max(1, LOD_Steps);
    TickRateCustom = 1.0 / FMath::Max(1, MaxSamplingFPS);
    LODInitialized = false;
    SetComponentTickInterval(UseUnrealNativeEventTick ? 1.f / FMath::Max(1.0, LimitUnrealNativeEventTick) : 0.0083f);
    RenderTargetsMap.Reset();
    // ProximityActivation-MasterVars-Quantizer-OutMat forces this at runtime,
    // even when the authored instance checkbox is false (notably simple painters).
    if (UsePAINTER_V2_ToTrackObjects && !SingleTargetMode_LEGACY) EnablePainterDoubleBuffering = true;
    TArray<FString> Targets = RenderTargetsList;
    if (SimulationMode == EFluidNinjaSimulationMode::CanvasFLIP)
    {
        SimplePainterMode = false;
        Targets.Append({TEXT("RT_FlipMarkers"),TEXT("RT_FlipMass")});
    }
    for (const FString& Name : Targets)
    {
        if (Name == TEXT("RT_Output") && !Make1stOutputAvailableFor2ndOutput && !Make1stOutputAvailableForNiagara) continue;
        if (Name == TEXT("RT_DensityInputMaterial") && (SimplePainterMode || (InputMaterials.IsEmpty() && !InputSceneCaptureCamera))) continue;
        if (SimplePainterMode && Name != TEXT("RT_Painter") && Name != TEXT("RT_Output") && !(Name == TEXT("RT_Composite") && EnablePainterDoubleBuffering)) continue;
        UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
#if WITH_EDITOR
        if (GetWorld()->WorldType == EWorldType::Editor) RT->SetFlags(RF_Transient | RF_DuplicateTransient | RF_TextExportTransient);
#endif
        RT->RenderTargetFormat = SimPrecision == EFluidNinjaSimPrecision_Enum::NewEnumerator3 ? RTF_RGBA32f : RTF_RGBA16f;
        if (Name.Contains(TEXT("PressureDivergence")))
            RT->RenderTargetFormat = SimPrecision == EFluidNinjaSimPrecision_Enum::NewEnumerator3 ? RTF_RG32f : RTF_RG16f;
        if (Name == TEXT("RT_DensityInputMaterial") && !RGB_InputMaterial)
            RT->RenderTargetFormat = SimPrecision == EFluidNinjaSimPrecision_Enum::NewEnumerator3 ? RTF_R32f : RTF_R16f;
        int32 Width = ResolutionX, Height = ResolutionY;
        if (Name.Contains(TEXT("PressureDivergence")) && HalfResPressureAndDivergenceBuffers)
        {
            Width = FMath::Max(1, Width / 2); Height = FMath::Max(1, Height / 2);
        }
        if (Name == TEXT("RT_Output"))
        {
            if (Force8bitOutputBuffer) RT->RenderTargetFormat = RTF_RGBA8;
            if (Force2xResolutionOutputBuffer) { Width *= 2; Height *= 2; }
        }
        if (SimplePainterMode && Force8bitSimplePainterBuffers && !UsePAINTER_V2_ToTrackObjects && (Name == TEXT("RT_Composite") || Name == TEXT("RT_Painter"))) RT->RenderTargetFormat = RTF_RGBA8;
        if (Name.StartsWith(TEXT("RT_Flip"))) RT->RenderTargetFormat = RTF_RGBA16f;
        RT->ClearColor = FLinearColor::Black;
        RT->AddressX = RT->AddressY = SimAreaClamp && Name != TEXT("RT_DensityInputMaterial") ? TA_Clamp : TA_Wrap;
        RT->Filter = TF_Bilinear;
        RT->LODGroup = TEXTUREGROUP_RenderTarget;
        RT->bAutoGenerateMips = false;
        RT->InitAutoFormat(Width, Height);
        RT->UpdateResourceImmediate(true);
        RenderTargetsMap.Add(Name, RT);
    }
    UseInputMaterials = InputMaterials.IsValidIndex(InputMaterialSelected) && InputMaterials[InputMaterialSelected];
    CreateDynamicMaterialInstances();
    // Original MIDs are created before preset parsing. These initialization
    // scalars retain the authored values for the first solve, then update afterwards.
    if (MI_CompositeAndGradient) MI_CompositeAndGradient->SetScalarParameterValue(TEXT("FlowFeedback"), InitialFlowFeedback);
    if (MI_Divergence) MI_Divergence->SetScalarParameterValue(TEXT("Divergence"), InitialDivergence);
    for (UMaterialInstanceDynamic* Material : {MI_Advection, MI_Divergence, MI_PressureCycle1, MI_PressureCycle2, MI_CompositeAndGradient})
        if (Material) Material->SetScalarParameterValue(TEXT("TexelSizeMult"), HalfResPressureAndDivergenceBuffers ? 1.0 : InitialSpeed);
    CreateOutputMaterials();
    if (EnableRayMarching && !IsValid(LightDirectionProvider))
    {
        LightDirectionProvider = GetOwner();
        LightDirectionSourceIsRotation_NOT_Pos = true;
        SunLatitude = 1000; SunLongitude = 1000; SunHeight = 5000;
        ForceManualSunPosition = true;
    }
    InitDone = MI_CompositeAndGradient && MI_Advection && MI_Divergence && MI_PressureCycle1 && MI_PressureCycle2;
    ResetSimulation();
    InitializePainterV2();
    if (!InitDone) UE_LOG(LogTemp, Error, TEXT("FluidNinja: native simulation initialization failed"));
}

void UFluidNinjaCppComponent::ResetSimulation()
{
    PreviousViewportProjection.Reset();
    if (UsesWaterSolver())
    {
        PendingInjections.Reset();
        if (WaterSimulation) WaterSimulation->Reset();
        return;
    }
    ActorInputCollection = false;
    for (const auto& Pair : RenderTargetsMap)
        if (Pair.Value) UKismetRenderingLibrary::ClearRenderTarget2D(this, Pair.Value, FLinearColor::Black);
    PendingInjections.Reset();
}

void UFluidNinjaCppComponent::Draw(UMaterialInterface* Material, const TCHAR* Name)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_MaterialDrawSubmission);
    TRACE_CPUPROFILER_EVENT_SCOPE_TEXT(Name);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, MaterialDrawSubmissionMs);
    CSV_CUSTOM_STAT(FluidNinjaOptimization, DrawRequests, 1, ECsvCustomStatOp::Accumulate);
    if (Material && FindRenderTarget(Name)) UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, FindRenderTarget(Name), Material);
}

void UFluidNinjaCppComponent::StepSimulation(float DeltaTime)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_StepSimulation);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, StepSimulationMs);
    if (DisableComponent || TickBlocker || DeltaTime <= 0.f) return;
    if (ComponentActivatedByPawnProximity && !PawnInsideActivationBounds) return;
    if (StartupPending) return;
    if (!InitDone) InitializeSimulation();
    if (!InitDone) return;
    DeltaSeconds = DeltaTime;
    if (UsesWaterSolver())
    {
        if (!WaterSimulation) return;
        for (const FFluidNinjaCppInjection& I : PendingInjections)
        {
            const FVector2D Velocity = I.bExplicitVelocity ? FVector2D(I.ExplicitVelocity.R, I.ExplicitVelocity.G) : (I.UV - I.PreviousUV) / FMath::Max(DeltaTime, 0.001f);
            if (I.Density > 0 && SimulationMode == EFluidNinjaSimulationMode::FLIPWater)
            {
                // Preserve the preview's exact 60 Hz conversion at the fixed-rate entry point.
                const double TraceDt = DeltaTime == 1.f/60.f ? 1.0/60.0 : FMath::Max(double(DeltaTime), .001);
                WaterSimulation->QueueSurfaceTrace(I.TrackId, I.PreviousUV, I.UV,
                    I.bExplicitVelocity ? Velocity : (I.UV-I.PreviousUV)/TraceDt);
            }
            WaterSimulation->Inject(I.UV, I.Radius, (WaterInteractionAddsLiquid || SimulationMode == EFluidNinjaSimulationMode::FLIPWater) ? I.Density * DeltaTime : 0, Velocity);
        }
        ApplyWindMotors(DeltaTime);
        PendingInjections.Reset(); ActorInputCollection = false;
        WaterSimulation->Step(DeltaTime);
        return;
    }
    ResolveScalarOverrides();
    UpdateViewportHistory();
    PaintInputs(DeltaTime);
    DynamicSimspeedAndWorldOffsetAdjustment();
    CoreFluidsimOPs();
    SetAdditionalFluidsimParams();
    if (EnableRayMarching) UpdateRaymarchLighting();
    ForwardPainterScalars();
}

void UFluidNinjaCppComponent::ApplyWindMotors(float DeltaTime)
{
    LastWindMotorCount = 0;
    if (SimulationMode == EFluidNinjaSimulationMode::SmokeFire && !SimplePainterMode)
    {
        // Reset on the next step, rather than immediately after Draw: material
        // rendering is deferred and must retain this step's composed input.
        UTextureRenderTarget2D* Painter = FindRenderTarget(TEXT("RT_Painter"));
        if (MI_CompositeAndGradient) MI_CompositeAndGradient->SetTextureParameterValue(TEXT("VeloPainter"), Painter);
        if (MI_Divergence) MI_Divergence->SetTextureParameterValue(TEXT("Texture3"), Painter);
    }
    if (!bReceiveWindMotors || !IsValid(TraceMeshComponent) || !TraceMeshComponent->GetStaticMesh() || DeltaTime <= 0.f) { return; }
    TArray<FAscendWindMotorGPU> Motors;
    FBox WindBounds = TraceMeshComponent->Bounds.GetBox();
    FAscendWindCanvasAxes Axes;
    const bool bViewport = UsesViewportUV();
    if (bViewport)
    {
        FSceneViewProjectionData Projection;
        if (!GetViewportProjection(Projection)) return;
        const FMatrix VP = Projection.ComputeViewProjectionMatrix();
        const FVector4 Anchor = VP.TransformPosition(GetOwner()->GetActorLocation());
        if (Anchor.W <= UE_SMALL_NUMBER) return;
        const FMatrix InvVP = VP.Inverse();
        auto Unproject = [&](double X, double Y)
        {
            const FVector4 P = InvVP.TransformFVector4(FVector4(X * Anchor.W,Y * Anchor.W,Anchor.Z,Anchor.W));
            return FVector(P) / P.W;
        };
        Axes.Origin = Unproject(-1,1);
        Axes.U = Unproject(1,1) - Axes.Origin;
        Axes.V = Unproject(-1,-1) - Axes.Origin;
        WindBounds = FBox(ForceInit);
        for (FVector Corner : {Axes.Origin, Axes.Origin + Axes.U, Axes.Origin + Axes.V, Axes.Origin + Axes.U + Axes.V}) WindBounds += Corner;
    }
    GatherAscendWindMotorsForCanvas(GetWorld(), WindBounds, DeltaTime, Motors);
    LastWindMotorCount = Motors.Num();
    if (Motors.IsEmpty()) { return; }
    if (UsesWaterSolver())
    {
        if (WaterSimulation) { WaterSimulation->ApplyWindMotors(Motors, TraceMeshComponent, DeltaTime, WindWaterForceScale); }
        return;
    }
    UTextureRenderTarget2D* Painter = FindRenderTarget(TEXT("RT_Painter"));
    if (!Painter) { return; }
    if (!WindPainterScratch || WindPainterScratch->SizeX != Painter->SizeX ||
        WindPainterScratch->SizeY != Painter->SizeY || WindPainterScratch->GetFormat() != Painter->GetFormat())
    {
        WindPainterScratch = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
        WindPainterScratch->bSupportsUAV = true;
        WindPainterScratch->AddressX = WindPainterScratch->AddressY = TA_Clamp;
        WindPainterScratch->Filter = TF_Bilinear;
        WindPainterScratch->InitCustomFormat(Painter->SizeX, Painter->SizeY, Painter->GetFormat(), true);
        WindPainterScratch->UpdateResourceImmediate(true);
    }
    const bool bApplied = ApplyAscendWindMotorsToNinjaPainter(TraceMeshComponent, Painter, WindPainterScratch, Motors,
        DeltaTime, WindPainterVelocityScale, SimplePainterMode, bViewport ? &Axes : nullptr);
    if (!SimplePainterMode)
    {
        // Wind is a fresh input for this solver step. Never feed it back through
        // Painter V2 / the shifted painter on subsequent frames.
        if (bApplied)
        {
            if (MI_CompositeAndGradient) MI_CompositeAndGradient->SetTextureParameterValue(TEXT("VeloPainter"), WindPainterScratch);
            if (MI_Divergence) MI_Divergence->SetTextureParameterValue(TEXT("Texture3"), WindPainterScratch);
        }
        return;
    }
    // With SimplePainter double buffering, RT_Composite is the public output
    // while RT_Painter is kept for the next shift. Both need the same motor pass.
    if (SimplePainterMode && EnablePainterDoubleBuffering)
    {
        if (UTextureRenderTarget2D* Composite = FindRenderTarget(TEXT("RT_Composite")))
        {
            ApplyAscendWindMotorsToNinjaPainter(TraceMeshComponent, Composite, WindPainterScratch, Motors,
                DeltaTime, WindPainterVelocityScale);
        }
    }
}

void UFluidNinjaCppComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    // Restore inheritance even when simulation is paused or disabled.
    SyncCameraFacingRotationInheritance();
    if (!DisableComponent)
    {
        if (UseUnrealNativeEventTick) RunScheduledSimulation(DeltaTime);
        else if (!CustomTickStarted)
        {
            CustomTickStarted = true;
            UKismetSystemLibrary::Delay(this, TickRateCustom, FLatentActionInfo(0, 11003, TEXT("CustomSimulationTick"), this));
        }
    }
    // UActorComponent only performs this automatically for Blueprint classes.
    // Match that dispatch point for the native implementation as well.
    GetWorld()->GetLatentActionManager().ProcessLatentActions(this, GetWorld()->GetDeltaSeconds());
}

void UFluidNinjaCppComponent::CustomSimulationTick(int32 Linkage)
{
    // The Blueprint queues the next delay before executing this simulation cycle.
    const float SimDelta = TickRateCustom;
    UKismetSystemLibrary::Delay(this, TickRateCustom, FLatentActionInfo(0, 11003, TEXT("CustomSimulationTick"), this));
    RunScheduledSimulation(SimDelta);
}

void UFluidNinjaCppComponent::RunScheduledSimulation(float DeltaTime)
{
    if (StartupPending || DisableComponent || TickBlocker) return;
    if (ComponentActivatedByPawnProximity && !PawnInsideActivationBounds)
    {
        if (NiagaraBasedPainter && NiagaraBasedPainter->IsActive()) NiagaraBasedPainter->Deactivate();
        return;
    }
    if (!InitDone) InitializeSimulation();
    if (!InitDone) return;
    if (PauseSimWhenNotVisible && !GetOwner()->WasRecentlyRendered(WaitBeforePause)) return;
    UpdateCameraFacing();
    if (AFluidNinjaCppActor* Container = Cast<AFluidNinjaCppActor>(GetOwner())) Container->GatherSimulationInputs();
    else GatherOwnerInputs(DeltaTime);
    OnCollectExternalInputs.Broadcast(DeltaTime);
    StepSimulation(DeltaTime);
    UpdateLOD(DeltaTime);
}

void UFluidNinjaCppComponent::UpdateLOD(float DeltaTime)
{
    if (UsesWaterSolver()) return;
    if (!InitDone || (!LOD1_ReduceSimQuality && !LOD2_ReduceSamplingFPS)) return;
    LODElapsed += DeltaTime;
    if (LODInitialized && LODElapsed < LOD_CheckFrequency) return;
    LODElapsed = 0;
    if (!LODInitialized)
    {
        LOD_StepRange = (FMath::Max(LOD_FarBound, LOD_NearBound) - LOD_NearBound) / FMath::Max(1, LOD_Steps - 1);
        LOD_StepsArray.Reset();
        for (int32 Index = 0; Index < LOD_Steps; ++Index) LOD_StepsArray.Add(FMath::TruncToInt(LOD_NearBound + Index * LOD_StepRange));
        LODInitialized = true;
    }
    APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
    if (!Camera) return;
    const double Distance = GetOwner()->GetDistanceTo(Camera);
    if (Distance < LOD_NearBound) { LODlevel = LOD_Steps; FluidSolver1Iterations = PressureSolver1_MaxIterations; }
    else if (Distance > LOD_FarBound) { LODlevel = 1; FluidSolver1Iterations = 1; }
    else for (int32 Index = 0; Index < LOD_StepsArray.Num(); ++Index)
        if (Distance > LOD_StepsArray[Index] && Distance <= LOD_StepsArray[Index] + LOD_StepRange)
        {
            LODlevel = LOD_Steps - (Index + 1);
            FluidSolver1Iterations = FMath::Max(1, FMath::RoundToInt(PressureSolver1_MaxIterations * double(LODlevel) / FMath::Max(1, LOD_Steps)));
        }
    if (LOD2_ReduceSamplingFPS)
    {
        const double Rate = FMath::Max(double(MinSamplingFPS), double(LODlevel) / FMath::Max(1, LOD_Steps) * MaxSamplingFPS);
        SamplingFPS = FMath::TruncToInt(Rate);
        TickRateCustom = 1.0 / FMath::Max(1.0, Rate);
        if (Cast<AFluidNinjaCppActor>(GetOwner())) GetOwner()->SetActorTickInterval(TickRateCustom);
        if (UseUnrealNativeEventTick) SetComponentTickInterval(1.0 / FMath::Max(1.0, LimitUnrealNativeEventTick));
    }
}

void UFluidNinjaCppComponent::GatherOwnerInputs(float DeltaTime)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_GatherOwnerInputs);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, GatherOwnerInputsMs);
    FFluidNinjaTraceQueryScope QueryScope(this);
    if (!ContinuousInteractionWithOwnerActor || !TraceMeshComponent)
    {
        OwnerTrackIds.Reset(); OwnerTrackPositions.Reset();
        return;
    }
    TMap<FString, int32> ActiveIds;
    TMap<FString, FVector> ActivePositions;
    TInlineComponentArray<UPrimitiveComponent*> Parts(GetOwner());
    const bool OneType = ContinuousInteractionInclusiveObjType.Num() == 1;
    const ECollisionChannel Type = OneType ? UEngineTypes::ConvertToCollisionChannel(ContinuousInteractionInclusiveObjType[0]) : ECC_MAX;
    const double Radius = BrushSize * TraceMeshSizeCoeff * 0.5;
    for (UPrimitiveComponent* Part : Parts)
    {
        if (!IsValid(Part) || !Part->IsRegistered() || Part == TraceMeshComponent || Part == NiagaraBasedPainter) continue;
        USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(Part);
        if (ContinuousInteractionInclusiveObjType.IsEmpty()) continue;
        if (OneType && Type == ECC_Pawn && !Skeletal) continue;
        if (OneType && Type == ECC_WorldStatic && !Cast<UStaticMeshComponent>(Part)) continue;
        if (!ContinuousInteractionComponentNamesExact.IsEmpty() && !ContinuousInteractionComponentNamesExact.Contains(Part->GetFName())) continue;
        auto Inject = [&](FName Bone, FVector Position, double Scale)
        {
            const FString Key = FString::FromInt(Part->GetUniqueID()) + TEXT(":") + Bone.ToString();
            const int32* PreviousId = OwnerTrackIds.Find(Key);
            const int32 Id = PreviousId ? *PreviousId : NextOwnerTrackId++;
            const FVector* Previous = OwnerTrackPositions.Find(Key);
            const FVector Velocity = Previous && DeltaTime > SMALL_NUMBER ? (Position - *Previous) / DeltaTime : Part->GetComponentVelocity();
            ActiveIds.Add(Key, Id); ActivePositions.Add(Key, Position);
            InjectTrackedWorldPoint(Position, Velocity, Radius * Scale, BrushStrength, Id, !Skeletal, true);
        };
        if (Skeletal)
        {
            for (FName Bone : ContinuousInteractionBoneNamesExact)
            {
                if (!Skeletal->DoesSocketExist(Bone)) continue;
                const FVector Position = Skeletal->GetSocketLocation(Bone);
                const FName Parent = Skeletal->GetParentBone(Bone);
                const double Scale = BrushScaledByInteractingObjSize && !Parent.IsNone()
                    ? FVector::Distance(Position, Skeletal->GetBoneLocation(Parent)) * 0.01 * SkeletalMeshBrushScale : 1.0;
                Inject(Bone, Position, Scale);
            }
        }
        else Inject(NAME_None, Part->GetComponentLocation(), 1.0);
    }
    OwnerTrackIds = MoveTemp(ActiveIds);
    OwnerTrackPositions = MoveTemp(ActivePositions);
}

void UFluidNinjaCppComponent::RestoreCameraFacingRotationInheritance()
{
    if (UStaticMeshComponent* Mesh = CameraFacingRotationMesh.Get())
    {
        const FQuat WorldRotation = Mesh->GetComponentQuat();
        Mesh->SetUsingAbsoluteRotation(CameraFacingPreviousAbsoluteRotation);
        Mesh->SetWorldRotation(WorldRotation);
    }
    CameraFacingRotationMesh.Reset();
}

void UFluidNinjaCppComponent::SyncCameraFacingRotationInheritance()
{
    if (CameraFacingRotationMesh.IsValid() &&
        (!CameraFacingTraceMesh || CameraFacingRotationMesh.Get() != TraceMeshComponent))
        RestoreCameraFacingRotationInheritance();
    if (!CameraFacingTraceMesh || !IsValid(TraceMeshComponent)) return;
    if (!CameraFacingRotationMesh.IsValid())
    {
        CameraFacingRotationMesh = TraceMeshComponent;
        CameraFacingPreviousAbsoluteRotation = TraceMeshComponent->IsUsingAbsoluteRotation();
        const FQuat WorldRotation = TraceMeshComponent->GetComponentQuat();
        TraceMeshComponent->SetUsingAbsoluteRotation(true);
        TraceMeshComponent->SetWorldRotation(WorldRotation);
    }
}

void UFluidNinjaCppComponent::UpdateCameraFacing()
{
    SyncCameraFacingRotationInheritance();
    if (!CameraFacingTraceMesh || !TraceMeshComponent) return;
    APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
    if (!Camera) return;
    const FRotator Look = UKismetMathLibrary::FindLookAtRotation(static_cast<AActor*>(Camera)->GetActorLocation(), TraceMeshComponent->GetComponentLocation());
    FRotator Rotation;
    if (CameraFacing_LockY_Axis) Rotation = UKismetMathLibrary::ComposeRotators(FRotator(Look.Yaw, 0, 0), TraceMeshInitialRotation);
    else if (UseLegacyCameraFacing) Rotation = FRotator(0, Look.Yaw + 90, Look.Pitch + 90);
    else Rotation = UKismetMathLibrary::ComposeRotators(FRotator(0, 90, 90), Camera->GetCameraRotation());
    TraceMeshComponent->SetWorldRotation(Rotation);
}

void UFluidNinjaCppComponent::InjectAtUV(FVector2D UV, FVector2D Velocity, float Radius, float Density)
{
    FFluidNinjaCppInjection I;
    I.UV = UV;
    I.PreviousUV = UV - Velocity / FMath::Max(1, MaxSamplingFPS);
    I.Radius = FMath::Max(0.f, Radius); I.Density = FMath::Max(0.f, Density);
    PendingInjections.Add(I);
}

void UFluidNinjaCppComponent::InjectWaterUV(FVector2D UV, float RadiusUV, float FillDelta, FVector2D VelocityMetersPerSecond)
{
    if (UsesWaterSolver() && WaterSimulation && InitDone)
    {
        if (FillDelta > 0 && WaterPreset)
        {
            const float Width = FMath::Max(.1f, WaterPreset->DomainWidthMeters);
            const float Height = Width * FMath::Max(1,WaterPreset->GridHeight) / FMath::Max(1,WaterPreset->GridWidth);
            WaterSimulation->QueueSurfaceTrace(0,UV,UV,FVector2D(VelocityMetersPerSecond.X/Width,VelocityMetersPerSecond.Y/Height));
        }
        WaterSimulation->Inject(UV, RadiusUV, FillDelta, VelocityMetersPerSecond);
    }
}

UTextureRenderTarget2D* UFluidNinjaCppComponent::GetFlipSurfaceTexture() const { return WaterSimulation ? WaterSimulation->GetSurfaceBuffer() : nullptr; }

double UFluidNinjaCppComponent::GetWaterVolume() const { return WaterSimulation ? WaterSimulation->GetVolume() : 0.0; }

void UFluidNinjaCppComponent::InjectWorldPoint(FVector Point, FVector Velocity, float Radius, float Density)
{
    if (!TraceMeshComponent || !TraceMeshComponent->GetStaticMesh()) return;
    const FBox Bounds = TraceMeshComponent->GetStaticMesh()->GetBoundingBox();
    const FVector Size = Bounds.GetSize();
    if (Size.X <= UE_SMALL_NUMBER || Size.Y <= UE_SMALL_NUMBER) return;
    const FTransform T = TraceMeshComponent->GetComponentTransform();
    const FVector Local = T.InverseTransformPosition(Point);
    const FVector V = T.InverseTransformVector(Velocity);
    InjectAtUV(FVector2D((Local.X - Bounds.Min.X) / Size.X, (Local.Y - Bounds.Min.Y) / Size.Y),
        FVector2D(V.X / Size.X, V.Y / Size.Y), Radius / FMath::Max(1.0, Size.X * FMath::Abs(T.GetScale3D().X)), Density);
}

void UFluidNinjaCppComponent::InjectLineUV(FVector2D Start, FVector2D End, FVector2D Velocity, float Radius, float Density)
{
    InjectTrackedLineUV(Start, End, Radius, Density, 0);
}

void UFluidNinjaCppComponent::InjectTrackedWorldPoint(FVector Point, FVector WorldVelocity, double RadiusUV, float Density, int32 TrackId, bool StaticPrimitive, bool TraceOnlySurface)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_InjectTrackedWorldPoint);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, InjectTrackedWorldPointMs);
    CSV_CUSTOM_STAT(FluidNinjaOptimization, WorldPointCalls, 1, ECsvCustomStatOp::Accumulate);
    if (!TraceMeshComponent || !TraceMeshComponent->GetStaticMesh()) return;
    if (UsesViewportUV())
    {
        FSceneViewProjectionData Projection;
        if (!GetViewportProjection(Projection)) return;
        const FMatrix VP = Projection.ComputeViewProjectionMatrix();
        const FVector4 Clip = VP.TransformPosition(Point);
        if (Clip.W <= UE_SMALL_NUMBER || Clip.Z < 0 || Clip.Z > Clip.W) return;
        const FVector2D UV(.5 + .5*Clip.X/Clip.W, .5 - .5*Clip.Y/Clip.W);
        if (UV.X < 0 || UV.X > 1 || UV.Y < 0 || UV.Y > 1) return;
        const FVector4 Derivative = VP.TransformVector(WorldVelocity);
        const FVector2D Flow((Derivative.X - Clip.X/Clip.W * Derivative.W) / (2*Clip.W),
            -(Derivative.Y - Clip.Y/Clip.W * Derivative.W) / (2*Clip.W));
        FFluidNinjaCppInjection I;
        I.UV = I.PreviousUV = UV;
        I.ExplicitVelocity = FLinearColor(Flow.X, Flow.Y, 0, 1);
        I.bExplicitVelocity = true;
        I.Radius = RadiusUV;
        I.Density = Density;
        I.TrackId = TrackId;
        PendingInjections.Add(I);
        return;
    }
    FVector Start = FVector::ZeroVector;
    if (bProjectContactsAlongSurfaceNormal)
    {
        Start = Point + TraceMeshComponent->GetUpVector() * 1000.;
        TraceOnlySurface = true;
    }
    else if (UseCustomTraceSource)
    {
        Start = GetOwner()->GetActorTransform().TransformPosition(CustomTraceSourcePosition);
        if (CustomTraceSourcePosition.X == 0 || CustomTraceSourcePosition.Y == 0 || CustomTraceSourcePosition.Z == 0) Start += FVector(100);
    }
    else if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0)) Start = static_cast<AActor*>(Camera)->GetActorLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FluidNinjaOverlap), true);
    Query.bReturnFaceIndex = true;
    // The source excludes other Ninja containers, but not this container's trace mesh.
    // Custom subclasses may override LineTraceComponent and consume exclusions.
    const bool PlainSurfaceTrace = TraceOnlySurface && TraceMeshComponent->GetClass() == UStaticMeshComponent::StaticClass();
    FFluidNinjaTraceQueryScope::AddIgnoredContainers(this, PlainSurfaceTrace, Query);
    Query.AddIgnoredActors(NinjaLIVETraceExclude);
    FHitResult Hit;
    FVector2D UV = FVector2D::ZeroVector;
    const FVector End = bProjectContactsAlongSurfaceNormal
        ? Point - TraceMeshComponent->GetUpVector() * 1000.
        : Point + (Point - Start) * 1.5;
    const bool Valid = [&]()
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_CollisionQuery);
        CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, CollisionQueryMs);
        return TraceOnlySurface
            ? TraceMeshComponent->LineTraceComponent(Hit, Start, End, Query)
            : GetWorld()->LineTraceSingleByChannel(Hit, Start, End, CollisionChannel, Query);
    }();
    if (TraceOnlySurface && (!Valid || !UGameplayStatics::FindCollisionUV(Hit, 0, UV))) return;
    if (Valid) { UGameplayStatics::FindCollisionUV(Hit, 0, UV); HitValid = true; TimeSinceLastCollision = 0; }
    else if (!UsePAINTER_V2_ToTrackObjects) return;
    FFluidNinjaCppInjection I;
    I.UV = I.PreviousUV = UV;
    I.Radius = RadiusUV; I.Density = Density; I.TrackId = TrackId;
    const FTransform RotationOnly(TraceMeshComponent->GetComponentRotation());
    FVector Velocity = RotationOnly.InverseTransformVectorNoScale(WorldVelocity * double(0.0005f)).GetClampedToSize(-BrushVelocityClamp, BrushVelocityClamp);
    I.ExplicitVelocity = FLinearColor(Velocity); I.bExplicitVelocity = true;
    if (DampenIgnoresStaticMeshes)
        I.ExplicitVelocity += FLinearColor(StaticPrimitive ? 0.001f : 0.f, StaticPrimitive ? 0.001f : 0.f, StaticPrimitive ? 0.001f : 0.f, 1.f);
    PendingInjections.Add(I);
}

void UFluidNinjaCppComponent::InjectTrackedLineUV(FVector2D Start, FVector2D End, float Radius, float Density, int32 TrackId)
{
    // Seed the whole brush segment in the FLIP grid. The painter still supplies
    // its velocity impulse, including the user's direction on fast mouse drags.
    if (SimulationMode == EFluidNinjaSimulationMode::CanvasFLIP && TrackId <= 1)
        QueueTrailDensity(Start, End, Radius * GlobalBrushScale, Density);
    FFluidNinjaCppInjection I;
    I.UV = End; I.PreviousUV = Start; I.Radius = Radius; I.Density = Density;
    I.TrackId = TrackId;
    PendingInjections.Add(I);
}

void UFluidNinjaCppComponent::PaintInputs(float DeltaTime)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_PaintInputs);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, PaintInputsMs);
    if (UsePAINTER_V2_ToTrackObjects && !SingleTargetMode_LEGACY && NiagaraBasedPainter)
    {
        UpdatePainterV2();
        return;
    }
    UTextureRenderTarget2D* Painter = FindRenderTarget(TEXT("RT_Painter"));
    if (!Painter || !MI_CollisionPainterLine) return;
    UKismetRenderingLibrary::ClearRenderTarget2D(this, Painter, FLinearColor::Transparent);
    for (const auto& I : PendingInjections)
    {
        MI_CollisionPainterLine->SetVectorParameterValue(TEXT("Position"), FLinearColor(I.UV.X, I.UV.Y, 0, 0));
        MI_CollisionPainterLine->SetVectorParameterValue(TEXT("LastPosition"), FLinearColor(I.PreviousUV.X, I.PreviousUV.Y, 0, 0));
        const FVector2D BrushVelocity = (I.UV - I.PreviousUV) * 15.0;
        MI_CollisionPainterLine->SetVectorParameterValue(TEXT("Velocity"), I.bExplicitVelocity ? I.ExplicitVelocity : FLinearColor(BrushVelocity.X, BrushVelocity.Y, 0, 1));
        MI_CollisionPainterLine->SetScalarParameterValue(TEXT("InputFeedback"), FMath::Min(InputFeedback, InputFeedbackInterface));
        MI_CollisionPainterLine->SetScalarParameterValue(TEXT("BrushSize"), I.Radius * GlobalBrushScale);
        MI_CollisionPainterLine->SetScalarParameterValue(TEXT("BrushStrength"), I.Density);
        MI_CollisionPainterLine->SetScalarParameterValue(TEXT("BrushHardness"), FMath::Min(1.0, BrushHardness));
        MI_CollisionPainterLine->SetScalarParameterValue(TEXT("BrushPuncture"), BrushPuncture);
        MI_CollisionPainterLine->SetScalarParameterValue(TEXT("BrushNoise"), BrushNoise);
        MI_CompositeAndGradient->SetScalarParameterValue(TEXT("EraserSwitch"), EraserMode);
        Draw(MI_CollisionPainterLine, TEXT("RT_Painter"));
    }
    PendingInjections.Reset();
}
