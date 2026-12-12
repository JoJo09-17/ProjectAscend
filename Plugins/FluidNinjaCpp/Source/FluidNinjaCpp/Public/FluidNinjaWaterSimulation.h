#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FluidNinjaWaterGrid.h"
#include "FluidNinjaWaterSimulation.generated.h"
class UFluidNinjaWaterPreset;
class IWebBrowserWindow;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
struct FAscendWindMotorGPU;

// The browser retains the binding. Keep only a weak reference back to the surface.
UCLASS(Transient)
class UFluidNinjaSurfaceUpload : public UObject
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<UTextureRenderTarget2D> Target;
    UFUNCTION() void Upload(int32 X, int32 Y, int32 W, int32 H, const FString& Bytes);
};

UCLASS(Transient)
class FLUIDNINJACPP_API UFluidNinjaWaterSimulation : public UObject
{
    GENERATED_BODY()
public:
    bool Initialize(UFluidNinjaWaterPreset* Settings, UStaticMeshComponent* Mesh, bool bUseFlip = false);
    void Step(float DeltaTime);
    void QueueSurfaceTrace(int32 Id,FVector2D From,FVector2D To,FVector2D UVVelocity);
    UTextureRenderTarget2D* GetSurfaceBuffer();
    void BeginDestroy() override;
    void Reset();
    void Inject(FVector2D UV, float Radius, float Fill, FVector2D Velocity);
    void ApplyWindMotors(const TArray<FAscendWindMotorGPU>& Motors, UStaticMeshComponent* Canvas,
        float DeltaSeconds, float ForceScale);
    UTextureRenderTarget2D* GetBuffer() const { return Buffer; }
    UMaterialInstanceDynamic* GetMaterial() const { return Material; }
    double GetVolume() const { return Grid.TotalMass() * Grid.CellSize * Grid.CellSize; }
private:
    UPROPERTY(Transient) TObjectPtr<UFluidNinjaWaterPreset> Preset;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Buffer;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
    FFluidNinjaWaterGrid Grid;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> SurfaceBuffer;
    TSharedPtr<IWebBrowserWindow> SurfaceWindow;
    FString SurfaceInputs, QueuedFrames, LastSettings;
    bool bSurfaceActive = false;
    bool InitializeSurface(UStaticMeshComponent* Mesh);
    void AdvanceSurface(float DeltaTime);
    void ResetSurface();
    bool bFlip = false;
    double Accumulator = 0;
    void Upload();
};
