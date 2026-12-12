#pragma once
#include "CoreMinimal.h"
#include "FluidNinjaScalarOverride.generated.h"

UENUM(BlueprintType)
enum class EFluidNinjaScalarMode : uint8 { Override, Multiply, Add };

USTRUCT(BlueprintType)
struct FLUIDNINJACPP_API FFluidNinjaScalarOverride
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ninja") FName Parameter;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ninja") EFluidNinjaScalarMode Mode = EFluidNinjaScalarMode::Multiply;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ninja") double Value = 1.;
};
