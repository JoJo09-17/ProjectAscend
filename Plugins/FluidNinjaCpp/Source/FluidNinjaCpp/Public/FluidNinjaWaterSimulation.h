#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FluidNinjaWaterGrid.h"
#include "FluidNinjaWaterSimulation.generated.h"
class UFluidNinjaWaterPreset;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS(Transient)
class FLUIDNINJACPP_API UFluidNinjaWaterSimulation : public UObject
{
    GENERATED_BODY()
public:
    bool Initialize(UFluidNinjaWaterPreset* Settings, UStaticMeshComponent* Mesh);
    void Step(float DeltaTime);
    void Reset();
    void Inject(FVector2D UV, float Radius, float Fill, FVector2D Velocity);
    UTextureRenderTarget2D* GetBuffer() const { return Buffer; }
    UMaterialInstanceDynamic* GetMaterial() const { return Material; }
    double GetVolume() const { return Grid.TotalMass() * Grid.CellSize * Grid.CellSize; }
private:
    UPROPERTY(Transient) TObjectPtr<UFluidNinjaWaterPreset> Preset;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Buffer;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
    FFluidNinjaWaterGrid Grid;
    double Accumulator = 0;
    void Upload();
};
