// Slime PBF simulation - core types, constants and math helpers.
// Ported from Unity_Slime (Slime_PBF / PBF_Utils / Eigen).
// Simulation space is Y-up (matching the original), converted to UE Z-up at the render boundary.

#pragma once

#include "CoreMinimal.h"

namespace SlimePBF
{
	// ---------------- Constants ----------------
	constexpr int32 Width = 16;
	constexpr int32 NumParticles = Width * Width * Width / 2; // 2048
	constexpr int32 MaxBubbles = 1024;
	constexpr float PredictStep = 0.02f;
	constexpr float FixedDeltaTime = 0.02f;
	constexpr float TargetDensity = 1.5f;
	constexpr int32 BlockCells = 64; // 4*4*4 cells per block
	constexpr int32 MaxColliders = 48;

	constexpr float H = 1.0f;
	constexpr float H2 = H * H;
	constexpr float CellSize = 0.5f * H;

	// Particle flag bits
	constexpr uint8 ParticleFlag_Core = 1 << 0;
	constexpr uint8 ParticleFlag_HitFlashAnchor = 1 << 1;
	constexpr uint8 ParticleFlag_HitFlashFollowsMain = 1 << 2;

	// ---------------- Structs ----------------
	struct FParticle
	{
		FVector3f Position = FVector3f::ZeroVector;
		int32 ID = 0;
		uint8 Flags = 0;
		/** Seconds of free ballistic flight remaining (Q launch). >0 skips cohesion / body clamps. */
		float BallisticLife = 0.0f;

		FORCEINLINE bool IsCore() const { return (Flags & ParticleFlag_Core) != 0; }
		FORCEINLINE bool IsBallistic() const { return BallisticLife > 0.0f; }
		FORCEINLINE void SetCore(bool bCore)
		{
			if (bCore) { Flags |= ParticleFlag_Core; }
			else { Flags &= ~ParticleFlag_Core; }
		}
	};

	struct FController
	{
		FVector3f Center = FVector3f::ZeroVector;
		float Radius = 1.0f;
		/** Soft grip falloff radius; particles beyond this feel no cohesion. Player core uses a large value. */
		float GripRadius = 10.0f;
		FVector3f Velocity = FVector3f::ZeroVector;
		float Concentration = 10.0f;
		bool bIsPlayer = false;
		/** When true, particles inherit controller velocity more aggressively (soft-body follow). */
		bool bStrongVelocityMatch = false;
		/** Puddle mode: no vertical velocity matching, radial outward push so the body spreads like mud. */
		bool bPuddle = false;
		float SpreadPush = 0.0f;
		/** Soft clamp on puddle radius (sim units). 0 = unlimited. */
		float MaxSpreadRadius = 0.0f;
		/** True only while the driving capsule is genuinely airborne (jump/fall). */
		bool bAirborne = false;
		/** Soft post-puddle reform: damp upward rockets while re-doming. */
		bool bGentleRecover = false;
		/** When true, skip relative-speed clamps (F-recall needs high speeds). */
		bool bUnlimitedSpeed = false;
		/** Upward restore strength toward Center.Y for dome shape (0 = off). */
		float UpwardRestore = 0.0f;
		/** Peristaltic wriggle amplitude while moving (sim units). */
		float WriggleAmp = 0.0f;
		float WrigglePhase = 0.0f;
	};

	/** One pair of eyes for a slime blob (world-space placements filled by the component). */
	struct FSlimeEyePair
	{
		FVector3f Center = FVector3f::ZeroVector;
		FVector3f Forward = FVector3f(1, 0, 0);
		FVector3f Right = FVector3f(0, 0, 1);
		float Scale = 1.0f;
		bool bValid = false;
	};

	enum class ESimColliderType : uint8
	{
		Box,
		Sphere,
		Capsule,
		Convex
	};

	struct FSimCollider
	{
		ESimColliderType Type = ESimColliderType::Box;
		FVector3f Center = FVector3f::ZeroVector;
		/** Orthonormal basis in sim space (columns = local X/Y/Z). Used by Box and Capsule. */
		FVector3f Axis[3] = { FVector3f(1, 0, 0), FVector3f(0, 1, 0), FVector3f(0, 0, 1) };
		FVector3f Extent = FVector3f::ZeroVector; // Box half-extents in local axes
		float Radius = 0.0f;                      // Sphere / Capsule
		float HalfHeight = 0.0f;                  // Capsule cylinder half-length along Axis[1]
		int32 PlaneStart = 0;
		int32 PlaneCount = 0;                     // Convex half-space range into ConvexPlanes
		/** Terrain prism: side/bottom planes bound the patch; only plane zero resolves contact. */
		bool bSurfaceOnly = false;
		FVector3f AabbMin = FVector3f::ZeroVector;
		FVector3f AabbMax = FVector3f::ZeroVector;
	};

	/** Plane in sim space: Normal · X = Distance (signed). */
	struct FSimPlane
	{
		FVector3f Normal = FVector3f(0, 1, 0);
		float Distance = 0.0f;
	};

	struct FBubble
	{
		FVector3f Pos = FVector3f::ZeroVector;
		float Radius = 0.0f;
		float RestRadius = 0.0f;
		FVector3f Vel = FVector3f::ZeroVector;
		float LifeTime = -1.0f; // < 0 = dead
		float Age = 0.0f;
		float MaxLife = 4.0f;
		float Phase = 0.0f;
		float PopTimer = -1.0f; // >= 0 while popping
		float SpawnDepth = 1.0f;
	};

	struct FComponentBlob
	{
		int32 ID = 0;
		FVector3f Center = FVector3f::ZeroVector;
		FVector3f BoundsMin = FVector3f(FLT_MAX);
		FVector3f BoundsMax = FVector3f(-FLT_MAX);
		int32 CellCount = 0;
	};

	// ---------------- Spatial hash helpers ----------------
	FORCEINLINE int32 GetKey(const FIntVector& Coord)
	{
		int32 Key = Coord.X & 1023;
		Key = (Key << 10) | (Coord.Y & 1023);
		Key = (Key << 10) | (Coord.Z & 1023);
		return Key;
	}

	FORCEINLINE FIntVector FloorToIntVector(const FVector3f& P)
	{
		return FIntVector(FMath::FloorToInt32(P.X), FMath::FloorToInt32(P.Y), FMath::FloorToInt32(P.Z));
	}

	FORCEINLINE FIntVector GetCoord(const FVector3f& Pos)
	{
		return FloorToIntVector(Pos / H);
	}

	// Arithmetic shift (floor division by power of two), component-wise
	FORCEINLINE FIntVector ShiftRight(const FIntVector& V, int32 Bits)
	{
		return FIntVector(V.X >> Bits, V.Y >> Bits, V.Z >> Bits);
	}

	FORCEINLINE FIntVector AndMask(const FIntVector& V, int32 Mask)
	{
		return FIntVector(V.X & Mask, V.Y & Mask, V.Z & Mask);
	}

	// ---------------- SPH kernels (h = 1) ----------------
	constexpr float KernelPoly6 = 315.0f / (64.0f * PI); // h = 1
	constexpr float Spiky3 = 15.0f / PI;                 // h = 1

	FORCEINLINE float SmoothingKernelPoly6(float R2)
	{
		if (R2 < H2)
		{
			const float V = H2 - R2;
			return V * V * V * KernelPoly6;
		}
		return 0.0f;
	}

	FORCEINLINE float DerivativeSpikyPow3(float R)
	{
		if (R <= H)
		{
			const float V = H - R;
			return -V * V * 3.0f * Spiky3;
		}
		return 0.0f;
	}

	FORCEINLINE float SpikyKernelPow3(float R)
	{
		if (R < H)
		{
			const float V = H - R;
			return V * V * V * Spiky3;
		}
		return 0.0f;
	}

	// ---------------- 3x3 matrix (column-major, mirrors Unity float3x3) ----------------
	struct FFloat3x3
	{
		// C[i] is column i
		FVector3f C[3];

		FFloat3x3()
		{
			C[0] = FVector3f(1, 0, 0);
			C[1] = FVector3f(0, 1, 0);
			C[2] = FVector3f(0, 0, 1);
		}

		FFloat3x3(const FVector3f& C0, const FVector3f& C1, const FVector3f& C2)
		{
			C[0] = C0; C[1] = C1; C[2] = C2;
		}

		static FFloat3x3 Zero()
		{
			return FFloat3x3(FVector3f::ZeroVector, FVector3f::ZeroVector, FVector3f::ZeroVector);
		}

		static FFloat3x3 Diagonal(const FVector3f& D)
		{
			return FFloat3x3(FVector3f(D.X, 0, 0), FVector3f(0, D.Y, 0), FVector3f(0, 0, D.Z));
		}

		FORCEINLINE FVector3f Mul(const FVector3f& V) const
		{
			return C[0] * V.X + C[1] * V.Y + C[2] * V.Z;
		}

		FORCEINLINE FFloat3x3 Mul(const FFloat3x3& M) const
		{
			return FFloat3x3(Mul(M.C[0]), Mul(M.C[1]), Mul(M.C[2]));
		}

		FORCEINLINE FFloat3x3 Transpose() const
		{
			return FFloat3x3(
				FVector3f(C[0].X, C[1].X, C[2].X),
				FVector3f(C[0].Y, C[1].Y, C[2].Y),
				FVector3f(C[0].Z, C[1].Z, C[2].Z));
		}

		FORCEINLINE FFloat3x3 operator+(const FFloat3x3& M) const
		{
			return FFloat3x3(C[0] + M.C[0], C[1] + M.C[1], C[2] + M.C[2]);
		}

		FORCEINLINE FFloat3x3 operator*(float S) const
		{
			return FFloat3x3(C[0] * S, C[1] * S, C[2] * S);
		}

		FORCEINLINE float Trace() const
		{
			return C[0].X + C[1].Y + C[2].Z;
		}

		FORCEINLINE float Get(int32 Col, int32 Row) const
		{
			return C[Col][Row];
		}

		FORCEINLINE void Set(int32 Col, int32 Row, float Value)
		{
			C[Col][Row] = Value;
		}
	};

	// Jacobi eigenvalue decomposition for symmetric 3x3 (port of Eigen.EVD_Jacobi)
	inline void EVDJacobi(const FFloat3x3& A, FVector3f& OutLambda, FFloat3x3& OutV)
	{
		constexpr float Epsilon = 1e-6f;
		FFloat3x3 D = A;
		OutV = FFloat3x3();
		for (int32 Sweep = 0; Sweep < 10; ++Sweep)
		{
			float MaxOff = 0.0f;
			int32 P = 0, Q = 1;
			for (int32 I = 0; I < 3; ++I)
			{
				for (int32 K = I + 1; K < 3; ++K)
				{
					const float Aik = FMath::Abs(D.Get(I, K));
					if (Aik < MaxOff)
					{
						continue;
					}
					MaxOff = Aik;
					P = I;
					Q = K;
				}
			}
			if (MaxOff < Epsilon)
			{
				break;
			}

			const float App = D.Get(P, P);
			const float Aqq = D.Get(Q, Q);
			const float Apq = D.Get(P, Q);
			const float Tau = (Aqq - App) / (2.0f * Apq);
			const float T = FMath::Sign(Tau) / (FMath::Abs(Tau) + FMath::Sqrt(1.0f + Tau * Tau));
			const float Cos = 1.0f / FMath::Sqrt(1.0f + T * T);
			const float Sin = T * Cos;

			FFloat3x3 J;
			J.Set(P, P, Cos);
			J.Set(Q, Q, Cos);
			J.Set(P, Q, -Sin);
			J.Set(Q, P, Sin);

			D = J.Transpose().Mul(D.Mul(J));
			OutV = OutV.Mul(J);
		}

		OutLambda = FVector3f(D.Get(0, 0), D.Get(1, 1), D.Get(2, 2));
	}
}
