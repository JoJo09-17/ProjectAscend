#if WITH_EDITOR
// Opt-in benchmark harness. No changes to the simulation or shared engine.
#include "FluidNinjaCppActor.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaTraceQuery.h"
#include "Engine/StaticMesh.h"
#include "FluidNinjaComparisonRig.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "ShaderCompiler.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "UObject/UnrealType.h"
#include "UnrealClient.h"

CSV_DEFINE_CATEGORY(FluidNinjaPerf, true);
namespace {
FDelegateHandle InitHandle, PreHandle, PostHandle;
TWeakObjectPtr<UWorld> PerfWorld;
TWeakObjectPtr<UObject> SimComponent;
int32 Frame = 0, TotalFrames = 0, Warmup = 300, Samples = 600, Solver = 2;
double PreTime = 0;
int32 QueryMode = 1, ExtraPoints = 0, FillerActors = 0, SurfaceOnly = 0;
FString Output, MaterialMode;

UObject* Obj(UObject* O, const TCHAR* N) {
    auto* P = FindFProperty<FObjectPropertyBase>(O->GetClass(), N);
    return P ? P->GetObjectPropertyValue_InContainer(O) : nullptr;
}
void Set(UObject* O, const TCHAR* N, const TCHAR* V) {
    if (auto* P = FindFProperty<FProperty>(O->GetClass(), N)) P->ImportText_Direct(V, P->ContainerPtrToValuePtr<void>(O), O, PPF_None);
}
void Snapshot(const TCHAR* Name) {
    FString Text = FString::Printf(TEXT("TotalWorldFrames=%d\nQueryMode=%d\nExtraPoints=%d\nFillerActors=%d\nSurfaceOnly=%d\n"), TotalFrames, QueryMode, ExtraPoints, FillerActors, SurfaceOnly);
    if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
        Text += TEXT("Viewport=") + GEngine->GameViewport->Viewport->GetSizeXY().ToString() + LINE_TERMINATOR;
    if (UObject* C = SimComponent.Get()) {
        if (auto* Component = Cast<UActorComponent>(C)) Text += TEXT("ActorLocation=") + Component->GetOwner()->GetActorLocation().ToString() + LINE_TERMINATOR;
        for (const TCHAR* N : {TEXT("DefaultPreset"), TEXT("ResolutionX"), TEXT("ResolutionY"), TEXT("UsePressureSolver1_(DefaultIs2)"), TEXT("UsePressureSolver1__DefaultIs2_"), TEXT("PressureSolver1_MaxIterations"), TEXT("PressureSolver2_MaxIterations"), TEXT("PressureSolver2_KernelReduction"), TEXT("SimplePainterMode"), TEXT("OutputMaterialSelected"), TEXT("OutputMaterials"), TEXT("MI_Output"), TEXT("InitDone"), TEXT("RenderTargetsMap"), TEXT("TraceMeshInvisible"), TEXT("Make1stOutputAvailableFor2ndOutput"), TEXT("Make1stOutputAvailableForNiagara"), TEXT("Apply1stOutMatToActorsWithTag"), TEXT("Apply2ndOutMatToActorsWithTag"), TEXT("MaxSamplingFPS"), TEXT("SamplingFPS"), TEXT("PositionArray"), TEXT("LastPositionArray"), TEXT("VelocityArray"), TEXT("BrushSizeArray")})
            if (auto* P = FindFProperty<FProperty>(C->GetClass(), N)) {
                FString V; P->ExportText_InContainer(0, V, C, C, C, PPF_None); Text += FString(N) + TEXT("=") + V + LINE_TERMINATOR;
            }
    }
    FFileHelper::SaveStringToFile(Text, *(Output / Name));
}
void Init(const FActorsInitializedParams& P) {
    UWorld* W = P.World;
    if (!W || !W->IsGameWorld() || !W->GetMapName().Contains(TEXT("Perf_NinjaLive"))) return;
    PerfWorld = W;
    FParse::Value(FCommandLine::Get(), TEXT("NinjaPerfDir="), Output);
    FParse::Value(FCommandLine::Get(), TEXT("NinjaPerfMaterial="), MaterialMode);
    FParse::Value(FCommandLine::Get(), TEXT("NinjaPerfSolver="), Solver);
    FParse::Value(FCommandLine::Get(), TEXT("NinjaPerfWarmup="), Warmup);
    FParse::Value(FCommandLine::Get(), TEXT("NinjaPerfSamples="), Samples);
    FParse::Value(FCommandLine::Get(), TEXT("NinjaQueryMode="), QueryMode);
    FParse::Value(FCommandLine::Get(), TEXT("NinjaExtraPoints="), ExtraPoints);
    FParse::Value(FCommandLine::Get(), TEXT("NinjaFillerActors="), FillerActors);
    FParse::Value(FCommandLine::Get(), TEXT("NinjaSurfaceOnly="), SurfaceOnly);
    if (auto* V = IConsoleManager::Get().FindConsoleVariable(TEXT("FluidNinja.OptimizeTraceQueries"))) V->Set(QueryMode, ECVF_SetByCode);
    check(!Output.IsEmpty() && Warmup > 0 && Samples > 0);
    IFileManager::Get().MakeDirectory(*Output, true);
    // Fixed simulation step, not a framerate cap. CSV FrameTime is wall-clock time.
    FApp::SetUseFixedTimeStep(true); FApp::SetFixedDeltaTime(1.0 / 60.0);
    GEngine->bSmoothFrameRate = false;
    for (const TCHAR* N : {TEXT("r.VSync"), TEXT("t.MaxFPS"), TEXT("r.DynamicRes.OperationMode")})
        if (auto* V = IConsoleManager::Get().FindConsoleVariable(N)) V->Set(0, ECVF_SetByCode);
    if (auto* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))) V->Set(100, ECVF_SetByCode);
    int32 Count = 0;
    for (TActorIterator<AActor> It(W); It; ++It) {
        UObject* C = Obj(*It, TEXT("NinjaLiveComponent"));
        if (!C) continue;
        ++Count; SimComponent = C;
        Set(C, TEXT("UsePressureSolver1_(DefaultIs2)"), Solver == 1 ? TEXT("True") : TEXT("False"));
        Set(C, TEXT("UsePressureSolver1__DefaultIs2_"), Solver == 1 ? TEXT("True") : TEXT("False"));
        if (MaterialMode != TEXT("Authored")) {
            const TCHAR* Asset = MaterialMode == TEXT("Density")
                ? TEXT("/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_DensityBuffer_Translucent_EdgeMask.MI_DensityBuffer_Translucent_EdgeMask")
                : TEXT("/Game/FluidNinjaLive/OutputMaterials/Instance_Examples2/MI_DensityBuffer_FlowMap_Test4.MI_DensityBuffer_FlowMap_Test4");
            UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Asset); check(Material);
            auto* AP = FindFProperty<FArrayProperty>(C->GetClass(), TEXT("OutputMaterials")); check(AP);
            auto* IP = CastFieldChecked<FObjectPropertyBase>(AP->Inner);
            FScriptArrayHelper A(AP, AP->ContainerPtrToValuePtr<void>(C));
            if (!A.Num()) A.AddValue(); IP->SetObjectPropertyValue(A.GetRawPtr(0), Material);
            Set(C, TEXT("OutputMaterialSelected"), TEXT("0"));
            // Hold ancillary topology fixed; only replace the first output material.
        }
    }
    checkf(Count == 1, TEXT("Benchmark must contain exactly one simulation, got %d"), Count);
    for (int32 I = 0; I < FillerActors; ++I) {
        AActor* Filler = W->SpawnActor<AActor>();
        Filler->SetActorTickEnabled(false);
        // A handful of non-ticking fluid owners exercise real exclusion lists.
        if (I < 16) NewObject<UFluidNinjaCppComponent>(Filler)->DisableComponent = true;
    }
    UE_LOG(LogTemp, Display, TEXT("NINJA PERF initialized map=%s solver=%d material=%s warmup=%d samples=%d"), *W->GetMapName(), Solver, *MaterialMode, Warmup, Samples);
}
void Pre(UWorld* W, ELevelTick, float) {
    if (PerfWorld.Get() != W) return;
    PreTime = FPlatformTime::Seconds();
    UFluidNinjaCppComponent* C = Cast<UFluidNinjaCppComponent>(SimComponent.Get());
    if (!C || !C->InitDone || ExtraPoints <= 0 || !C->TraceMeshComponent) return;
    FFluidNinjaTraceQueryScope Sample(C);
    const FTransform T = C->TraceMeshComponent->GetComponentTransform();
    C->UseCustomTraceSource = true;
    C->CustomTraceSourcePosition = C->GetOwner()->GetActorTransform().InverseTransformPosition(T.TransformPosition(FVector(1,1,500)));
    const FBox Bounds = C->TraceMeshComponent->GetStaticMesh()->GetBoundingBox();
    for (int32 I = 0; I < ExtraPoints; ++I) {
        const double Phase = Frame / 60.0 + I * 0.19;
        const FVector Local(Bounds.GetCenter().X + Bounds.GetExtent().X * .6 * FMath::Sin(Phase),
                            Bounds.GetCenter().Y + Bounds.GetExtent().Y * .6 * FMath::Cos(Phase), Bounds.GetCenter().Z);
        C->InjectTrackedWorldPoint(T.TransformPosition(Local), FVector(15,5,0), .015, C->BrushStrength, 10000 + I, false, SurfaceOnly != 0);
    }
}
void Post(UWorld* W, ELevelTick, float) {
    if (PerfWorld.Get() != W) return;
    CSV_CUSTOM_STAT(FluidNinjaPerf, WorldActorTickMs, (FPlatformTime::Seconds() - PreTime) * 1000.0, ECsvCustomStatOp::Set);
    ++Frame;
    ++TotalFrames;
    if (Frame == Warmup) {
        // Never shift the brush/solver phase to wait for shaders. A contaminated
        // warmup is a failed capture and must be rerun after compilation finishes.
        if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
        {
            UE_LOG(LogTemp, Error, TEXT("NINJA PERF: shaders still compiling at fixed warmup boundary; rejecting capture"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        Snapshot(TEXT("effective-config.txt"));
        TRACE_BOOKMARK(TEXT("NinjaPerf.MeasureStart"));
        TRACE_BEGIN_REGION(TEXT("NinjaPerf.Steady"));
        FCsvProfiler::Get()->BeginCapture(Samples, Output, TEXT("frames.csv"));
    }
    if (Frame == Warmup + Samples + 2) {
        TRACE_BOOKMARK(TEXT("NinjaPerf.MeasureEnd"));
        TRACE_END_REGION(TEXT("NinjaPerf.Steady"));
        Snapshot(TEXT("end-config.txt"));
        // Readback only after the CSV interval, never inside measured frames.
        if (UObject* C = SimComponent.Get())
            if (auto* P = FindFProperty<FMapProperty>(C->GetClass(), TEXT("RenderTargetsMap"))) {
                FScriptMapHelper M(P, P->ContainerPtrToValuePtr<void>(C));
                auto* Key = CastFieldChecked<FStrProperty>(P->KeyProp);
                auto* Value = CastFieldChecked<FObjectPropertyBase>(P->ValueProp);
                for (int32 I = 0; I < M.GetMaxIndex(); ++I) if (M.IsValidIndex(I)) {
                    const FString Name = Key->GetPropertyValue(M.GetKeyPtr(I));
                    if (Name != TEXT("RT_Composite") && Name != TEXT("RT_Painter")) continue;
                    auto* RT = Cast<UTextureRenderTarget2D>(Value->GetObjectPropertyValue(M.GetValuePtr(I)));
                    if (!RT) continue;
                    TArray<FFloat16Color> Pixels;
                    if (RT->GameThread_GetRenderTargetResource()->ReadFloat16Pixels(Pixels)) {
                        TArray<uint8> Bytes;
                        Bytes.Append(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FFloat16Color));
                        FFileHelper::SaveArrayToFile(Bytes, *(Output / (Name + TEXT(".rgba16f"))));
                    }
                }
            }
        FScreenshotRequest::RequestScreenshot(Output / TEXT("end.png"), false, false);
    }
    if (Frame > Warmup + Samples + 20 && !FCsvProfiler::Get()->IsCapturing() && !FCsvProfiler::Get()->IsWritingFile()) {
        FFileHelper::SaveStringToFile(TEXT("Completed; steady-state CSV excludes warmup and screenshot."), *(Output / TEXT("complete.txt")));
        FPlatformMisc::RequestExit(false);
    }
}
}
void StartFluidNinjaPerformance() {
    if (!FParse::Param(FCommandLine::Get(), TEXT("NinjaPerf"))) return;
    InitHandle = FWorldDelegates::OnWorldInitializedActors.AddStatic(&Init);
    PreHandle = FWorldDelegates::OnWorldPreActorTick.AddStatic(&Pre);
    PostHandle = FWorldDelegates::OnWorldPostActorTick.AddStatic(&Post);
}
void StopFluidNinjaPerformance() {
    FWorldDelegates::OnWorldInitializedActors.Remove(InitHandle);
    FWorldDelegates::OnWorldPreActorTick.Remove(PreHandle);
    FWorldDelegates::OnWorldPostActorTick.Remove(PostHandle);
}


#endif
