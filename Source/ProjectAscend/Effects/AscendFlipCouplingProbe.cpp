#include "Effects/AscendFlipCouplingProbe.h"
#include "FluidNinjaCppComponent.h"
#include "NiagaraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "FluidNinjaWaterPreset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "NiagaraGPUProfilerInterface.h"
#include "Engine/TextureRenderTarget2D.h"

AAscendFlipCouplingProbe::AAscendFlipCouplingProbe()
{
    PrimaryActorTick.bCanEverTick = true;
    Particles = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SourceParticles"));
    SetRootComponent(Particles);
    Particles->SetAutoActivate(false);
    Canvas = CreateDefaultSubobject<UFluidNinjaCppComponent>(TEXT("NinjaCanvas"));
    WaterSurface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterSurface"));
    WaterSurface->SetupAttachment(Particles);
    WaterSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WaterSurface->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
    WaterSurface->SetStaticMesh(Plane.Object);
    WaterSurface->SetRelativeScale3D(FVector(2.56,2.56,1));
    WaterSurface->SetVisibility(false);
    static ConstructorHelpers::FObjectFinder<UFluidNinjaWaterPreset> Mint(TEXT("/Game/ArtAsset/VFX/Fluids/Character/DA/DA_FLIP_Archer_Water_Mint"));
    Canvas->WaterPreset = Mint.Object;
    Canvas->SimulationMode = EFluidNinjaSimulationMode::CanvasFLIP;
    // External particles supply P2G, so tick the projection explicitly without starting the painter.
    Canvas->DisableComponent = true;
}
void AAscendFlipCouplingProbe::BeginPlay()
{
    Super::BeginPlay();
    Canvas->SetComponentTickEnabled(false);
    if (!TestSystem) { SetActorTickEnabled(false); return; }
    auto MakeTarget = [this](int Width,int Height)
    {
        auto* RT = NewObject<UTextureRenderTarget2D>(this);
        RT->bCanCreateUAV = true;
        RT->ClearColor = FLinearColor::Transparent;
        RT->InitCustomFormat(Width,Height,PF_A32B32G32R32F,true);
        RT->UpdateResourceImmediate(true);
        return RT;
    };
    SourceGrid = MakeTarget(64,64);
    FeedbackGrid = MakeTarget(64,64);
    SurfaceField = MakeTarget(64,64);
    Canvas->RenderTargetsMap.Add(TEXT("RT_Composite"),SurfaceField);
    if (Canvas->WaterPreset && Canvas->WaterPreset->CanvasMaterial)
    {
        auto* Material = WaterSurface->CreateDynamicMaterialInstance(0,Canvas->WaterPreset->CanvasMaterial);
        Material->SetTextureParameterValue(TEXT("DensityBuffer"),SurfaceField);
        WaterSurface->SetVisibility(true);
    }
    Particles->SetRenderingEnabled(false);
    ParticleSamples = MakeTarget(2048,2);
    Particles->SetAsset(TestSystem);
    Particles->SetVariableTextureRenderTarget(TEXT("User.CanvasTexture"),FeedbackGrid);
    Particles->SetVariableTextureRenderTarget(TEXT("User.SourceTexture"),SourceGrid);
    Particles->SetVariableTextureRenderTarget(TEXT("User.SampleTexture"),ParticleSamples);
    Particles->SetVariableFloat(TEXT("User.Feedback"),bVelocityFeedback ? 1.f : 0.f);
    Particles->SetVariablePosition(TEXT("User.ProbeOrigin"),GetActorLocation());
    StartTrial();
}
void AAscendFlipCouplingProbe::StartTrial()
{
    Elapsed = 0.f;
    Particles->SetVariableFloat(TEXT("User.ProbeRate"),960.f);
    Particles->Activate(true);
}
void AAscendFlipCouplingProbe::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Canvas->StepExternalParticleGrid(DeltaSeconds,SourceGrid,FeedbackGrid,SurfaceField);
    float Previous = Elapsed;
    Elapsed += DeltaSeconds;
    if (Previous < 0.833333f && Elapsed >= 0.833333f)
        Particles->SetVariableFloat(TEXT("User.ProbeRate"),0.f);
    if (Elapsed >= 3.f) StartTrial();
}

void AAscendFlipCouplingProbe::SetCaptureTimings(bool bCapture)
{
#if WITH_NIAGARA_GPU_PROFILER
    Listener.Reset();
    if (bCapture)
    {
        StageMicroseconds.Reset();
        ProfiledFrames = 0;
        Listener = MakeShared<FNiagaraGpuProfilerListener>();
        Listener->SetHandler([this](const FNiagaraGpuFrameResultsPtr& Frame)
        {
            bool bHadDispatch = false;
            for (const auto& Dispatch : Frame->DispatchResults)
            {
                if (Dispatch.OwnerComponent.Get() == Particles)
                {
                    StageMicroseconds.FindOrAdd(Dispatch.StageName) += Dispatch.DurationMicroseconds;
                    bHadDispatch = true;
                }
            }
            if (bHadDispatch) ++ProfiledFrames;
        });
        Listener->SetEnabled(true);
    }
#endif
}

void AAscendFlipCouplingProbe::EndPlay(const EEndPlayReason::Type Reason)
{
    SetCaptureTimings(false);
    Super::EndPlay(Reason);
}
