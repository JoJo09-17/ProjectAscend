#include "Environment/AscendBakedVolumeSmoke.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

AAscendBakedVolumeSmoke::AAscendBakedVolumeSmoke()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    DepthSlicer = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DepthSlicer"));
    DepthSlicer->SetupAttachment(RootComponent);
    DepthSlicer->SetCastShadow(false);
    DepthSlicer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AAscendBakedVolumeSmoke::BeginPlay()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Smoke11_BeginPlay);
    Super::BeginPlay();
    if (!FlipbookMaterial || !VolumeMaterial || !DepthSlicer->GetStaticMesh())
    {
        SetActorTickEnabled(false);
        return;
    }

    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Smoke11_CreateRT);
        FrameTexture = UKismetRenderingLibrary::CreateRenderTarget2D(this, FrameResolution, FrameResolution, RTF_RGBA16f);
    }
    if (!FrameTexture)
    {
        SetActorTickEnabled(false);
        return;
    }
    FrameTexture->AddressX = TA_Clamp;
    FrameTexture->AddressY = TA_Clamp;
    TRACE_CPUPROFILER_EVENT_SCOPE(Smoke11_InitializeMaterial);
    VolumeInstance = DepthSlicer->CreateDynamicMaterialInstance(0, VolumeMaterial);
    VolumeInstance->SetTextureParameterValue(TEXT("VelocityDensityMap"), FrameTexture);
    VolumeInstance->SetVectorParameterValue(TEXT("PositionOffset"), FLinearColor::Black);
    UpdateLight();
}

void AAscendBakedVolumeSmoke::UpdateLight()
{
    if (IsValid(TrackedLight))
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Smoke11_UpdateLight);
        const FVector LocalPosition = GetActorTransform().InverseTransformPosition(TrackedLight->GetActorLocation());
        VolumeInstance->SetVectorParameterValue(TEXT("LightPosition"), FLinearColor(LocalPosition));
    }
}

void AAscendBakedVolumeSmoke::Tick(float DeltaSeconds)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Smoke11_Tick);
    Super::Tick(DeltaSeconds);
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Smoke11_DrawFlipbookToRT);
        UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, FrameTexture, FlipbookMaterial);
    }
    UpdateLight();
}

#if !UE_BUILD_SHIPPING
// Remove only the benchmark instance, leaving the camera and renderer running for the tail capture.
static FAutoConsoleCommandWithWorld StopSmoke11Benchmark(
    TEXT("Ascend.StopSmoke11Benchmark"), TEXT("Destroy the volume smoke actor in its standalone benchmark map."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        if (!World || !World->IsGameWorld() ||
            !World->GetOutermost()->GetName().StartsWith(TEXT("/Game/Maps/Benchmarks/VolumeSmoke11_")))
        {
            return;
        }
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            if (It->IsA<AAscendBakedVolumeSmoke>() || It->GetClass()->GetName() == TEXT("BP_VolumeSmokeContainer_C"))
            {
                TRACE_CPUPROFILER_EVENT_SCOPE(Smoke11_DestroyActor);
                It->Destroy();
                break;
            }
        }
    }));
#endif
