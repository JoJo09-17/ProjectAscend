#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FluidNinjaComparisonRig.generated.h"
class AStaticMeshActor;
class ACameraActor;

/** Presentation-only synchronized brushes. Neither simulation uses injected arrays. */
UCLASS()
class FLUIDNINJACPP_API AFluidNinjaComparisonRig : public AActor
{
    GENERATED_BODY()
public:
    AFluidNinjaComparisonRig();
    UPROPERTY(EditAnywhere, Category="Comparison") AActor* ReferenceSim;
    UPROPERTY(EditAnywhere, Category="Comparison") AActor* NativeSim;
    UPROPERTY(EditAnywhere, Category="Comparison") AStaticMeshActor* ReferenceBrush;
    UPROPERTY(EditAnywhere, Category="Comparison") AStaticMeshActor* NativeBrush;
    UPROPERTY(EditAnywhere, Category="Comparison") ACameraActor* ComparisonCamera;
    UPROPERTY(EditAnywhere, Category="Comparison") bool ControlsCamera = true;
    UPROPERTY(EditAnywhere, Category="Comparison") FVector StrokeExtent = FVector(170, 130, 15);
    UPROPERTY(EditAnywhere, Category="Comparison") TArray<ACameraActor*> GalleryCameras;
    UPROPERTY(EditAnywhere, Category="Comparison") TArray<FString> GalleryNames;
    virtual void Tick(float DeltaSeconds) override;
private:
    double Elapsed = 0;
    bool CameraSelected = false;
    int32 CameraIndex = 0;
};
