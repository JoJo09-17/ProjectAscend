#pragma once
#include "CoreMinimal.h"
#include "FluidNinjaFlipAppearance.generated.h"

UENUM(BlueprintType)
enum class EFluidNinjaFlipLook : uint8 { Realistic, Azure, Mint };

USTRUCT(BlueprintType)
struct FFluidNinjaFlipControls
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="1", ClampMax="20")) int32 Rate = 17;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0.25", ClampMax="4")) float Radius = 0.25;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="1", ClampMax="10")) float Life = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="64")) float Gravity = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="8")) float Damping = 2.76;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="1")) float Flip = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="1", ClampMax="48")) int32 Iterations = 4;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="1")) float EnvRim = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="2")) float Sheen = 0.7;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0.5", ClampMax="2.5")) float Rim = 1.6;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="8")) float AzureLineWidth = 2.5;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="100")) float AzureLine = 80;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="100")) float Transparency = 13;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="8")) float Emission = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="100")) float AzureBloom = 75;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="1", ClampMax="24")) float AzureBloomRadius = 24;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="100")) float MintTransparency = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="8")) float MintEmission = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="0", ClampMax="100")) float MintBloom = 42;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FLIP", meta=(ClampMin="1", ClampMax="20")) float MintBloomRadius = 5;
};
