#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FluidNinjaWaterPreset.generated.h"

// UV y grows downwards. This is a side-view volume-fraction grid, not a height field.
UCLASS(BlueprintType)
class FLUIDNINJACPP_API UFluidNinjaWaterPreset : public UDataAsset
{
    GENERATED_BODY()
public:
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
