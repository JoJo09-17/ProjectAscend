#pragma once

#include "CoreMinimal.h"
#include "AscendSkyCityParticleSurface.generated.h"

class UTexture2D;
struct FAscendSkyRoom;

/** One island's collision-height texture, kept separate from every other floor. */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendSkyParticleSurface
{
	GENERATED_BODY()

	/** Point-sampled RGBA32F: ground Z, water Z (or -100000), valid island mask, reserved.
	 * Both heights are relative to Origin.Z. UV=(WorldPosition.xy-Origin.xy)/Size. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient) TObjectPtr<UTexture2D> Texture;
	/** World-space minimum XY and room base Z; pixel (0,0) is half a pixel inward. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector Origin = FVector::ZeroVector;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector2D Size = FVector2D::ZeroVector;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Resolution = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 RoomId = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 FloorIndex = INDEX_NONE;

	FVector2D GetPixelSize() const { return Resolution > 0 ? Size / Resolution : FVector2D::ZeroVector; }
};

/** Pure rasterization is separately testable against the source collision triangles. */
struct PROJECTASCEND_API FAscendSkyCityParticleSurfaceBuilder
{
	static constexpr float NoSurfaceHeight = -100000.f;
	static constexpr int32 DefaultResolution = 256;

	/** Vertices are dungeon-local, exactly as passed to CreateCollisionMesh.
	 * Water is clipped using the same vertex distances as CreateGardenWater's source mesh.
	 * No texture or render resource is created by this function. */
	static bool Rasterize(const TArray<FVector>& Vertices, const TArray<int32>& Indices,
		const FAscendSkyRoom& Room, const FVector& DungeonOrigin,
		FAscendSkyParticleSurface& OutSurface, TArray<FVector4f>& OutPixels,
		int32 Resolution = DefaultResolution);

	static bool Build(UObject* Owner, const TArray<FVector>& Vertices, const TArray<int32>& Indices,
		const FAscendSkyRoom& Room, const FVector& DungeonOrigin,
		FAscendSkyParticleSurface& OutSurface, int32 Resolution = DefaultResolution);

	/** CPU reference for the GPU point sampler. Rejects outside UVs rather than clamping. */
	static bool SampleNearest(const FAscendSkyParticleSurface& Surface, TConstArrayView<FVector4f> Pixels,
		const FVector2D& WorldXY, FVector4f& OutSample);
	static FVector2D PixelWorldPosition(const FAscendSkyParticleSurface& Surface, int32 X, int32 Y);
};
