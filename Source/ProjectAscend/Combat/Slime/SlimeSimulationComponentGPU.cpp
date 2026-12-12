#include "SlimeSimulationComponent.h"

#include "SlimeGPUBackend.h"
#include "AscendSlimeSurfaceComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "ProceduralMeshComponent.h"

namespace
{
	TAutoConsoleVariable<int32> CVarSlimeGPU(TEXT("ascend.Slime.GPU"), 1,
		TEXT("Slime backend for newly initialized bodies: 0 CPU, 1 GPU PBF and surface."));

	FSlimeGPUController PackController(const SlimePBF::FController& C)
	{
		FSlimeGPUController Out;
		Out.CenterRadius = FVector4f(C.Center, C.Radius);
		Out.VelocityConcentration = FVector4f(C.Velocity, C.Concentration);
		Out.GripRestoreWriggle = FVector4f(C.GripRadius, C.UpwardRestore, C.WriggleAmp, C.WrigglePhase);
		Out.Spread = FVector4f(C.SpreadPush, C.MaxSpreadRadius, 0, 0);
		Out.Flags.X = (C.bIsPlayer ? SlimeController_Player : 0)
			| (C.bStrongVelocityMatch ? SlimeController_StrongVelocityMatch : 0)
			| (C.bPuddle ? SlimeController_Puddle : 0)
			| (C.bAirborne ? SlimeController_Airborne : 0)
			| (C.bGentleRecover ? SlimeController_GentleRecover : 0)
			| (C.bUnlimitedSpeed ? SlimeController_UnlimitedSpeed : 0);
		return Out;
	}
}

void USlimeSimulationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopGPU();
	Super::EndPlay(EndPlayReason);
}

void USlimeSimulationComponent::Activate(bool bReset)
{
	if (bConsumedByFusion) { return; }
	const bool bWasActive = IsActive();
	Super::Activate(bReset);
	if (!bWasActive && IsActive() && bGPUActive && GPUBackend)
	{
		// In-flight summaries predate the pause. Do not extrapolate them across
		// paused game time or replace the retained fragments on the first tick.
		GPUResumeRevision = GPURevision;
		GPUSnapshotTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		GPUBackend->SetPaused(false);
	}
}

bool USlimeSimulationComponent::InitializeGPU()
{
	GPUFallbackReason.Reset();
	if (!bUseGPU || CVarSlimeGPU.GetValueOnGameThread() == 0)
	{
		GPUFallbackReason = TEXT("CPU backend selected");
	}
	else if (!UAscendSlimeSurfaceComponent::IsGPUBackendSupported())
	{
		GPUFallbackReason = TEXT("GPU backend requires an SM6 rendering RHI");
	}
	else if (Sim.Particles.Num() == 0 || Sim.Particles.Num() > 65536)
	{
		GPUFallbackReason = TEXT("Particle count exceeds GPU allocation budget");
	}
	if (!GPUFallbackReason.IsEmpty())
	{
		if (MeshComponent) { MeshComponent->SetVisibility(true); MeshComponent->SetHiddenInGame(false); }
		return false;
	}

	GPUFragments = GetFragmentStates();
	GPUCoreExtent = 2.f;
	GPUControlledParticleCount = 0;
	for (const SlimePBF::FParticle& Particle : Sim.Particles)
	{
		if (Particle.IsCore()) { GPUCoreExtent = FMath::Max(GPUCoreExtent, (Particle.Position - CoreSimPos).Size()); }
		if (!Particle.IsBallistic() && (Particle.IsCore() || Particle.ID == ControlledComponentIndex)) { ++GPUControlledParticleCount; }
	}
	GPUSnapshotTime = GetWorld()->GetTimeSeconds();
	GPURevision = GPUCompletedRevision = GPUResumeRevision = 0;
	TArray<FSlimeGPUParticle> Particles;
	Particles.SetNum(Sim.Particles.Num());
	for (int32 Index = 0; Index < Particles.Num(); ++Index)
	{
		const SlimePBF::FParticle& P = Sim.Particles[Index];
		Particles[Index].PositionBallistic = FVector4f(P.Position, P.BallisticLife);
		Particles[Index].VelocityHitResponse = FVector4f(Sim.Velocity[Index], Sim.HitResponseTime[Index]);
		Particles[Index].Metadata = FUintVector4(uint32(P.ID), uint32(P.Flags), uint32(Index),
			(P.Flags & SlimePBF::ParticleFlag_HitFlashAnchor) ? HitFlashToken : 0u);
	}
	GPUBackend = MakeShared<FSlimeGPUBackend, ESPMode::ThreadSafe>(MoveTemp(Particles));
	GPUSurface = NewObject<UAscendSlimeSurfaceComponent>(GetOwner(),
		MakeUniqueObjectName(GetOwner(), UAscendSlimeSurfaceComponent::StaticClass(), TEXT("SlimeGPUSurface")));
	GPUSurface->SetupAttachment(GetOwner()->GetRootComponent());
	GPUSurface->SetAbsolute(true, true, true);
	GPUSurface->SetWorldTransform(FTransform::Identity);
	GPUSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GPUSurface->SetCanEverAffectNavigation(false);
	GPUSurface->SetCastShadow(bCastShadow);
	GPUSurface->bCastVolumetricTranslucentShadow = bCastShadow;
	GPUSurface->SetMaterial(0, RenderMaterialOverride ? RenderMaterialOverride.Get()
		: (SlimeMaterial ? SlimeMaterial.Get() : (MeshComponent ? MeshComponent->GetMaterial(0) : nullptr)));
	GPUSurface->BindGPUFrameSource(GPUBackend);
	GPUSurface->SetSurfaceWorldBounds(FBox(GetOwner()->GetActorLocation() - FVector(200), GetOwner()->GetActorLocation() + FVector(200)));
	GPUSurface->RegisterComponent();
	bGPUActive = true;
	GPUBackend->SetPaused(!IsActive());
	if (MeshComponent) { MeshComponent->ClearAllMeshSections(); MeshComponent->SetVisibility(false); MeshComponent->SetHiddenInGame(true); }
	TickGPU(0.f);
	return true;
}

void USlimeSimulationComponent::StopGPU()
{
	if (GPUBackend) { GPUBackend->Stop(); }
	if (GPUSurface)
	{
		GPUSurface->ClearSurface();
		GPUSurface->DestroyComponent();
		GPUSurface = nullptr;
	}
	GPUBackend.Reset();
	bGPUActive = false;
	GPUFragments.Reset();
	GPUCoreExtent = 2.f; GPUControlledParticleCount = 0;
	GPUBallisticBounds.Reset(); GPUBallisticCount = 0;
}

FString USlimeSimulationComponent::GetGPUStatistics() const
{
	const double Age = bGPUActive && GetWorld() ? FMath::Max(0.0, GetWorld()->GetTimeSeconds() - GPUSnapshotTime) : 0.0;
	int32 TerrainColliders = 0;
	for (const SlimePBF::FSimCollider& Collider : Sim.Colliders) { TerrainColliders += Collider.bSurfaceOnly ? 1 : 0; }
	return FString::Printf(TEXT("{\"active\":%s,\"submitted_revision\":%llu,\"dispatched_revision\":%llu,\"completed_revision\":%llu,\"gpu_solver_steps\":%llu,\"cpu_solver_steps\":%llu,\"particles\":%d,\"fragments\":%d,\"readback_age_seconds\":%.6f,\"overflow_flags\":%u,\"vertex_count\":%u,\"terrain_colliders\":%d,\"floor_world_z\":%.6f,\"fallback_reason\":\"%s\"}"),
		bGPUActive ? TEXT("true") : TEXT("false"), GPURevision, GPUBackend ? GPUBackend->GetDispatchedRevision() : 0,
		GPUCompletedRevision, GPUBackend ? GPUBackend->GetDispatchedSteps() : 0, CPUSolverSteps,
		GetSimulationParticleCount(), GetBlobCount(), Age, GPUBackend ? GPUBackend->GetOverflowFlags() : 0,
		GPUBackend ? GPUBackend->GetVertexCount() : 0, TerrainColliders, SimOrigin.Z, *GPUFallbackReason);
}

void USlimeSimulationComponent::QueueGPUCommand(const FSlimeGPUCommand& Command)
{
	if (GPUBackend) { GPUBackend->QueueCommand(Command); }
}

void USlimeSimulationComponent::PollGPU()
{
	FSlimeGPUBackendSnapshot Snapshot;
	if (!GPUBackend || !GPUBackend->TryGetSnapshot(Snapshot)
		|| Snapshot.Geometry.Revision <= FMath::Max(GPUCompletedRevision, GPUResumeRevision)
		|| Snapshot.Geometry.ParticleCount != uint32(MassParticleCount)) { return; }
	TArray<FSlimeFragmentState> Fragments;
	GPUBallisticCount = int32(Snapshot.Geometry.BallisticParticleCount);
	GPUBallisticBounds.Reset();
	GPUCoreExtent = 2.f; GPUControlledParticleCount = 0;
	FVector3f BoundsMin(FLT_MAX), BoundsMax(-FLT_MAX);
	const auto ToWorld = [&Snapshot](FVector3f P)
	{
		return Snapshot.SimOrigin + FVector(P.X, P.Z, P.Y - Snapshot.FloorY) * Snapshot.SimScale;
	};
	for (const FSlimeGPUVisibleFragment& Fragment : Snapshot.Geometry.Fragments)
	{
		if (Fragment.Metadata.Y == 0) { continue; }
		FSlimeFragmentState& Out = Fragments.AddDefaulted_GetRef();
		Out.Id = int32(Fragment.Metadata.X);
		Out.ParticleCount = int32(Fragment.Metadata.Y);
		Out.Center = ToWorld(FVector3f(Fragment.Body.CenterCount));
		Out.BoundsMin = ToWorld(FVector3f(Fragment.Body.BoundsMin));
		Out.BoundsMax = ToWorld(FVector3f(Fragment.Body.BoundsMax));
		if (Fragment.Body.BoundsMax.W > 0) { GPUBallisticBounds.Emplace(Out.BoundsMin, Out.BoundsMax); }
		const FVector3f V(Fragment.Body.VelocityCoreCount);
		Out.Velocity = FVector(V.X, V.Z, V.Y) * Snapshot.SimScale;
		Out.bControlled = Fragment.Metadata.X == Snapshot.Geometry.ControlledGroup;
		if (Out.bControlled)
		{
			GPUCoreExtent = FMath::Max(2.f, Fragment.Body.BoundsMin.W * Snapshot.SimScale / SimScale);
			GPUControlledParticleCount = FMath::Max(0, Out.ParticleCount - FMath::RoundToInt(Fragment.Body.BoundsMax.W));
		}
		BoundsMin = BoundsMin.ComponentMin(WorldToSim(Out.BoundsMin));
		BoundsMax = BoundsMax.ComponentMax(WorldToSim(Out.BoundsMax));
	}
	if (Fragments.Num())
	{
		Recon.MinPos = BoundsMin; Recon.MaxPos = BoundsMax;
	}
	GPUFragments = MoveTemp(Fragments);
	GPUCompletedRevision = Snapshot.Geometry.Revision;
	GPUSnapshotTime = Snapshot.WorldTime;
	// Match CPU CCA, including visible domains with no associated particle group.
	if (bFusionGathering && Snapshot.Geometry.VisibleComponentCount == 1) { bFusionGathering = false; }
	OnHitGeometryUpdated.Broadcast();
}

SlimePBF::FController USlimeSimulationComponent::BuildGPUMainController() const
{
	SlimePBF::FController Home;
	const FSlimeFragmentState* Main = nullptr;
	for (const FSlimeFragmentState& Fragment : GPUFragments) { if (Fragment.bControlled) { Main = &Fragment; break; } }
	bool bAirborne = false;
	float AirborneOffset = 0;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		bAirborne = Character->GetCharacterMovement()->IsFalling();
		AirborneOffset = FMath::Max(0.f, GetBodyRestHeight() - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() / SimScale);
	}
	const float LiveFraction = Main ? FMath::Clamp(float(GPUControlledParticleCount) / FMath::Max(MassParticleCount, 1), .35f, 1.f) : 1.f;
	const float Volume = FMath::Pow(LiveFraction, .4f);
	const float Rest = GetBodyRestHeight() * Volume;
	// Gameplay bounds include one interpolation cell beyond each threshold
	// sample. Controllers use CPU CCA sample extents, without this render padding.
	const FVector3f Extent = Main ? ((WorldToSim(Main->BoundsMax) - WorldToSim(Main->BoundsMin)) * .5f
		- FVector3f(SlimePBF::CellSize)).ComponentMax(FVector3f::ZeroVector) : FVector3f(3.f);
	Home.Radius = FMath::Max(1.f, (Extent.X + Extent.Y + Extent.Z) * .6f) * Volume;
	Home.Center = FVector3f(CoreSimPos.X, bAirborne ? CoreSimPos.Y + AirborneOffset
		: Sim.FloorY + (bSpread ? .12f : Rest * (bHopCompressed ? .75f : 1.f)), CoreSimPos.Z);
	Home.Velocity = CoreSimVel * .5f;
	Home.Concentration = GetEffectiveConcentration();
	Home.bIsPlayer = true;
	Home.bAirborne = bAirborne;
	Home.bUnlimitedSpeed = HitImpulseRemaining > 0.f;
	Home.UpwardRestore = bSpread ? 0.f : UpwardRestore;
	Home.GripRadius = FMath::Max(Home.Radius * 1.35f, GPUCoreExtent * Volume * 1.15f) + 2.5f;
	const float MoveSpeed = CoreSimVel.Size();
	Home.WriggleAmp = !bSpread && MoveSpeed > .4f ? FMath::Clamp(MoveSpeed * .12f, .15f, .55f) : 0.f;
	Home.WrigglePhase = WrigglePhase;
	if (bFusionGathering)
	{
		Home.Radius = 4.f * GetMassLinearScale();
		Home.Center.Y = bAirborne ? CoreSimPos.Y + AirborneOffset : Sim.FloorY + GetBodyRestHeight() * (bHopCompressed ? .75f : 1.f);
		float Furthest = Home.Radius;
		for (const FSlimeFragmentState& Fragment : GPUFragments)
		{
			Furthest = FMath::Max(Furthest, FVector3f::Dist(WorldToSim(Fragment.Center), Home.Center)
				+ float((Fragment.BoundsMax - Fragment.BoundsMin).Size() / (2.f * SimScale)));
		}
		Home.GripRadius = Furthest + Home.Radius * 2.f;
		Home.Concentration = FMath::Max(Home.Concentration, Concentration * 1.5f);
		Home.UpwardRestore *= .5f;
		Home.WriggleAmp = 0.f;
	}
	else if (RecallRemaining > 0.f)
	{
		Home.Center.Y = Sim.FloorY + GetBodyRestHeight();
		Home.Radius = 16.f; Home.GripRadius = 5000.f;
		Home.Concentration = RecallConcentration;
		Home.bUnlimitedSpeed = true; Home.UpwardRestore *= .5f; Home.WriggleAmp = 0;
	}
	else if (bSpread && Main)
	{
		Home.bPuddle = true;
		Home.Center.Y = Sim.FloorY + .12f;
		Home.Concentration = SpreadConcentration;
		Home.SpreadPush = SpreadPushStrength;
		Home.MaxSpreadRadius = (MaxSpreadRadiusWorld / SimScale) * Volume;
		Home.GripRadius = Home.MaxSpreadRadius + 1.f;
		Home.Radius = FMath::Max(Home.Radius * 1.2f, 6.f * Volume);
		Home.Velocity = FVector3f(CoreSimVel.X * .175f, 0, CoreSimVel.Z * .175f);
	}
	else if (!bAirborne && StunRemaining <= 0.f && Main)
	{
		const float BlobHeight = WorldToSim(Main->BoundsMax).Y - SlimePBF::CellSize * .5f - Sim.FloorY;
		const float Deficit = FMath::Clamp(1.f - BlobHeight / FMath::Max(Rest * .85f, .1f), 0.f, 1.f);
		if (Deficit > 0.f || LandingSettleRemaining > 0.f)
		{
			Home.UpwardRestore *= .2f + Deficit * .3f;
			Home.Concentration *= .95f + Deficit * .1f;
			Home.bGentleRecover = true;
		}
		else if (SpreadRecoverRemaining > 0.f)
		{
			Home.UpwardRestore *= .3f * (.55f + FMath::Clamp(SpreadRecoverRemaining / SpreadRecoverDuration, 0.f, 1.f) * .45f);
			Home.Concentration *= .85f;
			Home.bGentleRecover = true;
		}
	}
	if (!Main && !bFusionGathering && RecallRemaining <= 0.f)
	{
		Home.Radius = 10.f;
		Home.GripRadius = 28.f;
	}
	return Home;
}

void USlimeSimulationComponent::TickGPU(float DeltaTime)
{
	if (!GPUBackend) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(SlimeGPU_Gameplay);
	PollGPU();
	TimeAccumulator += DeltaTime;
	const int32 Steps = FMath::Min(FMath::FloorToInt(TimeAccumulator / SlimePBF::FixedDeltaTime), 3);
	TimeAccumulator = FMath::Min(TimeAccumulator - Steps * SlimePBF::FixedDeltaTime, SlimePBF::FixedDeltaTime);
	const float Elapsed = Steps * SlimePBF::FixedDeltaTime;
	if (Steps > 0)
	{
		const FVector PreviousOrigin = SimOrigin;
		UpdateSimFloor();
		if (!PreviousOrigin.Equals(SimOrigin))
		{
			FSlimeGPUCommand Command;
			Command.Metadata.X = uint32(ESlimeGPUCommand::Rebase);
			Command.PointRadius = FVector4f(WorldToSimVector(PreviousOrigin - SimOrigin), 0);
			QueueGPUCommand(Command);
		}
		if (RecallRemaining <= 0.f) { GatherWorldColliders(); }
		else { Sim.Colliders.Reset(); Sim.ConvexPlanes.Reset(); }
		HitImpulseRemaining = FMath::Max(0.f, HitImpulseRemaining - Elapsed);
		StunRemaining = FMath::Max(0.f, StunRemaining - Elapsed);
		SpreadRecoverRemaining = FMath::Max(0.f, SpreadRecoverRemaining - Elapsed);
		LandingSettleRemaining = FMath::Max(0.f, LandingSettleRemaining - Elapsed);
		SplitCooldownRemaining = FMath::Max(0.f, SplitCooldownRemaining - Elapsed);
		WrigglePhase += Elapsed * 7.5f;
		if (RecallRemaining > 0.f)
		{
			RecallElapsed += Elapsed;
			RecallRemaining = bRecallHeld ? .5f : FMath::Max(0.f, RecallRemaining - Elapsed);
			FSlimeGPUCommand Command;
			Command.Metadata.X = uint32(RecallElapsed >= RecallMaxTime ? ESlimeGPUCommand::RecallSnap : ESlimeGPUCommand::Recall);
			Command.PointRadius = FVector4f(CoreSimPos.X, Sim.FloorY + GetBodyRestHeight(), CoreSimPos.Z, FMath::Max(MergeRadius * 1.5f, 2.5f) * GetMassLinearScale());
			Command.DirectionStrength = FVector4f(CoreSimVel, RecallSpeed);
			const float Progress = FMath::Clamp(RecallElapsed / FMath::Max(RecallMaxTime, .01f), 0.f, 1.f);
			Command.Extra = FVector4f(FMath::Max(.05f, RecallMaxTime - RecallElapsed), GetBodyRestHeight(), Sim.FloorY, Progress * Progress * .55f * Elapsed * 8.f);
			QueueGPUCommand(Command);
			if (GPUFragments.Num() <= 1 || RecallElapsed >= RecallMaxTime) { RecallRemaining = 0.f; bRecallHeld = false; RecallElapsed = 0.f; }
		}
	}
	FSlimeGPUBackendFrame Frame;
	Frame.Simulation.SubstepCount = uint32(Steps * 2);
	Frame.Simulation.Gravity = Sim.Gravity;
	Frame.Simulation.ViscosityStrength = ViscosityStrength;
	Frame.Simulation.FloorY = Sim.FloorY;
	Frame.Simulation.BodyCeilingY = Sim.BodyCeilingY;
	Frame.Simulation.ColliderFriction = ColliderFriction;
	Frame.Simulation.MaxParticleSpeed = Sim.MaxParticleSpeed;
	Frame.Simulation.bDisableFlatFloorClamp = Sim.bDisableFlatFloorClamp;
	Frame.Simulation.bSkipWorldCollision = Sim.bSkipWorldCollision;
	Frame.Simulation.bForceAllToMain = bFusionGathering || RecallRemaining > 0.f;
	Frame.Simulation.bFusionGathering = bFusionGathering;
	Frame.Simulation.bLandingSettle = LandingSettleRemaining > 0.f;
	Frame.Simulation.Revision = ++GPURevision;
	Frame.Simulation.Controllers.Add(PackController(BuildGPUMainController()));
	SlimePBF::FController Detached;
	Detached.Concentration = Concentration * .85f;
	Detached.GripRadius = 2.2f;
	Detached.bUnlimitedSpeed = HitImpulseRemaining > 0.f;
	FSlimeGPUController DetachedGPU = PackController(Detached);
	DetachedGPU.Flags.X |= SlimeController_ParticleDriven;
	Frame.Simulation.Controllers.Add(DetachedGPU);
	for (const SlimePBF::FSimCollider& C : Sim.Colliders)
	{
		FSlimeGPUCollider& Out = Frame.Simulation.Colliders.AddDefaulted_GetRef();
		Out.CenterRadius = FVector4f(C.Center, C.Radius);
		Out.Axis0HalfHeight = FVector4f(C.Axis[0], C.HalfHeight);
		Out.Axis1 = FVector4f(C.Axis[1], 0); Out.Axis2 = FVector4f(C.Axis[2], 0);
		Out.Extent = FVector4f(C.Extent, 0);
		Out.BoundsMin = FVector4f(C.AabbMin, 0); Out.BoundsMax = FVector4f(C.AabbMax, 0);
		Out.Metadata = FUintVector4(uint32(C.Type), C.PlaneStart, C.PlaneCount, C.bSurfaceOnly ? 1u : 0u);
	}
	for (const SlimePBF::FSimPlane& P : Sim.ConvexPlanes) { Frame.Simulation.ConvexPlanes.Add(FVector4f(P.Normal, P.Distance)); }
	Frame.SimOrigin = SimOrigin; Frame.SimScale = SimScale;
	Frame.Threshold = Threshold; Frame.bAnisotropic = bUseAnisotropic;
	Frame.MinFragmentCells = uint32(FMath::Max(MinFragmentCells, 1));
	Frame.CorePosition = CoreSimPos;
	Frame.bFlipWinding = bFlipWinding; Frame.WorldTime = GetWorld()->GetTimeSeconds();
	GPUBackend->Submit(MoveTemp(Frame));
	FBox Bounds(ForceInit);
	Bounds += GetOwner()->GetActorLocation() - FVector(150.f * GetMassLinearScale());
	Bounds += GetOwner()->GetActorLocation() + FVector(150.f * GetMassLinearScale());
	for (const FSlimeFragmentState& Fragment : GetFragmentStates())
	{
		Bounds += Fragment.BoundsMin - FVector(50); Bounds += Fragment.BoundsMax + FVector(50);
	}
	if (GPUSurface) { GPUSurface->SetSurfaceWorldBounds(Bounds); }
	OnHitGeometryUpdated.Broadcast();
}

bool USlimeSimulationComponent::AbsorbGPU(USlimeSimulationComponent* Other, float CombinedScale)
{
	if (!bGPUActive || !Other->bGPUActive || !GPUBackend || !Other->GPUBackend) { return false; }
	// Seal pre-fusion attack/rebase commands in the source coordinate frames.
	TickGPU(0.f); Other->TickGPU(0.f);
	const FVector CoreWorld = SimToWorld(CoreSimPos);
	const float OwnRatio = SimScale / CombinedScale;
	const float DonorRatio = Other->SimScale / CombinedScale;
	const FVector3f OwnOffset(0, Sim.FloorY * (1.f - OwnRatio), 0);
	const FVector Relative = (Other->SimOrigin - SimOrigin) / CombinedScale;
	const FVector3f DonorOffset(Relative.X, Relative.Z + Sim.FloorY - Other->Sim.FloorY * DonorRatio, Relative.Y);
	if (!GPUBackend->QueueAbsorb(Other->GPUBackend, OwnRatio, OwnOffset, DonorRatio, DonorOffset)) { return false; }
	MassParticleCount += Other->MassParticleCount;
	SimScale = CombinedScale;
	GPUCoreExtent *= OwnRatio;
	CoreSimPos = WorldToSim(CoreWorld); CoreSimVel *= OwnRatio;
	GPUFragments.Append(Other->GetFragmentStates());
	StunRemaining = SpreadRecoverRemaining = LandingSettleRemaining = RecallRemaining = RecallElapsed = 0.f;
	bWasSplit = bRecallHeld = bSpread = bHopCompressed = false;
	bFusionGathering = true;
	Sim.RestHeight = GetBodyRestHeight();
	Sim.BodyCeilingY = CoreSimPos.Y + MaxBodyHeightWorld * GetMassLinearScale() / SimScale;
	Sim.bSkipWorldCollision = false;
	SplitCooldownRemaining = FMath::Max(SplitCooldownRemaining, Other->SplitCooldownRemaining);
	HitImpulseRemaining = FMath::Max(HitImpulseRemaining, Other->HitImpulseRemaining);
	Other->Deactivate();
	Other->StopGPU(); // A consumed donor disappears; an ordinary deactivation freezes its surface.
	Other->bConsumedByFusion = true; Other->bSimulationInitialized = false;
	Other->MassParticleCount = 0;
	Other->Sim = FSlimeSimulation(); Other->Recon = FSlimeReconstruction(); Other->Effects = FSlimeEffects();
	if (Other->MeshComponent) { Other->MeshComponent->ClearAllMeshSections(); }
	TickGPU(0.f);
	return true;
}
