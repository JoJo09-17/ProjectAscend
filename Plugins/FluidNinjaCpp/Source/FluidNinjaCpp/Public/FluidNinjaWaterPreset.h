#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FluidNinjaFlipAppearance.h"
#include "FluidNinjaWaterPreset.generated.h"

// UV y grows downwards. This is a side-view volume-fraction grid, not a height field.
UCLASS(BlueprintType)
class FLUIDNINJACPP_API UFluidNinjaWaterPreset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP|Canvas") TObjectPtr<class UMaterialInterface> CanvasMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP|Canvas") TObjectPtr<class UFluidNinjaPresetAsset> CanvasPreset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP|Surface") EFluidNinjaFlipLook FlipLook = EFluidNinjaFlipLook::Mint;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP|Surface") bool bFlipHeldFrames = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP|Surface") FFluidNinjaFlipControls FlipSurface;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP|Surface") TMap<FString,FColor> AzureColors = { {TEXT("shadow"), FColor(0,157,255)}, {TEXT("body"), FColor(83,204,255)}, {TEXT("rim"), FColor(177,237,255)}, {TEXT("highlight"), FColor(255,255,255)}, {TEXT("core"), FColor(255,255,255)}, {TEXT("glow"), FColor(59,171,255)}, {TEXT("speed"), FColor(255,255,255)} };
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP|Surface") TMap<FString,FColor> MintColors = { {TEXT("shadow"), FColor(4,163,169)}, {TEXT("body"), FColor(65,232,236)}, {TEXT("rim"), FColor(190,255,250)}, {TEXT("highlight"), FColor(251,255,254)}, {TEXT("glow"), FColor(141,251,238)} };
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="1")) float FlipBlend = 0.96f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0.05", Units="s")) float FlipParticleLifetime = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grid", meta=(ClampMin="16", ClampMax="256")) int32 GridWidth = 96;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grid", meta=(ClampMin="16", ClampMax="256")) int32 GridHeight = 96;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grid", meta=(ClampMin="0.1")) float DomainWidthMeters = 2;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Solver", meta=(ClampMin="0", ClampMax="50")) float Gravity = 9.81f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Solver", meta=(ClampMin="1", ClampMax="100")) int32 PressureIterations = 40;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Solver", meta=(ClampMin="0", ClampMax="10")) float VelocityDamping = 0.15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Solver", meta=(ClampMin="0.001", ClampMax="0.016667")) float FixedTimeStep = 0.00833333f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Solver", meta=(ClampMin="1", ClampMax="16")) int32 MaxSubsteps = 8;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Initial State", meta=(ToolTip="MinU, MinV, MaxU, MaxV. V points down. Applied on reset only.")) FVector4 InitialWaterRect = FVector4(0.06, 0.18, 0.38, 0.94);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Initial State", meta=(ToolTip="Static solid rectangles in UV space (MinU, MinV, MaxU, MaxV). Reinitialize to change geometry.")) TArray<FVector4> SolidRects;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rendering") FLinearColor WaterColor = FLinearColor(0.025f, 0.3f, 0.65f, 1);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rendering", meta=(ClampMin="0", ClampMax="1")) float Opacity = 0.85f;
};
