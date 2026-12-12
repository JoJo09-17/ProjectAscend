// Slime PBF simulation core - port of Jobs_Simulation_PBF.cs (Unity Jobs -> ParallelFor)

#pragma once

#include "CoreMinimal.h"
#include "SlimeTypes.h"

class FSlimeSimulation
{
public:
	// Particle state (re-sorted by spatial hash every substep)
	TArray<SlimePBF::FParticle> Particles;
	TArray<FVector3f> Velocity;
	/** Per-particle solver time during which a hit may move independently of its controller. */
	TArray<float> HitResponseTime;

	// Spatial hash lookup: key -> [start, end) range into sorted particle arrays
	TMap<int32, FIntPoint> Lut;

	// Per-component controllers (index matches particle ID assigned by CCA)
	TArray<SlimePBF::FController> Controllers;

	// World colliders in sim space, refreshed each frame
	TArray<SlimePBF::FSimCollider> Colliders;
	TArray<SlimePBF::FSimPlane> ConvexPlanes;

	// Tunables
	float Gravity = -5.0f;
	float ViscosityStrength = 1.0f;
	float FloorY = 1.0f;
	float ColliderFriction = 0.3f;
	float CoreFraction = 0.35f;
	/** Target dome height above FloorY for the player blob (sim units). */
	float RestHeight = 3.0f;
	/** Soft ceiling Y in sim space (absolute). Set each tick from the capsule/core — ballistic ignores. */
	float BodyCeilingY = 20.0f;
	/** Soft velocity clamp (raised during F-recall so distant chunks can arrive in time). */
	float MaxParticleSpeed = 28.0f;
	/** When true, skip the infinite flat FloorY clamp so puddles can fall off ledges onto real colliders. */
	bool bDisableFlatFloorClamp = false;
	/** When true, skip world collider resolution (F-recall flies through geometry and fuses). */
	bool bSkipWorldCollision = false;
	int32 PlayerControllerIndex = 0;

	void Init(float InitialConcentration, int32 ParticleCount = SlimePBF::NumParticles);

	/** Resize scratch storage after adding particles; existing positions and velocities are retained. */
	void ResizeParticleBuffers();

	/** Reindex existing particles for reconstruction without advancing or changing their motion. */
	void RebuildSpatialLookup();

	// One PBF substep (ApplyForce -> Hash/Sort/Lut/Shuffle -> Lambda -> DeltaPos -> Collide -> Viscosity)
	void Step();

	void ComputeBounds(FVector3f& OutMin, FVector3f& OutMax) const;

	/** Mark the CoreFraction of particles closest to the centroid as core. */
	void MarkCoreParticles();

	/** World-space-ish core centroid in sim space (average of core particles). */
	FVector3f GetCoreCentroid() const;

	/** How many particles are currently ballistic (Q projectiles). */
	int32 CountBallisticParticles() const;

private:
	friend class FAscendSlimeTerrainCollisionTest;
	TArray<SlimePBF::FParticle> ParticlesTemp;
	TArray<FVector3f> PosPredict;
	TArray<FVector3f> PosOld;
	TArray<FVector3f> VelocityTemp;
	TArray<float> Lambda;
	TArray<FIntPoint> Hashes; // X = hash key, Y = source particle index
	TArray<int32> IDTemp;
	TArray<uint8> FlagsTemp;
	TArray<float> BallisticTemp;
	TArray<float> HitResponseTemp;

	void ApplyForce();
	void BuildSpatialHash();
	void ComputeLambda();
	void ComputeDeltaPos();
	void UpdateAndCollide();
	void ApplyViscosity();

	bool ResolveCollider(const SlimePBF::FSimCollider& Col, FVector3f& InOutPos, FVector3f& InOutVel) const;
};
