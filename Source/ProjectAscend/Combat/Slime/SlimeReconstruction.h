// Surface reconstruction - port of Jobs_Reconstruction.cs
// Mean particle positions, anisotropic covariance, sparse block allocation, density splat, blur.

#pragma once

#include "CoreMinimal.h"
#include "SlimeTypes.h"

class FSlimeSimulation;

class FSlimeReconstruction
{
public:
	// Smoothed (mean) particle positions used for splatting
	TArray<SlimePBF::FParticle> MeanPos;

	// Anisotropy matrices (G) per particle
	TArray<SlimePBF::FFloat3x3> GMatrix;

	// Sparse blocks of 4x4x4 density cells
	TMap<FIntVector, int32> GridLut; // block key -> offset into Grid
	TArray<FIntVector> Keys;         // active block keys
	TArray<float> Grid;              // raw splatted density
	TArray<float> GridBlurred;       // blurred density (used by marching cubes)
	TArray<int32> GridID;            // connected-component id per cell (filled by effects)

	FVector3f MinPos = FVector3f::ZeroVector;
	FVector3f MaxPos = FVector3f::ZeroVector;

	void Reconstruct(const FSlimeSimulation& Sim, bool bUseAnisotropic);

private:
	void ComputeMeanPositions(const FSlimeSimulation& Sim);
	void ComputeCovariance(const FSlimeSimulation& Sim);
	void AllocateBlocks();
	void SplatDensity(const FSlimeSimulation& Sim, bool bUseAnisotropic);
	void BlurGrid();
};
