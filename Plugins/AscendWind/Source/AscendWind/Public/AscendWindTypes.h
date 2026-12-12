#pragma once

#include "CoreMinimal.h"
#include "AscendWindTypes.generated.h"

UENUM(BlueprintType)
enum class EAscendWindPlayback : uint8
{
    Once UMETA(DisplayName="Once"),
    Loop UMETA(DisplayName="Loop")
};

UENUM(BlueprintType)
enum class EAscendWindMotorType : uint8
{
    Directional,
    Omni,
    Vortex,
    Blocker,
    Wave UMETA(DisplayName="Wave (Grass Gust)")
};

UENUM(BlueprintType)
enum class EAscendWindMotorShape : uint8
{
    Sphere,
    Box
};

/** Explicit 16-byte lanes shared byte-for-byte with WindField.usf. W values are always assigned. */
struct alignas(16) FAscendWindMotorGPU
{
    FVector4f PositionRadius = FVector4f(0, 0, 0, 0);
    FVector4f DirectionStrength = FVector4f(0, 0, 0, 0);
    FVector4f BoxExtentType = FVector4f(0, 0, 0, 0);
    FVector4f AxisX = FVector4f(0, 0, 0, 0);
    FVector4f AxisY = FVector4f(0, 0, 0, 0);
    FVector4f AxisZ = FVector4f(0, 0, 0, 0);
    FVector4f ShapeAndFalloff = FVector4f(0, 0, 0, 0);
};
static_assert(sizeof(FAscendWindMotorGPU) == 112, "WindField.usf motor layout changed");
static_assert(alignof(FAscendWindMotorGPU) == 16, "Wind motor alignment changed");
static_assert(offsetof(FAscendWindMotorGPU, ShapeAndFalloff) == 96, "Wind motor offsets changed");
