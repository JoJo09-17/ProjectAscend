#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendBakedVolumeSmoke.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTextureRenderTarget2D;
class UStaticMeshComponent;

// Native implementation of the fixed-orientation VolumeSmokeContainer11 configuration.
UCLASS()
class PROJECTASCEND_API AAscendBakedVolumeSmoke : public AActor
{
    GENERATED_BODY()

public:
    AAscendBakedVolumeSmoke();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(VisibleAnywhere, Category="Volume Smoke")
    TObjectPtr<UStaticMeshComponent> DepthSlicer;

    UPROPERTY(EditAnywhere, Category="Volume Smoke")
    TObjectPtr<UMaterialInterface> FlipbookMaterial;

    UPROPERTY(EditAnywhere, Category="Volume Smoke")
    TObjectPtr<UMaterialInterface> VolumeMaterial;

    UPROPERTY(EditInstanceOnly, Category="Volume Smoke")
    TObjectPtr<AActor> TrackedLight;

    UPROPERTY(EditAnywhere, Category="Volume Smoke", meta=(ClampMin="1", ClampMax="8192"))
    int32 FrameResolution = 512;

private:
    void UpdateLight();

    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> FrameTexture;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> VolumeInstance;
};
