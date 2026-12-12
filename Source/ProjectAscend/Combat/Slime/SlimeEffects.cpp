#include "SlimeEffects.h"

#include "Async/ParallelFor.h"
#include "SlimeReconstruction.h"
#include "SlimeSimulation.h"

using namespace SlimePBF;

namespace
{
	FORCEINLINE FIntVector GetSlimeEffectsLocalCoord(int32 Index)
	{
		return FIntVector(Index & 3, (Index >> 2) & 3, (Index >> 4) & 3);
	}

	FORCEINLINE int32 GetSlimeEffectsLocalIndex(const FIntVector& Coord)
	{
		return Coord.X + 4 * (Coord.Y + 4 * Coord.Z);
	}

	float SampleSlimeEffectsDensity(const FSlimeReconstruction& Recon, const FVector3f& Pos)
	{
		const FIntVector Coord = FloorToIntVector((Pos - Recon.MinPos) / CellSize);
		const FIntVector Key = ShiftRight(Coord, 2);
		const int32* Offset = Recon.GridLut.Find(Key);
		if (!Offset)
		{
			return 0.0f;
		}
		return Recon.Grid[*Offset + GetSlimeEffectsLocalIndex(AndMask(Coord, 3))];
	}
}

void FSlimeEffects::Init()
{
	Bubbles.SetNum(MaxBubbles);
	BubblePool.Reset();
	for (int32 I = 0; I < MaxBubbles; ++I)
	{
		Bubbles[I].LifeTime = -1.0f;
		Bubbles[I].Radius = 0.0f;
		Bubbles[I].RestRadius = 0.0f;
		Bubbles[I].Age = 0.0f;
		Bubbles[I].PopTimer = -1.0f;
		BubblePool.Add(I);
	}
}

void FSlimeEffects::FindConnectedComponents(FSlimeReconstruction& Recon, float Threshold)
{
	Components.Reset();

	const TArray<float>& Grid = Recon.GridBlurred;
	TArray<int32>& GridID = Recon.GridID;
	GridID.Init(INDEX_NONE, Grid.Num());

	Visited.Reset();
	Visited.SetNumZeroed(Grid.Num());
	Stack.Reset();

	// Use the same density and isovalue as the visible surface. Invisible density
	// bridges must not attach a cut-off piece to the character's jump controller.
	const float CcaThreshold = FMath::Max(Threshold, UE_SMALL_NUMBER);

	auto IsValidCca = [&](const FIntVector& Coord, int32& OutIndex) -> bool
	{
		const FIntVector Key = ShiftRight(Coord, 2);
		const int32* Offset = Recon.GridLut.Find(Key);
		if (!Offset)
		{
			return false;
		}
		OutIndex = *Offset + GetSlimeEffectsLocalIndex(AndMask(Coord, 3));
		if (Visited[OutIndex])
		{
			return false;
		}
		Visited[OutIndex] = true;
		return Grid[OutIndex] >= CcaThreshold;
	};

	for (const FIntVector& Key : Recon.Keys)
	{
		for (int32 J = 0; J < BlockCells; ++J)
		{
			Stack.Reset();
			Stack.Add(Key * 4 + GetSlimeEffectsLocalCoord(J));

			const int32 Id = Components.Num();
			FComponentBlob C;
			C.ID = Id;

			while (Stack.Num() > 0)
			{
				const FIntVector Cur = Stack.Pop(EAllowShrinking::No);
				int32 Index;
				if (!IsValidCca(Cur, Index))
				{
					continue;
				}
				GridID[Index] = Id;
				++C.CellCount;
				const FVector3f CellCenter = FVector3f(Cur) + 0.5f;
				C.BoundsMin = C.BoundsMin.ComponentMin(CellCenter);
				C.BoundsMax = C.BoundsMax.ComponentMax(CellCenter);

				Stack.Add(Cur + FIntVector(1, 0, 0));
				Stack.Add(Cur - FIntVector(1, 0, 0));
				Stack.Add(Cur + FIntVector(0, 1, 0));
				Stack.Add(Cur - FIntVector(0, 1, 0));
				Stack.Add(Cur + FIntVector(0, 0, 1));
				Stack.Add(Cur - FIntVector(0, 0, 1));
			}

			if (C.CellCount > 0)
			{
				C.Center = (C.BoundsMin + C.BoundsMax) * 0.5f;
				Components.Add(C);
			}
		}
	}
}

int32 FSlimeEffects::FindVisibleComponentAtPosition(const FVector3f& Position, const FSlimeReconstruction& Recon) const
{
	const FIntVector Coord = FloorToIntVector((Position - Recon.MinPos) / CellSize);
	const int32* Offset = Recon.GridLut.Find(ShiftRight(Coord, 2));
	const int32 GridIndex = Offset ? *Offset + GetSlimeEffectsLocalIndex(AndMask(Coord, 3)) : INDEX_NONE;
	int32 Id = Recon.GridID.IsValidIndex(GridIndex) ? Recon.GridID[GridIndex] : INDEX_NONE;
	if (Id == INDEX_NONE)
	{
		// Surface particles may lie outside the isosurface. Only associate them
		// with a nearby visible piece; distant low-density material stays free.
		float BestDistance = FMath::Square(2.0f * H);
		for (const FComponentBlob& Component : Components)
		{
			const FVector3f Min = Recon.MinPos + (Component.BoundsMin - FVector3f(.5f)) * CellSize;
			const FVector3f Max = Recon.MinPos + (Component.BoundsMax - FVector3f(.5f)) * CellSize;
			const FVector3f Closest = Position.ComponentMax(Min).ComponentMin(Max);
			const float Distance = (Position - Closest).SizeSquared();
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Id = Component.ID;
			}
		}
	}
	return Id;
}

void FSlimeEffects::AssignParticleIDs(FSlimeSimulation& Sim, const FSlimeReconstruction& Recon, int32 PlayerControllerIndex)
{
	ParallelFor(Sim.Particles.Num(), [this, &Sim, &Recon, PlayerControllerIndex](int32 Index)
	{
		FParticle& P = Sim.Particles[Index];
		if (P.IsBallistic())
		{
			return; // keep free-flight identity until landing
		}
		P.ID = FindVisibleComponentAtPosition(P.Position, Recon);
		if (PlayerControllerIndex != INDEX_NONE && P.ID != PlayerControllerIndex)
		{
			P.SetCore(false);
		}
	});
}

void FSlimeEffects::UpdateBubbles(const FSlimeSimulation& Sim, const FSlimeReconstruction& Recon, float BubbleSpeed, float Threshold, uint32 Seed)
{
	const float SpawnThreshold = Threshold * 1.2f;
	constexpr float PopDuration = 0.08f;
	constexpr float BoyleP0 = 0.35f;
	constexpr float WobbleAmp = 0.12f;
	constexpr float WobbleFreq = 9.0f;
	FRandomStream Rnd(static_cast<int32>(Seed));

	// ---- Generate ----
	for (const FIntVector& Key : Recon.Keys)
	{
		const int32 Offset = Recon.GridLut[Key];
		bool bOutOfBubbles = false;
		for (int32 J = 0; J < BlockCells; ++J)
		{
			const float Data = Recon.Grid[Offset + J];
			if (Data < SpawnThreshold)
			{
				continue;
			}
			if (BubblePool.Num() < 1)
			{
				bOutOfBubbles = true;
				break;
			}

			const FIntVector Coord = Key * 4 + GetSlimeEffectsLocalCoord(J);
			if (Coord.Y > 2 || Rnd.GetFraction() > 0.01f * BubbleSpeed)
			{
				continue;
			}

			const int32 Id = BubblePool.Pop(EAllowShrinking::No);
			const float RestRadius = (Rnd.GetFraction() * 0.7f + 0.3f) * CellSize;
			FBubble Bubble;
			Bubble.Pos = Recon.MinPos + (FVector3f(Coord) + FVector3f(Rnd.GetFraction(), Rnd.GetFraction() - 1.0f, Rnd.GetFraction())) * CellSize;
			Bubble.RestRadius = RestRadius;
			Bubble.Radius = 0.0f; // birth fade-in
			Bubble.Vel = FVector3f(0, RestRadius * 2.0f, 0);
			Bubble.LifeTime = 1.0f;
			Bubble.Age = 0.0f;
			Bubble.MaxLife = 2.5f + Rnd.GetFraction() * 2.5f;
			Bubble.Phase = Rnd.GetFraction() * 2.0f * PI;
			Bubble.PopTimer = -1.0f;
			Bubble.SpawnDepth = FMath::Max(0.05f, Data);
			Bubbles[Id] = Bubble;
		}
		if (bOutOfBubbles)
		{
			break;
		}
	}

	// ---- Viscosity advection ----
	const float ViscosityStrength = Sim.ViscosityStrength / 50.0f;
	ParallelFor(Bubbles.Num(), [this, &Sim, ViscosityStrength](int32 I)
	{
		FBubble& Bubble = Bubbles[I];
		if (Bubble.LifeTime < 0)
		{
			return;
		}

		const FVector3f Vel = Bubble.Vel;
		const FVector3f Pos = Bubble.Pos;
		const FIntVector Coord = GetCoord(Pos);
		FVector3f ViscosityVel = FVector3f::ZeroVector;
		float Rho = 0.0f;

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
				const float R2 = (Pos - Sim.Particles[J].Position).SquaredLength();
				if (R2 > H2)
				{
					continue;
				}
				const float Weight = SmoothingKernelPoly6(R2);
				ViscosityVel += Sim.Velocity[J] * Weight;
				Rho += Weight;
			}
		}

		ViscosityVel = Rho > 1e-5f ? ViscosityVel / Rho : FVector3f::ZeroVector;

		const float Y = FMath::Min(4.0f, Pos.Y) * 0.25f;
		Bubble.Vel = FVector3f(
			FMath::Lerp(Vel.X, ViscosityVel.X, Y),
			FMath::Lerp(Vel.Y, ViscosityVel.Y, ViscosityStrength),
			FMath::Lerp(Vel.Z, ViscosityVel.Z, Y));
	});

	// ---- Update / Boyle expansion / wobble / soft pop ----
	for (int32 I = 0; I < Bubbles.Num(); ++I)
	{
		FBubble& B = Bubbles[I];
		if (B.LifeTime < 0)
		{
			continue;
		}

		B.Vel.Y += B.RestRadius * B.RestRadius * FixedDeltaTime * 10.0f;
		B.Pos += B.Vel * FixedDeltaTime * 2.0f;
		B.Age += FixedDeltaTime;
		B.LifeTime += FixedDeltaTime;

		const float Density = SampleSlimeEffectsDensity(Recon, B.Pos);
		const bool bOutside = Density < SpawnThreshold;

		if (B.PopTimer >= 0.0f)
		{
			B.PopTimer += FixedDeltaTime;
			const float PopT = FMath::Clamp(B.PopTimer / PopDuration, 0.0f, 1.0f);
			B.Radius = B.RestRadius * (1.0f - PopT);
			if (PopT >= 1.0f || B.Radius < 1e-4f)
			{
				B.LifeTime = -1.0f;
				B.Radius = 0.0f;
				B.PopTimer = -1.0f;
				BubblePool.Add(I);
			}
			continue;
		}

		if (bOutside || B.Age >= B.MaxLife)
		{
			B.PopTimer = 0.0f;
			continue;
		}

		// Boyle: expand as ambient density (pressure) drops toward the surface
		const float CurrentDepth = FMath::Max(0.02f, Density);
		const float Boyle = FMath::Pow((BoyleP0 + B.SpawnDepth) / (BoyleP0 + CurrentDepth), 1.0f / 3.0f);
		const float Wobble = 1.0f + WobbleAmp * FMath::Sin(WobbleFreq * B.Age + B.Phase);

		// Birth fade-in over ~0.25s
		const float Birth = FMath::Clamp(B.Age / 0.25f, 0.0f, 1.0f);
		B.Radius = B.RestRadius * Boyle * Wobble * Birth;
	}
}

void FSlimeEffects::SeedBubblesAt(const FVector3f& SimPos, float RestRadius, int32 Count, uint32 Seed)
{
	FRandomStream Rnd(static_cast<int32>(Seed));
	for (int32 N = 0; N < Count; ++N)
	{
		if (BubblePool.Num() < 1)
		{
			return;
		}
		const int32 Id = BubblePool.Pop(EAllowShrinking::No);
		FBubble Bubble;
		Bubble.Pos = SimPos + FVector3f(
			(Rnd.GetFraction() - 0.5f) * 0.4f,
			(Rnd.GetFraction() - 0.5f) * 0.3f,
			(Rnd.GetFraction() - 0.5f) * 0.4f);
		Bubble.RestRadius = RestRadius * (0.6f + Rnd.GetFraction() * 0.8f);
		Bubble.Radius = 0.0f;
		Bubble.Vel = FVector3f(0, Bubble.RestRadius * 2.0f, 0);
		Bubble.LifeTime = 1.0f;
		Bubble.Age = 0.0f;
		Bubble.MaxLife = 2.0f + Rnd.GetFraction() * 2.0f;
		Bubble.Phase = Rnd.GetFraction() * 2.0f * PI;
		Bubble.PopTimer = -1.0f;
		Bubble.SpawnDepth = 1.5f;
		Bubbles[Id] = Bubble;
	}
}

