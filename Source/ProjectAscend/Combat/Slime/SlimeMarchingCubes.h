// Marching cubes over sparse density blocks - port of LMarchingCubes.cs (parallel variant)

#pragma once

#include "CoreMinimal.h"
#include "SlimeTypes.h"

class FSlimeMarchingCubes
{
public:
	FSlimeMarchingCubes();

	// Output positions are in simulation space RELATIVE to the reconstruction MinPos (Y-up):
	// SimPos = MinPos + OutVertex. Vertices come in triangle order (no index buffer);
	// the caller converts coordinates/winding to UE space.
	void Triangulate(
		const TArray<FIntVector>& Keys,
		const TMap<FIntVector, int32>& GridLut,
		const TArray<float>& Grid,
		float Threshold,
		TArray<FVector3f>& OutVertices,
		TArray<FVector3f>& OutNormals,
		const TArray<int32>* GridIDs = nullptr,
		TArray<int32>* OutVertexIDs = nullptr);

private:
	// Standard tables
	static const int32 TriangleConnectionTable[256][16];
	static const int32 EdgeVert[12][2];
	static const FIntVector VertPos[8];

	int32 TriangleVertCountTable[256];
	TArray<int32> BlockVertPrefix;
};
