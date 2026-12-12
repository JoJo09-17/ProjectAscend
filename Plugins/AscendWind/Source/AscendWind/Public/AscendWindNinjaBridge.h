#pragma once

#include "CoreMinimal.h"
#include "AscendWindTypes.h"

class UWorld;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

/** Collect the active motors touching a particular Ninja canvas. Blockers follow forces. */
ASCENDWIND_API void GatherAscendWindMotorsForCanvas(
    UWorld* World, const FBox& CanvasBounds, float DeltaSeconds, TArray<FAscendWindMotorGPU>& OutMotors);

/** Same shape and falloff calculation as WindField.usf. */
ASCENDWIND_API float GetAscendWindMotorWeight(const FAscendWindMotorGPU& Motor, const FVector& WorldPosition);
ASCENDWIND_API FVector GetAscendWindMotorAcceleration(const FAscendWindMotorGPU& Motor, const FVector& WorldPosition);

struct FAscendWindCanvasAxes
{
    FVector Origin, U, V;
};

/** Compose signed XY wind with Ninja's painter, preserving density. Without copy-back, only Scratch receives it. */
ASCENDWIND_API bool ApplyAscendWindMotorsToNinjaPainter(
    UStaticMeshComponent* Canvas, UTextureRenderTarget2D* Painter, UTextureRenderTarget2D* Scratch,
    const TArray<FAscendWindMotorGPU>& Motors, float DeltaSeconds, float VelocityScale, bool bCopyBack = true, const FAscendWindCanvasAxes* ViewportAxes = nullptr);
