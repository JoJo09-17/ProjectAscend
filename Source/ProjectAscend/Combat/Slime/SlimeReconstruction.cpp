#include "SlimeReconstruction.h"

#include "Async/ParallelFor.h"
#include "SlimeSimulation.h"

using namespace SlimePBF;

namespace
{
	FORCEINLINE int32 GetSlimeReconstructionLocalIndex(const FIntVector& Coord)
	{
		return (Coord.X & 3) + 4 * ((Coord.Y & 3) + 4 * (Coord.Z & 3));
	}

	FORCEINLINE FIntVector GetSlimeReconstructionLocalCoord(int32 Index)
	{
		return FIntVector(Index & 3, (Index >> 2) & 3, (Index >> 4) & 3);
	}
}

void FSlimeReconstruction::Reconstruct(const FSlimeSimulation& Sim, bool bUseAnisotropic)
{
	ComputeMeanPositions(Sim);
	if (bUseAnisotropic)
	{
		ComputeCovariance(Sim);
	}

	FVector3f BoundsMin, BoundsMax;
	Sim.ComputeBounds(BoundsMin, BoundsMax);

	const float BlockSize = CellSize * 4.0f;
	MinPos = FVector3f(
		FMath::FloorToFloat(BoundsMin.X / BlockSize),
		FMath::FloorToFloat(BoundsMin.Y / BlockSize),
		FMath::FloorToFloat(BoundsMin.Z / BlockSize)) * BlockSize;
	MaxPos = FVector3f(
		FMath::CeilToFloat(BoundsMax.X / BlockSize),
		FMath::CeilToFloat(BoundsMax.Y / BlockSize),
		FMath::CeilToFloat(BoundsMax.Z / BlockSize)) * BlockSize;

	AllocateBlocks();
	SplatDensity(Sim, bUseAnisotropic);
	BlurGrid();
}

void FSlimeReconstruction::ComputeMeanPositions(const FSlimeSimulation& Sim)
{
	const TArray<FParticle>& Ps = Sim.Particles;
	MeanPos.SetNum(Ps.Num());

	ParallelFor(Ps.Num(), [this, &Sim, &Ps](int32 I)
	{
		FParticle P = Ps[I];
		const FVector3f Pos = P.Position;
		const FIntVector Coord = GetCoord(Pos);
		float Rho = 0.0f;
		FVector3f PosSum = FVector3f::ZeroVector;

		for (int32 Dz = -1; Dz <= 1; ++Dz)
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		for (int32 Dx = -1; Dx <= 1; ++Dx)
		{
			const int32 Key = GetKey(Coord + FIntVector(Dx, Dy, Dz));
			const FIntPoint* Range = Sim.Lut.Find(Key);
			if (!Range)
			{
				continue;
			}
			for (int32 J = Range->X; J < Range->Y; ++J)
			{
				const FVector3f NeighborPos = Ps[J].Position;
				const float R2 = (Pos - NeighborPos).SquaredLength();
				if (R2 > H2)
				{
					continue;
				}
				const float W = SmoothingKernelPoly6(R2);
				Rho += W;
				PosSum += NeighborPos * W;
			}
		}

		P.Position = Rho > 1e-5f ? PosSum / Rho : Pos;
		MeanPos[I] = P;
	});
}

void FSlimeReconstruction::ComputeCovariance(const FSlimeSimulation& Sim)
{
	const TArray<FParticle>& Ps = Sim.Particles;
	GMatrix.SetNum(Ps.Num());

	ParallelFor(Ps.Num(), [this, &Sim, &Ps](int32 I)
	{
		const FVector3f Pos = Ps[I].Position;
		const FIntVector Coord = GetCoord(Pos);
		const FVector3f Mean = MeanPos[I].Position;
		float Rho = 0.0f;
		FFloat3x3 Cov = FFloat3x3::Zero();

		for (int32 Dz = -1; Dz <= 1; ++Dz)
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		for (int32 Dx = -1; Dx <= 1; ++Dx)
		{
			const int32 Key = GetKey(Coord + FIntVector(Dx, Dy, Dz));
			const FIntPoint* Range = Sim.Lut.Find(Key);
			if (!Range)
			{
				continue;
			}
			for (int32 J = Range->X; J < Range->Y; ++J)
			{
				const FVector3f Dir = Ps[J].Position - Mean;
				const float R2 = Dir.SquaredLength();
				if (R2 > H2)
				{
					continue;
				}
				const float W = SmoothingKernelPoly6(R2);
				// Outer product Dir * Dir^T accumulated column-wise
				Cov.C[0] += Dir * (Dir.X * W);
				Cov.C[1] += Dir * (Dir.Y * W);
				Cov.C[2] += Dir * (Dir.Z * W);
				Rho += W;
			}
		}

		Cov = Rho > 1e-5f ? Cov * (1.0f / Rho) : FFloat3x3();
		float Trace = Cov.Trace() / 3.0f;
		Cov = Cov * (1.0f / FMath::Max(Trace, 1e-8f));

		FVector3f EigenValues;
		FFloat3x3 V;
		EVDJacobi(Cov, EigenValues, V);
		const FVector3f LambdaClamped(
			1.0f / FMath::Max(EigenValues.X, 0.1f),
			1.0f / FMath::Max(EigenValues.Y, 0.1f),
			1.0f / FMath::Max(EigenValues.Z, 0.1f));
		Cov = V.Mul(FFloat3x3::Diagonal(LambdaClamped).Mul(V.Transpose()));
		Trace = Cov.Trace() / 3.0f;
		Cov = Cov * (1.0f / FMath::Max(Trace, 1e-8f));

		GMatrix[I] = Cov;
	});
}

void FSlimeReconstruction::AllocateBlocks()
{
	GridLut.Reset();
	Keys.Reset();

	int32 Ptr = 0;
	for (const FParticle& P : MeanPos)
	{
		const FIntVector Coord = FloorToIntVector((P.Position - MinPos) / CellSize);
		const FIntVector BlockMin = ShiftRight(Coord - FIntVector(2), 2);
		const FIntVector BlockMax = ShiftRight(Coord + FIntVector(2), 2);
		for (int32 Bz = BlockMin.Z; Bz <= BlockMax.Z; ++Bz)
		for (int32 By = BlockMin.Y; By <= BlockMax.Y; ++By)
		for (int32 Bx = BlockMin.X; Bx <= BlockMax.X; ++Bx)
		{
			const FIntVector Key(Bx, By, Bz);
			if (GridLut.Contains(Key))
			{
				continue;
			}
			GridLut.Add(Key, Ptr * BlockCells);
			Keys.Add(Key);
			++Ptr;
		}
	}

	Grid.Reset();
	Grid.SetNumZeroed(Ptr * BlockCells);
	GridBlurred.SetNumZeroed(Ptr * BlockCells);
	GridID.SetNum(Ptr * BlockCells);
	for (int32& Id : GridID)
	{
		Id = -1;
	}
}

void FSlimeReconstruction::SplatDensity(const FSlimeSimulation& Sim, bool bUseAnisotropic)
{
	const FIntVector BasePos = GetCoord(MinPos);

	ParallelFor(Keys.Num(), [this, &Sim, bUseAnisotropic, BasePos](int32 Index)
	{
		const FIntVector Block = Keys[Index];
		const FIntVector BlockMin = Block * 2 + BasePos; // in hash-cell (h) units

		float BlockTemp[BlockCells] = { 0 };

		const int32 Offset = GridLut[Block];
		for (int32 Z = -1; Z < 3; ++Z)
		for (int32 Y = -1; Y < 3; ++Y)
		for (int32 X = -1; X < 3; ++X)
		{
			const int32 Key = GetKey(BlockMin + FIntVector(X, Y, Z));
			const FIntPoint* Range = Sim.Lut.Find(Key);
			if (!Range)
			{
				continue;
			}
			for (int32 J = Range->X; J < Range->Y; ++J)
			{
				const FVector3f RelativePos = MeanPos[J].Position - MinPos;
				for (int32 Gz = FMath::Max(0, Z * 2 - 2); Gz < FMath::Min(4, Z * 2 + 4); ++Gz)
				for (int32 Gy = FMath::Max(0, Y * 2 - 2); Gy < FMath::Min(4, Y * 2 + 4); ++Gy)
				for (int32 Gx = FMath::Max(0, X * 2 - 2); Gx < FMath::Min(4, X * 2 + 4); ++Gx)
				{
					const FIntVector Coord = Block * 4 + FIntVector(Gx, Gy, Gz);
					const FVector3f CellCenter = (FVector3f(Coord) + 0.5f) * CellSize;
					FVector3f Dir = CellCenter - RelativePos;

					if (bUseAnisotropic)
					{
						Dir = GMatrix[J].Mul(Dir);
					}

					const float R2 = Dir.SquaredLength();
					if (R2 > H2)
					{
						continue;
					}

					BlockTemp[GetSlimeReconstructionLocalIndex(FIntVector(Gx, Gy, Gz))] += SmoothingKernelPoly6(R2);
				}
			}
		}

		FMemory::Memcpy(&Grid[Offset], BlockTemp, sizeof(BlockTemp));
	});
}

void FSlimeReconstruction::BlurGrid()
{
	ParallelFor(Keys.Num(), [this](int32 Index)
	{
		const FIntVector Key = Keys[Index];

		float Block[6 * 6 * 6] = { 0 };
		auto GetBlockIndex = [](const FIntVector& C) { return C.X + 6 * (C.Y + 6 * C.Z); };

		const FIntVector MinCoord = Key * 4 - FIntVector(1);
		for (int32 Dz = -1; Dz <= 1; ++Dz)
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		for (int32 Dx = -1; Dx <= 1; ++Dx)
		{
			const FIntVector NKey = Key + FIntVector(Dx, Dy, Dz);
			const int32* NOff = GridLut.Find(NKey);
			if (!NOff)
			{
				continue;
			}
			for (int32 J = 0; J < BlockCells; ++J)
			{
				const FIntVector Coord = NKey * 4 + GetSlimeReconstructionLocalCoord(J) - MinCoord;
				if (Coord.X < 0 || Coord.Y < 0 || Coord.Z < 0 || Coord.X >= 6 || Coord.Y >= 6 || Coord.Z >= 6)
				{
					continue;
				}
				Block[GetBlockIndex(Coord)] = Grid[*NOff + J];
			}
		}

		const int32 Offset = GridLut[Key];
		for (int32 J = 0; J < BlockCells; ++J)
		{
			const FIntVector Coord = GetSlimeReconstructionLocalCoord(J) + FIntVector(1);

			float Sum = 0.0f;
			float Weight = 0.0f;
			for (int32 Dz = -1; Dz <= 1; ++Dz)
			for (int32 Dy = -1; Dy <= 1; ++Dy)
			for (int32 Dx = -1; Dx <= 1; ++Dx)
			{
				const FIntVector NCoord = Coord + FIntVector(Dx, Dy, Dz);
				Sum += Block[GetBlockIndex(NCoord)];
				Weight += 1.0f - 0.5f * FMath::Sqrt(static_cast<float>(Dx * Dx + Dy * Dy + Dz * Dz));
			}

			GridBlurred[Offset + J] = Sum / Weight;
		}
	});
}
