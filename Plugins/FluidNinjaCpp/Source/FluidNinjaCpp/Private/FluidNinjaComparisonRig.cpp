#include "FluidNinjaComparisonRig.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "HAL/FileManager.h"
#include "Engine/Engine.h"
#include "InputCoreTypes.h"

AFluidNinjaComparisonRig::AFluidNinjaComparisonRig()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void AFluidNinjaComparisonRig::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (ControlsCamera && ComparisonCamera)
        if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
        {
            bool Changed = !CameraSelected;
            if (!CameraSelected) FParse::Value(FCommandLine::Get(), TEXT("FluidNinjaComparisonCase="), CameraIndex);
            if (!GalleryCameras.IsEmpty())
            {
                if (FParse::Param(FCommandLine::Get(), TEXT("FluidNinjaComparisonGalleryPreview")))
                {
                    const int32 PreviewIndex = FMath::Clamp(FMath::FloorToInt(FMath::Max(0.0, Elapsed - 1.0) / 3.0), 0, GalleryCameras.Num() - 1);
                    Changed |= CameraIndex != PreviewIndex;
                    CameraIndex = PreviewIndex;
                }
                if (PC->WasInputKeyJustPressed(EKeys::Right) || PC->WasInputKeyJustPressed(EKeys::PageDown)) { ++CameraIndex; Changed = true; }
                if (PC->WasInputKeyJustPressed(EKeys::Left) || PC->WasInputKeyJustPressed(EKeys::PageUp)) { --CameraIndex; Changed = true; }
                CameraIndex = (CameraIndex % GalleryCameras.Num() + GalleryCameras.Num()) % GalleryCameras.Num();
                if (Changed) PC->SetViewTargetWithBlend(GalleryCameras[CameraIndex], CameraSelected ? 0.2f : 0.0f);
                if (GEngine && GalleryNames.IsValidIndex(CameraIndex))
                    GEngine->AddOnScreenDebugMessage(7611, 0.2f, FColor::White,
                        FString::Printf(TEXT("%02d / %02d  %s    |    LEFT: Original BP    RIGHT: C++ BP    |    Arrow Left / Right: change example"), CameraIndex + 1, GalleryCameras.Num(), *GalleryNames[CameraIndex]));
            }
            else if (Changed) PC->SetViewTarget(ComparisonCamera);
            CameraSelected = true;
        }
    Elapsed += DeltaSeconds;
    const bool GalleryPreview = FParse::Param(FCommandLine::Get(), TEXT("FluidNinjaComparisonGalleryPreview"));
    if (ControlsCamera && (GalleryPreview || FParse::Param(FCommandLine::Get(), TEXT("FluidNinjaComparisonPreview"))))
    {
        const double CaptureTime = GalleryPreview ? 3.0 + CameraIndex * 3.0 : 3.0;
        if (Elapsed >= CaptureTime && Elapsed - DeltaSeconds < CaptureTime)
        {
            IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("FluidNinjaCompare")), true);
            const FString Filename = GalleryCameras.IsEmpty() ? TEXT("SideBySide.png") : FString::Printf(TEXT("Gallery-%02d.png"), CameraIndex + 1);
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("FluidNinjaCompare") / Filename, false, false);
        }
        if (Elapsed >= (GalleryPreview ? GalleryCameras.Num() * 3.0 + 1.0 : 4.0)) FPlatformMisc::RequestExit(false);
    }
    const FVector Offset(StrokeExtent.X * FMath::Sin(Elapsed * 1.7), StrokeExtent.Y * FMath::Sin(Elapsed * 0.85), StrokeExtent.Z);
    const FVector Velocity(StrokeExtent.X * 1.7 * FMath::Cos(Elapsed * 1.7), StrokeExtent.Y * 0.85 * FMath::Cos(Elapsed * 0.85), 0.0);
    const TPair<AActor*, AStaticMeshActor*> Pairs[] = {{ReferenceSim, ReferenceBrush}, {NativeSim, NativeBrush}};
    for (const auto& Pair : Pairs)
        if (IsValid(Pair.Key) && IsValid(Pair.Value))
        {
            Pair.Value->SetActorLocation(Pair.Key->GetActorLocation() + Offset, false, nullptr, ETeleportType::TeleportPhysics);
            Pair.Value->GetStaticMeshComponent()->SetPhysicsLinearVelocity(Velocity);
        }
}
