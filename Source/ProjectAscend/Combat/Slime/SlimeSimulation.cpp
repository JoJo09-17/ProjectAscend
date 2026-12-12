#include "SlimeSimulation.h"

#include "Async/ParallelFor.h"

using namespace SlimePBF;

void FSlimeSimulation::Init(float InitialConcentration, int32 ParticleCount)
{
	ParticleCount = FMath::Max(ParticleCount, 1);
	Particles.SetNum(ParticleCount);

	// Spawn already as a dome (hemisphere), not a flat box that has to "inflate" over time.
	const float VolumeScale = FMath::Pow(static_cast<float>(ParticleCount) / NumParticles, 1.0f / 3.0f);
	const float Rad = 4.0f * VolumeScale;
	const float Height = FMath::Max(RestHeight, 2.8f * VolumeScale);
	TArray<FVector3f> Candidates;
	Candidates.Reserve(ParticleCount * 2);
	const float Step = 0.42f;
	for (float Y = 0.0f; Y <= Height + 1e-3f; Y += Step)
	{
		for (float X = -Rad; X <= Rad + 1e-3f; X += Step)
		{
			for (float Z = -Rad; Z <= Rad + 1e-3f; Z += Step)
			{
				const float NX = X / Rad;
				const float NZ = Z / Rad;
				const float NY = Y / Height;
				if (NX * NX + NZ * NZ + NY * NY <= 1.0f)
				{
					Candidates.Add(FVector3f(X, FloorY + Y, Z));
				}
			}
		}
	}

	// Preserve the current body's mass when resetting an already-fused slime.
	if (Candidates.Num() >= ParticleCount)
	{
		const float Stride = static_cast<float>(Candidates.Num()) / static_cast<float>(ParticleCount);
		for (int32 I = 0; I < ParticleCount; ++I)
		{
			const int32 Src = FMath::Clamp(FMath::FloorToInt(I * Stride), 0, Candidates.Num() - 1);
			Particles[I].Position = Candidates[Src];
			Particles[I].ID = 0;
			Particles[I].Flags = 0;
			Particles[I].BallisticLife = 0.0f;
		}
	}
	else
	{
		for (int32 I = 0; I < Candidates.Num(); ++I)
		{
			Particles[I].Position = Candidates[I];
			Particles[I].ID = 0;
			Particles[I].Flags = 0;
			Particles[I].BallisticLife = 0.0f;
		}
		for (int32 I = Candidates.Num(); I < ParticleCount; ++I)
		{
			const float T = static_cast<float>(I) * 0.6180339887f;
			const float Ang = T * 2.0f * PI;
			const float R = Rad * 0.35f * FMath::Frac(T * 3.7f);
			const float Y = Height * (0.2f + 0.5f * FMath::Frac(T * 1.9f));
			Particles[I].Position = FVector3f(FMath::Cos(Ang) * R, FloorY + Y, FMath::Sin(Ang) * R);
			Particles[I].ID = 0;
			Particles[I].Flags = 0;
			Particles[I].BallisticLife = 0.0f;
		}
	}

	Velocity.Init(FVector3f::ZeroVector, ParticleCount);
	HitResponseTime.Init(0.0f, ParticleCount);
	ResizeParticleBuffers();
	Colliders.Reset();
	ConvexPlanes.Reset();

	MarkCoreParticles();

	Controllers.Reset();
	FController Main;
	Main.Center = FVector3f(0, FloorY + RestHeight, 0);
	Main.Radius = Rad * 0.85f;
	Main.GripRadius = Rad * 2.2f;
	Main.Velocity = FVector3f::ZeroVector;
	Main.Concentration = InitialConcentration;
	Main.UpwardRestore = 8.0f;
	Main.bIsPlayer = true;
	Controllers.Add(Main);
	PlayerControllerIndex = 0;
	BodyCeilingY = FloorY + RestHeight + 16.7f;
	RebuildSpatialLookup();
}

void FSlimeSimulation::ResizeParticleBuffers()
{
	const int32 ParticleCount = Particles.Num();
	ParticlesTemp.SetNum(ParticleCount);
	PosPredict.SetNum(ParticleCount);
	PosOld.SetNum(ParticleCount);
	VelocityTemp.SetNum(ParticleCount);
	Lambda.SetNum(ParticleCount);
	Hashes.SetNum(ParticleCount);
	IDTemp.SetNum(ParticleCount);
	FlagsTemp.SetNum(ParticleCount);
	BallisticTemp.SetNum(ParticleCount);
	HitResponseTemp.SetNum(ParticleCount);
	HitResponseTime.SetNumZeroed(ParticleCount);
	Velocity.SetNum(ParticleCount);
	Lut.Reset();
	Lut.Reserve(ParticleCount);
}

void FSlimeSimulation::RebuildSpatialLookup()
{
	Lut.Reset();
	if (Particles.IsEmpty()) { return; }
	ParticlesTemp = Particles;
	BuildSpatialHash();
	ParallelFor(Particles.Num(), [this](int32 I)
	{
		Particles[I].Position = PosPredict[I];
		Particles[I].ID = IDTemp[I];
		Particles[I].Flags = FlagsTemp[I];
		Particles[I].BallisticLife = BallisticTemp[I];
		Velocity[I] = VelocityTemp[I];
		HitResponseTime[I] = HitResponseTemp[I];
	});
}

int32 FSlimeSimulation::CountBallisticParticles() const
{
	int32 N = 0;
	for (const FParticle& P : Particles)
	{
		if (P.IsBallistic())
		{
			++N;
		}
	}
	return N;
}

void FSlimeSimulation::MarkCoreParticles()
{
	FVector3f Centroid = FVector3f::ZeroVector;
	for (const FParticle& P : Particles)
	{
		Centroid += P.Position;
	}
	Centroid /= static_cast<float>(FMath::Max(1, Particles.Num()));

	TArray<TPair<float, int32>> DistSq;
	DistSq.Reserve(Particles.Num());
	for (int32 I = 0; I < Particles.Num(); ++I)
	{
		DistSq.Emplace((Particles[I].Position - Centroid).SquaredLength(), I);
		Particles[I].SetCore(false);
	}
	DistSq.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B)
	{
		return A.Key < B.Key;
	});

	const int32 CoreCount = FMath::Clamp(
		FMath::RoundToInt(static_cast<float>(Particles.Num()) * CoreFraction),
		1, Particles.Num());
	for (int32 I = 0; I < CoreCount; ++I)
	{
		Particles[DistSq[I].Value].SetCore(true);
		Particles[DistSq[I].Value].ID = 0;
	}
}

FVector3f FSlimeSimulation::GetCoreCentroid() const
{
	FVector3f Sum = FVector3f::ZeroVector;
	int32 Count = 0;
	for (const FParticle& P : Particles)
	{
		if (P.IsCore())
		{
			Sum += P.Position;
			++Count;
		}
	}
	return Count > 0 ? Sum / static_cast<float>(Count) : FVector3f(0, FloorY, 0);
}

void FSlimeSimulation::Step()
{
	Lut.Reset();
	ApplyForce();
	BuildSpatialHash();
	ComputeLambda();
	ComputeDeltaPos();
	UpdateAndCollide();
	ApplyViscosity();
}

void FSlimeSimulation::ApplyForce()
{
	const FVector3f GravityVec(0, Gravity, 0);
	const int32 NumControllers = Controllers.Num();
	const float BodyCeiling = BodyCeilingY;

	ParallelFor(Particles.Num(), [this, GravityVec, NumControllers, BodyCeiling](int32 I)
	{
		FParticle P = Particles[I];
		const bool bHitResponse = HitResponseTime[I] > 0.0f;
		HitResponseTime[I] = FMath::Max(0.0f, HitResponseTime[I] - FixedDeltaTime);

		// Q-launched chunk: free ballistic flight — gravity only, no body clamps / cohesion
		if (P.IsBallistic())
		{
			FVector3f Vel = Velocity[I] * 0.997f + GravityVec * FixedDeltaTime;
			P.BallisticLife = FMath::Max(0.0f, P.BallisticLife - FixedDeltaTime);
			P.Position += Vel * PredictStep;
			ParticlesTemp[I] = P;
			Velocity[I] = Vel;
			return;
		}

		FVector3f Vel = Velocity[I] * 0.99f + GravityVec * FixedDeltaTime;

		const int32 CtrlId = P.ID;
		if (CtrlId >= 0 && CtrlId < NumControllers)
		{
			const FController& Cl = Controllers[CtrlId];
			FVector3f TargetCenter = Cl.Center;
			if (Cl.WriggleAmp > 0.0f)
			{
				// Peristaltic wave along move direction + slight height bob
				const FVector3f Fwd = Cl.Velocity.SizeSquared() > 0.01f
					? FVector3f(Cl.Velocity.X, 0, Cl.Velocity.Z).GetSafeNormal()
					: FVector3f(1, 0, 0);
				const FVector3f Side(-Fwd.Z, 0, Fwd.X);
				const float Along = FVector3f::DotProduct(P.Position - Cl.Center, Fwd);
				const float Wave = FMath::Sin(Cl.WrigglePhase + Along * 1.8f);
				const float Bob = FMath::Sin(Cl.WrigglePhase * 1.35f + Along * 0.9f);
				TargetCenter += Side * (Wave * Cl.WriggleAmp) + FVector3f(0, Bob * Cl.WriggleAmp * 0.55f, 0);
			}

			const FVector3f ToCenter = TargetCenter + FVector3f(0, Cl.Radius * 0.05f, 0) - P.Position;
			const float Len = ToCenter.Length();
			const float Grip = FMath::Max(Cl.GripRadius, 0.01f);
			const float Falloff = FMath::Square(FMath::Clamp(1.0f - Len / Grip, 0.0f, 1.0f));

			if (Falloff > 0.0f)
			{
				if (Cl.bPuddle)
				{
					// Free-flowing puddle: gravity + mesh collision handle vertical.
					// Horizontal cohesion only — never lift particles that hang off a ledge.
					FVector3f Radial(P.Position.X - Cl.Center.X, 0.0f, P.Position.Z - Cl.Center.Z);
					const float RadLen = Radial.Length();
					const float MaxR = Cl.MaxSpreadRadius > 1e-3f ? Cl.MaxSpreadRadius : Grip;
					if (RadLen > 1e-3f)
					{
						const FVector3f RadialDir = Radial / RadLen;
						if (RadLen < MaxR * 0.92f && Cl.SpreadPush > 0.0f)
						{
							const float Edge = 1.0f - FMath::Square(RadLen / (MaxR * 0.92f));
							Vel += RadialDir * (Cl.SpreadPush * FixedDeltaTime * Edge);
						}
						else if (RadLen > MaxR)
						{
							Vel -= RadialDir * ((RadLen - MaxR) * 8.0f * FixedDeltaTime);
							Vel.X *= 0.92f;
							Vel.Z *= 0.92f;
						}
					}
					FVector3f ToCenterH(ToCenter.X, 0.0f, ToCenter.Z);
					const float LenH = ToCenterH.Length();
					if (LenH > 1e-4f)
					{
						Vel += ToCenterH / LenH * (Cl.Concentration * FixedDeltaTime * FMath::Min(1.0f, LenH) * Falloff);
					}
				}
				else if (Cl.bStrongVelocityMatch)
				{
					// Recall: aggressively inherit controller velocity so fragments fly home
					float Blend = FMath::Lerp(1.0f, Len * 0.1f, Cl.Concentration * 0.002f);
					Blend = FMath::Lerp(0.15f, Blend, 1.0f - Falloff * 0.85f);
					const float SoftBlend = FMath::Lerp(Blend, 1.0f, 1.0f - Falloff);
					Vel = FMath::Lerp(Cl.Velocity, Vel, SoftBlend);
					Vel += ToCenter.GetSafeNormal() * (Cl.Concentration * FixedDeltaTime * FMath::Min(1.0f, Len) * Falloff);
				}
				else
				{
					// Soft sticky jelly (Unity ApplyForceJob): full cohesion inside Radius,
					// soft sticky shell out to GripRadius — avoids free-flowing liquid drips.
					const float SoftRadius = FMath::Max(Cl.Radius, 0.01f);
					float Stick = 0.0f;
					if (Len < SoftRadius)
					{
						Stick = 1.0f;
					}
					else if (Falloff > 0.0f)
					{
						const float Shell = FMath::Max(Grip - SoftRadius, 0.01f);
						Stick = FMath::Square(FMath::Clamp(1.0f - (Len - SoftRadius) / Shell, 0.0f, 1.0f));
					}

					if (Stick > 1e-4f)
					{
						// Unity: lerp(cl.Velocity, vel, lerp(1, len*0.1, concentration*0.002))
						const float T = FMath::Lerp(1.0f, Len * 0.1f, Cl.Concentration * 0.002f);
						FVector3f Matched = bHitResponse ? Vel : FMath::Lerp(Cl.Velocity, Vel, T);
						if (Cl.bIsPlayer && !bHitResponse)
						{
							const float AirMatch = Cl.bAirborne
								? FMath::Clamp(FMath::Abs(Cl.Velocity.Y) * 0.2f, 0.0f, 0.7f)
								: 0.0f;
							Matched.Y = FMath::Lerp(Matched.Y, Cl.Velocity.Y, AirMatch);
							// Sticky follow: body moves with the core instead of lagging into a puddle
							const float HorizAssist = FMath::Lerp(0.35f, 0.7f, Stick) * Falloff;
							Matched.X = FMath::Lerp(Matched.X, Cl.Velocity.X, HorizAssist);
							Matched.Z = FMath::Lerp(Matched.Z, Cl.Velocity.Z, HorizAssist);
						}
						Vel = Matched;
						Vel += ToCenter.GetSafeNormal()
							* (Cl.Concentration * FixedDeltaTime * FMath::Min(1.0f, Len) * Stick * (bHitResponse ? 0.15f : 1.0f));

						if (Cl.UpwardRestore > 0.0f && !bHitResponse)
						{
							const float Dy = TargetCenter.Y - P.Position.Y;
							if (Dy > 0.05f)
							{
								const float Lift = FMath::Min(
									Dy * Cl.UpwardRestore * FixedDeltaTime,
									Cl.bGentleRecover ? 0.08f : 0.22f);
								Vel.Y += Lift * Stick;
							}
						}
						if (Cl.bGentleRecover && !bHitResponse)
						{
							Vel.Y = FMath::Clamp(Vel.Y, -6.0f, 1.2f);
						}
						// Jelly clamp: keep shear low so the surface stays soft-sticky, not sprayy
						if (Cl.bIsPlayer && !Cl.bUnlimitedSpeed && !bHitResponse)
						{
							FVector3f Rel = Vel - Cl.Velocity;
							const float RelSpeed = Rel.Length();
							constexpr float MaxRel = 4.2f;
							if (RelSpeed > MaxRel)
							{
								Vel = Cl.Velocity + Rel * (MaxRel / RelSpeed);
							}
						}
					}
				}
			}
		}

		P.Position += Vel * PredictStep;

		// Soft ceiling (~2m): keep the controlled body from rocketing after collisions
		if (!bSkipWorldCollision && P.ID == PlayerControllerIndex && P.Position.Y > BodyCeiling)
		{
			P.Position.Y = BodyCeiling;
			Vel.Y = FMath::Min(Vel.Y, 0.0f);
		}

		ParticlesTemp[I] = P;
		Velocity[I] = Vel;
	});
}

void FSlimeSimulation::BuildSpatialHash()
{
	// Hash
	ParallelFor(Particles.Num(), [this](int32 I)
	{
		const FIntVector GridPos = GetCoord(ParticlesTemp[I].Position);
		Hashes[I] = FIntPoint(GetKey(GridPos), I);
	});

	// Sort by key
	Hashes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X < B.X; });

	// Build LUT (ranges of equal keys)
	int32 CurrentKey = Hashes[0].X;
	int32 Start = 0;
	for (int32 I = 1; I < Hashes.Num(); ++I)
	{
		if (Hashes[I].X == CurrentKey)
		{
			continue;
		}
		Lut.Add(CurrentKey, FIntPoint(Start, I));
		CurrentKey = Hashes[I].X;
		Start = I;
	}
	Lut.Add(CurrentKey, FIntPoint(Start, Hashes.Num()));

	// Shuffle into sorted order — carry ID / Flags / BallisticLife so identity survives the reorder
	ParallelFor(Particles.Num(), [this](int32 I)
	{
		const int32 Id = Hashes[I].Y;
		PosPredict[I] = ParticlesTemp[Id].Position;
		PosOld[I] = Particles[Id].Position;
		VelocityTemp[I] = Velocity[Id];
		IDTemp[I] = ParticlesTemp[Id].ID;
		FlagsTemp[I] = ParticlesTemp[Id].Flags;
		BallisticTemp[I] = ParticlesTemp[Id].BallisticLife;
		HitResponseTemp[I] = HitResponseTime[Id];
	});
}

void FSlimeSimulation::ComputeLambda()
{
	ParallelFor(Particles.Num(), [this](int32 I)
	{
		// Ballistic projectiles skip density constraints so they keep flying
		if (BallisticTemp[I] > 0.0f)
		{
			Lambda[I] = 0.0f;
			return;
		}

		const FVector3f Pos = PosPredict[I];
		const FIntVector Coord = GetCoord(Pos);
		float Rho = 0.0f;
		FVector3f GradI = FVector3f::ZeroVector;
		float SigmaGrad = 0.0f;

		for (int32 Dz = -1; Dz <= 1; ++Dz)
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		for (int32 Dx = -1; Dx <= 1; ++Dx)
		{
			const int32 Key = GetKey(Coord + FIntVector(Dx, Dy, Dz));
			const FIntPoint* Range = Lut.Find(Key);
			if (!Range)
			{
				continue;
			}
			for (int32 J = Range->X; J < Range->Y; ++J)
			{
				if (I == J || BallisticTemp[J] > 0.0f)
				{
					continue;
				}
				const FVector3f Dir = Pos - PosPredict[J];
				const float R2 = Dir.SquaredLength();
				if (R2 > H2)
				{
					continue;
				}
				const float R = FMath::Sqrt(R2);
				Rho += SmoothingKernelPoly6(R2) / TargetDensity;
				const FVector3f GradJ = Dir.GetSafeNormal() * (DerivativeSpikyPow3(R) / TargetDensity);
				SigmaGrad += GradJ.SquaredLength();
				GradI += GradJ;
			}
		}

		SigmaGrad += FVector3f::DotProduct(GradI, GradI);
		const float C = FMath::Max(-0.15f, Rho / TargetDensity - 1.0f);
		// Clamp lambda so PBF corrections can't explode particles out of the blob
		Lambda[I] = FMath::Clamp(-C / (SigmaGrad + 1e-5f), -2.5f, 2.5f);
	});
}

void FSlimeSimulation::ComputeDeltaPos()
{
	constexpr float TensileDq = 0.25f * H;
	constexpr float TensileK = 0.035f; // was 0.1 — high tensile sprays droplets out of the blob

	ParallelFor(Particles.Num(), [this](int32 I)
	{
		const FVector3f Position = PosPredict[I];

		// Preserve identity across the spatial-hash reorder
		Particles[I].ID = IDTemp[I];
		Particles[I].Flags = FlagsTemp[I];
		Particles[I].BallisticLife = BallisticTemp[I];
		HitResponseTime[I] = HitResponseTemp[I];

		if (BallisticTemp[I] > 0.0f)
		{
			Particles[I].Position = Position;
			return;
		}

		FVector3f Dp = FVector3f::ZeroVector;
		const float WDp = SmoothingKernelPoly6(TensileDq * TensileDq);
		const float LambdaI = Lambda[I];
		const FIntVector Coord = GetCoord(Position);

		for (int32 Dz = -1; Dz <= 1; ++Dz)
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		for (int32 Dx = -1; Dx <= 1; ++Dx)
		{
			const int32 Key = GetKey(Coord + FIntVector(Dx, Dy, Dz));
			const FIntPoint* Range = Lut.Find(Key);
			if (!Range)
			{
				continue;
			}
			for (int32 J = Range->X; J < Range->Y; ++J)
			{
				if (I == J || BallisticTemp[J] > 0.0f)
				{
					continue;
				}
				const FVector3f Dir = Position - PosPredict[J];
				const float R2 = Dir.SquaredLength();
				if (R2 >= H2)
				{
					continue;
				}
				const float R = FMath::Sqrt(R2);
				const FVector3f WSpiky = Dir.GetSafeNormal() * SpikyKernelPow3(R);
				const float Corr = SmoothingKernelPoly6(R2) / WDp;
				const float SCorr = -TensileK * Corr * Corr * Corr * Corr;
				Dp += WSpiky * (LambdaI + Lambda[J] + SCorr);
			}
		}

		Dp /= TargetDensity;
		// Cap constraint displacement so internal PBF forces can't fling metaballs away
		const float DpLen = Dp.Length();
		if (DpLen > 0.35f)
		{
			Dp *= 0.35f / DpLen;
		}

		Particles[I].Position = Position - Dp;
	});
}

bool FSlimeSimulation::ResolveCollider(const FSimCollider& Col, FVector3f& InOutPos, FVector3f& InOutVel) const
{
	switch (Col.Type)
	{
	case ESimColliderType::Sphere:
	{
		const FVector3f Delta = InOutPos - Col.Center;
		const float Dist = Delta.Length();
		if (Dist >= Col.Radius || Dist < 1e-6f)
		{
			return false;
		}
		const FVector3f N = Delta / Dist;
		InOutPos = Col.Center + N * Col.Radius;
		const float Vn = FVector3f::DotProduct(InOutVel, N);
		if (Vn < 0.0f)
		{
			InOutVel -= N * Vn;
			const FVector3f Tangential = InOutVel - N * FVector3f::DotProduct(InOutVel, N);
			InOutVel = Tangential * (1.0f - ColliderFriction);
		}
		return true;
	}
	case ESimColliderType::Capsule:
	{
		// Capsule axis along Col.Axis[1], half-height of cylinder segment = Col.HalfHeight
		const FVector3f A = Col.Center - Col.Axis[1] * Col.HalfHeight;
		const FVector3f B = Col.Center + Col.Axis[1] * Col.HalfHeight;
		const FVector3f AB = B - A;
		const float AbLen2 = FMath::Max(AB.SquaredLength(), 1e-8f);
		const float T = FMath::Clamp(FVector3f::DotProduct(InOutPos - A, AB) / AbLen2, 0.0f, 1.0f);
		const FVector3f Closest = A + AB * T;
		const FVector3f Delta = InOutPos - Closest;
		const float Dist = Delta.Length();
		if (Dist >= Col.Radius || Dist < 1e-6f)
		{
			return false;
		}
		const FVector3f N = Delta / Dist;
		InOutPos = Closest + N * Col.Radius;
		const float Vn = FVector3f::DotProduct(InOutVel, N);
		if (Vn < 0.0f)
		{
			InOutVel -= N * Vn;
			const FVector3f Tangential = InOutVel - N * FVector3f::DotProduct(InOutVel, N);
			InOutVel = Tangential * (1.0f - ColliderFriction);
		}
		return true;
	}
	case ESimColliderType::Convex:
	{
		if (Col.PlaneCount <= 0)
		{
			return false;
		}
		float MinPenetration = FLT_MAX;
		FVector3f BestN = FVector3f(0, 1, 0);
		for (int32 P = 0; P < Col.PlaneCount; ++P)
		{
			const FSimPlane& Plane = ConvexPlanes[Col.PlaneStart + P];
			const float Signed = FVector3f::DotProduct(Plane.Normal, InOutPos) - Plane.Distance;
			if (Signed > 0.0f)
			{
				return false; // outside at least one half-space
			}
			const float Penetration = -Signed;
			if ((Col.bSurfaceOnly && P == 0) || (!Col.bSurfaceOnly && Penetration < MinPenetration))
			{
				MinPenetration = Penetration;
				BestN = Plane.Normal;
			}
		}
		InOutPos += BestN * MinPenetration;
		const float Vn = FVector3f::DotProduct(InOutVel, BestN);
		if (Vn < 0.0f)
		{
			InOutVel -= BestN * Vn;
			const FVector3f Tangential = InOutVel - BestN * FVector3f::DotProduct(InOutVel, BestN);
			InOutVel = Tangential * (1.0f - ColliderFriction);
		}
		return true;
	}
	case ESimColliderType::Box:
	default:
	{
		// Transform to local OBB space
		const FVector3f Delta = InOutPos - Col.Center;
		FVector3f Local(
			FVector3f::DotProduct(Delta, Col.Axis[0]),
			FVector3f::DotProduct(Delta, Col.Axis[1]),
			FVector3f::DotProduct(Delta, Col.Axis[2]));
		const FVector3f AbsLocal = Local.GetAbs();
		if (AbsLocal.X >= Col.Extent.X || AbsLocal.Y >= Col.Extent.Y || AbsLocal.Z >= Col.Extent.Z)
		{
			return false;
		}

		const FVector3f Remain = Col.Extent - AbsLocal;
		int32 Axis = 0;
		if (Remain.Y < Remain[Axis]) { Axis = 1; }
		if (Remain.Z < Remain[Axis]) { Axis = 2; }

		const float Sign = FMath::Sign(Local[Axis]);
		Local[Axis] = Sign * Col.Extent[Axis];
		InOutPos = Col.Center + Col.Axis[0] * Local.X + Col.Axis[1] * Local.Y + Col.Axis[2] * Local.Z;

		const FVector3f N = Col.Axis[Axis] * Sign;
		const float Vn = FVector3f::DotProduct(InOutVel, N);
		if (Vn < 0.0f)
		{
			InOutVel -= N * Vn;
			const FVector3f Tangential = InOutVel - N * FVector3f::DotProduct(InOutVel, N);
			InOutVel = Tangential * (1.0f - ColliderFriction);
		}
		return true;
	}
	}
}

void FSlimeSimulation::UpdateAndCollide()
{
	const float BodyCeiling = BodyCeilingY;
	ParallelFor(Particles.Num(), [this, BodyCeiling](int32 I)
	{
		FParticle P = Particles[I];
		FVector3f Vel = (P.Position - PosOld[I]) / FixedDeltaTime;

		if (!bDisableFlatFloorClamp && P.ID == PlayerControllerIndex && !P.IsBallistic())
		{
			P.Position.Y = FMath::Max(FloorY, P.Position.Y);
		}
		if (!bSkipWorldCollision && P.ID == PlayerControllerIndex && !P.IsBallistic() && P.Position.Y > BodyCeiling)
		{
			P.Position.Y = BodyCeiling;
			Vel.Y = FMath::Min(Vel.Y, 0.0f);
		}

		if (!bSkipWorldCollision)
		{
			for (const FSimCollider& Box : Colliders)
			{
				// Broad-phase AABB reject
				if (P.Position.X < Box.AabbMin.X || P.Position.X > Box.AabbMax.X
					|| P.Position.Y < Box.AabbMin.Y || P.Position.Y > Box.AabbMax.Y
					|| P.Position.Z < Box.AabbMin.Z || P.Position.Z > Box.AabbMax.Z)
				{
					continue;
				}
				// Two passes help when a particle is deep inside a slope OBB
				ResolveCollider(Box, P.Position, Vel);
				ResolveCollider(Box, P.Position, Vel);
			}
		}

		const float Cap = P.IsBallistic() ? 80.0f : MaxParticleSpeed;
		VelocityTemp[I] = Vel.GetSafeNormal() * FMath::Min(Cap, Vel.Length());
		Particles[I] = P;
	});
}

void FSlimeSimulation::ApplyViscosity()
{
	ParallelFor(Particles.Num(), [this](int32 I)
	{
		if (Particles[I].IsBallistic())
		{
			Velocity[I] = VelocityTemp[I];
			return;
		}

		const FVector3f Pos = PosPredict[I];
		const FIntVector Coord = GetCoord(Pos);
		FVector3f ViscosityForce = FVector3f::ZeroVector;
		const FVector3f Vel = VelocityTemp[I];

		for (int32 Dz = -1; Dz <= 1; ++Dz)
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		for (int32 Dx = -1; Dx <= 1; ++Dx)
		{
			const int32 Key = GetKey(Coord + FIntVector(Dx, Dy, Dz));
			const FIntPoint* Range = Lut.Find(Key);
			if (!Range)
			{
				continue;
			}
			for (int32 J = Range->X; J < Range->Y; ++J)
			{
				if (I == J || Particles[J].IsBallistic())
				{
					continue;
				}
				const FVector3f Dir = Pos - PosPredict[J];
				const float R2 = Dir.SquaredLength();
				if (R2 > H2)
				{
					continue;
				}
				ViscosityForce += (VelocityTemp[J] - Vel) * SmoothingKernelPoly6(R2);
			}
		}

		Velocity[I] = Vel + ViscosityForce / TargetDensity * ViscosityStrength * FixedDeltaTime;
	});
}

void FSlimeSimulation::ComputeBounds(FVector3f& OutMin, FVector3f& OutMax) const
{
	FVector3f Min(FLT_MAX);
	FVector3f Max(-FLT_MAX);
	for (const FParticle& P : Particles)
	{
		Min = Min.ComponentMin(P.Position);
		Max = Max.ComponentMax(P.Position);
	}
	OutMin = Min;
	OutMax = Max;
}
