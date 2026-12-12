#include "SlimeSimulationComponent.h"
#include "SlimeGPUBackend.h"
#include "AscendSlimeSurfaceComponent.h"

#include "Async/ParallelFor.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ConvexElem.h"
#include "ProceduralMeshComponent.h"

using namespace SlimePBF;

namespace SlimeSimulationComponentPrivate
{
	constexpr int32 PhysicsSubsteps = 2;
	constexpr double TerrainCellSize = 256.0;

	struct FTerrainTriangle
	{
		FVector Vertices[3];
		FVector Normal;
		FBox Bounds{ForceInit};
	};

	struct FTerrainCache
	{
		FGuid BodyGuid;
		FTransform Transform;
		FBox LocalBounds{ForceInit};
		int32 Sections = 0;
		TArray<FTerrainTriangle> Triangles;
		TMap<FIntPoint, TArray<int32>> Cells;
	};

	FIntPoint TerrainCell(const FVector& Position)
	{
		return FIntPoint(FMath::FloorToInt(Position.X / TerrainCellSize), FMath::FloorToInt(Position.Y / TerrainCellSize));
	}

	// Shared between slimes standing on the same island. Weak keys never retain
	// an old PIE world; dead entries are reclaimed when a new terrain is seen.
	TMap<TWeakObjectPtr<UProceduralMeshComponent>, FTerrainCache>& TerrainCaches()
	{
		static TMap<TWeakObjectPtr<UProceduralMeshComponent>, FTerrainCache> Caches;
		return Caches;
	}

	FTerrainCache& GetTerrainCache(UProceduralMeshComponent& Mesh, bool& bRebuilt)
	{
		check(IsInGameThread());
		auto& Caches = TerrainCaches();
		const TWeakObjectPtr<UProceduralMeshComponent> Key(&Mesh);
		if (!Caches.Contains(Key))
		{
			for (auto It = Caches.CreateIterator(); It; ++It) { if (!It.Key().IsValid()) { It.RemoveCurrent(); } }
		}
		FTerrainCache& Cache = Caches.FindOrAdd(Key);
		const FTransform Transform = Mesh.GetComponentTransform();
		const FBox Bounds = Mesh.GetLocalBounds().GetBox();
		const FGuid Guid = Mesh.GetBodySetup()->BodySetupGuid;
		bRebuilt = Cache.BodyGuid != Guid || !Cache.Transform.Equals(Transform)
			|| Cache.Sections != Mesh.GetNumSections() || !Cache.LocalBounds.Equals(Bounds);
		if (!bRebuilt) { return Cache; }
		Cache = FTerrainCache();
		Cache.BodyGuid = Guid; Cache.Transform = Transform; Cache.LocalBounds = Bounds; Cache.Sections = Mesh.GetNumSections();
		for (int32 SectionIndex = 0; SectionIndex < Mesh.GetNumSections(); ++SectionIndex)
		{
			const FProcMeshSection* Section = Mesh.GetProcMeshSection(SectionIndex);
			if (!Section || !Section->bEnableCollision) { continue; }
			for (int32 Index = 0; Index + 2 < Section->ProcIndexBuffer.Num(); Index += 3)
			{
				FTerrainTriangle Triangle;
				bool bValid = true;
				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					const uint32 VertexIndex = Section->ProcIndexBuffer[Index + Corner];
					if (!Section->ProcVertexBuffer.IsValidIndex(VertexIndex)) { bValid = false; break; }
					Triangle.Vertices[Corner] = Transform.TransformPosition(Section->ProcVertexBuffer[VertexIndex].Position);
					Triangle.Bounds += Triangle.Vertices[Corner];
				}
				if (!bValid) { continue; }
				Triangle.Normal = FVector::CrossProduct(Triangle.Vertices[1] - Triangle.Vertices[0], Triangle.Vertices[2] - Triangle.Vertices[0]).GetSafeNormal();
				// Procedural rendering/collision winding can be reversed. These
				// patches represent upward terrain, never vertical walls/ceilings.
				if (Triangle.Normal.Z < 0.) { Triangle.Normal *= -1.; }
				if (Triangle.Normal.Z < .1) { continue; }
				const int32 TriangleIndex = Cache.Triangles.Add(Triangle);
				const FIntPoint Min = TerrainCell(Triangle.Bounds.Min), Max = TerrainCell(Triangle.Bounds.Max);
				for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
				for (int32 X = Min.X; X <= Max.X; ++X) { Cache.Cells.FindOrAdd(FIntPoint(X, Y)).Add(TriangleIndex); }
			}
		}
		return Cache;
	}
}

USlimeSimulationComponent::USlimeSimulationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	bAutoActivate = true;
}

void USlimeSimulationComponent::SetRenderComponents(UProceduralMeshComponent* InMesh)
{
	MeshComponent = InMesh;
}

UMeshComponent* USlimeSimulationComponent::GetRenderedSurface() const
{
	return bGPUActive && GPUSurface ? static_cast<UMeshComponent*>(GPUSurface.Get()) : MeshComponent.Get();
}

void USlimeSimulationComponent::SetRenderMaterialOverride(UMaterialInterface* Material)
{
	RenderMaterialOverride = Material;
	ApplyRenderMaterials();
}

int32 USlimeSimulationComponent::SelectHitFlashTarget(FVector WorldPoint, float WorldRadius)
{
	if (!bSimulationInitialized || !IsActive() || WorldPoint.ContainsNaN() || !FMath::IsFinite(WorldRadius) || WorldRadius <= 0.f) { return 0; }
	// Keep every integer exact even on material paths using half-precision UVs.
	HitFlashToken = HitFlashToken % 1023u + 1u;
	if (bGPUActive)
	{
		FSlimeGPUCommand Command;
		Command.Metadata = FUintVector4(uint32(ESlimeGPUCommand::SelectHitFlash), MAX_uint32, HitFlashToken, 0);
		Command.PointRadius = FVector4f(WorldToSim(WorldPoint), WorldRadius / SimScale);
		QueueGPUCommand(Command);
		return int32(HitFlashToken);
	}
	int32 Selected = INDEX_NONE;
	float Best = FMath::Square(WorldRadius);
	for (const FSlimeFragmentState& Fragment : GetFragmentStates())
	{
		const float Distance = FBox(Fragment.BoundsMin, Fragment.BoundsMax).ComputeSquaredDistanceToPoint(WorldPoint);
		if (Distance <= Best) { Best = Distance; Selected = Fragment.Id; }
	}
	bool bMarked = false;
	for (FParticle& Particle : Sim.Particles)
	{
		Particle.Flags &= ~(ParticleFlag_HitFlashAnchor | ParticleFlag_HitFlashFollowsMain);
		if (!bMarked && Selected != INDEX_NONE && Particle.ID == Selected)
		{
			Particle.Flags |= ParticleFlag_HitFlashAnchor;
			if (Selected == ControlledComponentIndex) { Particle.Flags |= ParticleFlag_HitFlashFollowsMain; }
			bMarked = true;
		}
	}
	return int32(HitFlashToken);
}

void USlimeSimulationComponent::ApplyRenderMaterials()
{
	if (!SlimeMaterial)
	{
		SlimeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Slime/M_Slime.M_Slime"));
	}
	if (!SlimeMaterial)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
			Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.7f, 0.25f));
			SlimeMaterial = Mid;
		}
	}
	UMaterialInterface* RenderMaterial = RenderMaterialOverride ? RenderMaterialOverride.Get() : SlimeMaterial.Get();
	if (MeshComponent && RenderMaterial)
	{
		MeshComponent->SetMaterial(0, RenderMaterial);
	}
	if (GPUSurface && RenderMaterial) { GPUSurface->SetMaterial(0, RenderMaterial); }
}

void USlimeSimulationComponent::BeginPlay()
{
	Super::BeginPlay();
	SimScale = FMath::Max(SimScale, 1.0f);
	InitialSimScale = SimScale;
	MassParticleCount = FMath::Clamp(InitialParticleCount, 128, 8192);

	if (!GetOwner() || !GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		Deactivate();
		return;
	}
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			AddTickPrerequisiteComponent(Movement);
		}
	}

	ResetSimulationToInitial();
	ApplyRenderMaterials();

	if (MeshComponent)
	{
		MeshComponent->SetCastShadow(bCastShadow);
		MeshComponent->bCastVolumetricTranslucentShadow = bCastShadow;
		MeshComponent->SetMobility(EComponentMobility::Movable);
	}
}

void USlimeSimulationComponent::Deactivate()
{
	if (bGPUActive && IsActive())
	{
		GPUFragments = GetFragmentStates();
		GPUSnapshotTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		GPUBackend->SetPaused(true);
	}
	Super::Deactivate();
	TimeAccumulator = 0.0f;
	CoreSimVel = FVector3f::ZeroVector;
	HitImpulseRemaining = 0.0f;
	for (float& Response : Sim.HitResponseTime) { Response = 0.0f; }
	bHopCompressed = false;
	OnHitGeometryUpdated.Broadcast();
}

// ---------------- Space conversion ----------------
// Sim (x, y-up, z) -> World (x, z, y) * SimScale + SimOrigin ; sim floor plane (y = FloorY) maps to SimOrigin.Z

FVector USlimeSimulationComponent::SimToWorld(const FVector3f& SimPos) const
{
	return SimOrigin + FVector(SimPos.X * SimScale, SimPos.Z * SimScale, (SimPos.Y - Sim.FloorY) * SimScale);
}

FVector3f USlimeSimulationComponent::WorldToSim(const FVector& World) const
{
	const FVector Rel = (World - SimOrigin) / SimScale;
	return FVector3f(Rel.X, Rel.Z + Sim.FloorY, Rel.Y);
}

FVector3f USlimeSimulationComponent::WorldToSimVector(const FVector& World) const
{
	return FVector3f(World.X, World.Z, World.Y) / SimScale;
}

FVector3f USlimeSimulationComponent::WorldToSimDirection(const FVector& WorldDir) const
{
	return FVector3f(WorldDir.X, WorldDir.Z, WorldDir.Y).GetSafeNormal();
}

// ---------------- Runtime API ----------------

void USlimeSimulationComponent::SetCoreState(const FVector& WorldPos, const FVector& WorldVelocity)
{
	CoreSimPos = WorldToSim(WorldPos);
	CoreSimVel = WorldToSimVector(WorldVelocity);
}

TArray<FSlimeFragmentState> USlimeSimulationComponent::GetFragmentStates() const
{
	if (bGPUActive)
	{
		TArray<FSlimeFragmentState> Predicted = GPUFragments;
		const float Age = IsActive() && GetWorld() ? FMath::Clamp(float(GetWorld()->GetTimeSeconds() - GPUSnapshotTime), 0.f, .12f) : 0.f;
		for (FSlimeFragmentState& Fragment : Predicted)
		{
			// Each legacy game step advances two solver steps. Predict every fragment
			// using its own momentum, never the owning character's displacement.
			const FVector Offset = Fragment.Velocity * (Age * 2.f);
			Fragment.Center += Offset;
			Fragment.BoundsMin += Offset;
			Fragment.BoundsMax += Offset;
		}
		return Predicted;
	}
	TArray<FSlimeFragmentState> States;
	States.SetNum(Effects.Components.Num());
	TArray<int32> VisibleCoreCounts;
	VisibleCoreCounts.SetNumZeroed(States.Num());
	for (int32 Index = 0; Index < States.Num(); ++Index)
	{
		FSlimeFragmentState& State = States[Index];
		const FComponentBlob& Blob = Effects.Components[Index];
		State.Id = Index;
		// CCA stores sample coordinates + .5, while marching cubes interpolates
		// at the integer samples. Include each adjacent interpolation cell so
		// the bounds conservatively contain the complete visible isosurface.
		State.BoundsMin = SimToWorld(Recon.MinPos + (Blob.BoundsMin - FVector3f(1.5f)) * CellSize);
		State.BoundsMax = SimToWorld(Recon.MinPos + (Blob.BoundsMax + FVector3f(.5f)) * CellSize);
	}
	for (int32 Index = 0; Index < Sim.Particles.Num(); ++Index)
	{
		const FParticle& Particle = Sim.Particles[Index];
		const int32 VisibleId = Effects.FindVisibleComponentAtPosition(Particle.Position, Recon);
		if (!States.IsValidIndex(VisibleId)) { continue; }
		FSlimeFragmentState& State = States[VisibleId];
		if (Particle.IsCore() && !Particle.IsBallistic()) { ++VisibleCoreCounts[VisibleId]; }
		++State.ParticleCount;
		State.Center += SimToWorld(Particle.Position);
		const FVector3f Velocity = Sim.Velocity[Index];
		State.Velocity += FVector(Velocity.X, Velocity.Z, Velocity.Y) * SimScale;
	}
	int32 VisibleControlledId = ControlledComponentIndex;
	int32 MostCoreParticles = 0;
	for (int32 Index = 0; Index < VisibleCoreCounts.Num(); ++Index)
	{
		if (VisibleCoreCounts[Index] > MostCoreParticles)
		{
			VisibleControlledId = Index;
			MostCoreParticles = VisibleCoreCounts[Index];
		}
	}
	States.RemoveAll([](const FSlimeFragmentState& State) { return State.ParticleCount == 0; });
	for (FSlimeFragmentState& State : States)
	{
		State.bControlled = State.Id == VisibleControlledId;
		State.Center /= State.ParticleCount;
		State.Velocity /= State.ParticleCount;
	}
	return States;
}

void USlimeSimulationComponent::GetHitProxyWorldBounds(TArray<FBox>& OutBounds) const
{
	OutBounds.Reset();
	if (!IsActive() || !bSimulationInitialized) { return; }
	for (const FSlimeFragmentState& State : GetFragmentStates())
	{
		const float Age = bGPUActive && GetWorld() ? FMath::Clamp(float(GetWorld()->GetTimeSeconds() - GPUSnapshotTime), 0.f, .12f) : 0.f;
		const float Padding = bGPUActive ? 2.f + Age * 30.f : 0.f;
		OutBounds.Emplace(State.BoundsMin - FVector(Padding), State.BoundsMax + FVector(Padding));
	}
}

bool USlimeSimulationComponent::ResolveHitPoint(const FVector& WorldPoint, FVector& OutPoint) const
{
	if (!IsActive() || !bSimulationInitialized || WorldPoint.ContainsNaN()) { return false; }
	double BestDistance = TNumericLimits<double>::Max();
	bool bFound = false;
	for (const FSlimeFragmentState& State : GetFragmentStates())
	{
		const FBox Bounds(State.BoundsMin, State.BoundsMax);
		const double Distance = FVector::DistSquared(WorldPoint, Bounds.GetClosestPointTo(WorldPoint));
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			OutPoint = State.Center;
			bFound = true;
		}
	}
	return bFound;
}

float USlimeSimulationComponent::GetMassLinearScale() const
{
	return FMath::Pow(static_cast<float>(MassParticleCount) / SlimePBF::NumParticles, 1.0f / 3.0f);
}

float USlimeSimulationComponent::GetBodyRestHeight() const
{
	return RestHeight * GetMassLinearScale();
}

float USlimeSimulationComponent::GetSimulationVolumeScale() const
{
	const float RelativeMassScale = FMath::Pow(float(MassParticleCount) / FMath::Clamp(InitialParticleCount, 128, 8192), 1.f / 3.f);
	return RelativeMassScale * SimScale / FMath::Max(InitialSimScale > 0.0f ? InitialSimScale : SimScale, 1.0f);
}

bool USlimeSimulationComponent::AbsorbSimulation(USlimeSimulationComponent* Other)
{
	UWorld* World = GetWorld();
	if (!IsValid(Other) || Other == this || !World || Other->GetWorld() != World
		|| !GetOwner() || !Other->GetOwner() || bConsumedByFusion || Other->bConsumedByFusion
		|| GetOwner()->IsActorBeingDestroyed() || Other->GetOwner()->IsActorBeingDestroyed()
		|| !FMath::IsFinite(SimScale) || !FMath::IsFinite(Other->SimScale)
		|| SimScale <= 0.0f || Other->SimScale <= 0.0f)
	{
		return false;
	}
	const bool bServerOnly = World->GetNetMode() == NM_DedicatedServer;
	if (bServerOnly && (!HasBegunPlay() || !Other->HasBegunPlay())) { return false; }
	if (!bServerOnly && (!IsActive() || !Other->IsActive() || !bSimulationInitialized || !Other->bSimulationInitialized))
	{
		return false;
	}
	const int32 OwnCount = bServerOnly || bGPUActive ? MassParticleCount : Sim.Particles.Num();
	const int32 OtherCount = bServerOnly || Other->bGPUActive ? Other->MassParticleCount : Other->Sim.Particles.Num();
	const int64 CombinedCount = static_cast<int64>(OwnCount) + OtherCount;
	// Each isolated particle can allocate eight blocks, with 64 marching cells
	// and at most 15 triangle vertices per cell. Protect int32 array arithmetic;
	// normal encounter budgets are configured separately, without downsampling.
	constexpr int64 MaxRepresentableParticles = MAX_int32 / (8 * SlimePBF::BlockCells * 15);
	if (OwnCount <= 0 || OtherCount <= 0 || CombinedCount > MaxRepresentableParticles
		|| (MaxFusionParticles > 0 && CombinedCount > MaxFusionParticles)
		|| (!bServerOnly && !bGPUActive && !Other->bGPUActive && (Sim.Velocity.Num() != OwnCount || Other->Sim.Velocity.Num() != OtherCount
			|| Sim.HitResponseTime.Num() != OwnCount || Other->Sim.HitResponseTime.Num() != OtherCount)))
	{
		return false;
	}
	const double OwnScale = SimScale;
	const double DonorScale = Other->SimScale;
	const float CombinedScale = static_cast<float>(FMath::Pow(
		(OwnCount * OwnScale * OwnScale * OwnScale + OtherCount * DonorScale * DonorScale * DonorScale) / CombinedCount,
		1.0 / 3.0));
	if (!FMath::IsFinite(CombinedScale) || CombinedScale <= 0.0f)
	{
		return false;
	}
	if (bGPUActive || Other->bGPUActive) { return AbsorbGPU(Other, CombinedScale); }

	TArray<FParticle> CombinedParticles;
	TArray<FVector3f> CombinedVelocities;
	TArray<float> CombinedHitResponses;
	if (!bServerOnly)
	{
		CombinedParticles.Reserve(static_cast<int32>(CombinedCount));
		CombinedVelocities.Reserve(static_cast<int32>(CombinedCount));
		CombinedHitResponses.Reserve(static_cast<int32>(CombinedCount));
		for (const USlimeSimulationComponent* Source : {this, Other})
		{
			for (int32 Index = 0; Index < Source->Sim.Particles.Num(); ++Index)
			{
				FParticle Particle = Source->Sim.Particles[Index];
				const FVector Relative = (Source->SimToWorld(Particle.Position) - SimOrigin) / CombinedScale;
				Particle.Position = FVector3f(Relative.X, Relative.Z + Sim.FloorY, Relative.Y);
				const FVector3f Velocity = Source->Sim.Velocity[Index] * (Source->SimScale / CombinedScale);
				if (Particle.Position.ContainsNaN() || Velocity.ContainsNaN()) { return false; }
				Particle.ID = 0;
				Particle.BallisticLife = 0.0f;
				Particle.Flags &= ~(ParticleFlag_HitFlashAnchor | ParticleFlag_HitFlashFollowsMain);
				CombinedParticles.Add(Particle);
				CombinedVelocities.Add(Velocity);
				CombinedHitResponses.Add(Source->Sim.HitResponseTime[Index]);
			}
		}
	}

	const FVector CoreWorld = SimToWorld(CoreSimPos);
	const FVector3f PreviousCoreVelocity = CoreSimVel;
	if (InitialSimScale <= 0.0f) { InitialSimScale = SimScale; }
	MassParticleCount = static_cast<int32>(CombinedCount);
	SimScale = CombinedScale;
	CoreSimPos = WorldToSim(CoreWorld);
	CoreSimVel = PreviousCoreVelocity * static_cast<float>(OwnScale / CombinedScale);
	if (!bServerOnly)
	{
		Sim.Particles = MoveTemp(CombinedParticles);
		Sim.Velocity = MoveTemp(CombinedVelocities);
		Sim.HitResponseTime = MoveTemp(CombinedHitResponses);
		Sim.ResizeParticleBuffers();
		Sim.MarkCoreParticles();
		Sim.RebuildSpatialLookup();
		Sim.Colliders.Reset();
		Sim.ConvexPlanes.Reset();
		Sim.RestHeight = GetBodyRestHeight();
		Sim.BodyCeilingY = CoreSimPos.Y + MaxBodyHeightWorld * GetMassLinearScale() / SimScale;
		Sim.bSkipWorldCollision = false;
		StunRemaining = 0.0f;
		SpreadRecoverRemaining = 0.0f;
		LandingSettleRemaining = 0.0f;
		RecallRemaining = 0.0f;
		RecallElapsed = 0.0f;
		SplitElapsed = 0.0f;
		SplitCooldownRemaining = FMath::Max(SplitCooldownRemaining, Other->SplitCooldownRemaining);
		HitImpulseRemaining = FMath::Max(HitImpulseRemaining, Other->HitImpulseRemaining);
		bWasSplit = false;
		bRecallHeld = false;
		bSpread = false;
		bHopCompressed = false;
		bFusionGathering = true;
		Effects.Init();
		Recon.Reconstruct(Sim, bUseAnisotropic);
		Effects.FindConnectedComponents(Recon, Threshold);
		UpdateParticleOwnership();
		BuildControllers();
		UpdateSurfaceMesh();
	}

	Other->Deactivate();
	Other->bConsumedByFusion = true;
	Other->bSimulationInitialized = false;
	Other->MassParticleCount = 0;
	Other->Sim = FSlimeSimulation();
	Other->Recon = FSlimeReconstruction();
	Other->Effects = FSlimeEffects();
	if (Other->MeshComponent) { Other->MeshComponent->ClearAllMeshSections(); }
	return true;
}

void USlimeSimulationComponent::RequestMerge()
{
	SetRecalling(true);
}

void USlimeSimulationComponent::SetRecalling(bool bInRecall)
{
	if (bInRecall)
	{
		// Already one body — do nothing. Re-snapping a complete slime is what
		// made "fragments fall from the sky" while holding F.
		if (!HasFragmentsToAbsorb())
		{
			bRecallHeld = false;
			RecallRemaining = 0.0f;
			RecallElapsed = 0.0f;
			return;
		}
		if (!bRecallHeld)
		{
			RecallElapsed = 0.0f;
			for (FParticle& P : Sim.Particles)
			{
				P.BallisticLife = 0.0f;
			}
		}
		bRecallHeld = true;
		bSpread = false;
		SpreadRecoverRemaining = 0.0f;
		RecallRemaining = FMath::Max(RecallRemaining, 0.35f);
	}
	else
	{
		bRecallHeld = false;
		RecallRemaining = 0.0f;
		RecallElapsed = 0.0f;
	}
}

void USlimeSimulationComponent::SetSpread(bool bInSpread)
{
	if (bGPUActive && bInSpread != bSpread)
	{
		FSlimeGPUCommand Command;
		Command.Metadata.X = uint32(bInSpread ? ESlimeGPUCommand::SpreadEnter : ESlimeGPUCommand::SpreadExit);
		Command.PointRadius = FVector4f(CoreSimPos, MaxSpreadRadiusWorld / SimScale);
		QueueGPUCommand(Command);
		SpreadRecoverRemaining = bInSpread ? 0.f : SpreadRecoverDuration;
		if (!bInSpread) { StunRemaining = 0.f; }
		bSpread = bInSpread;
		return;
	}
	if (bInSpread && !bSpread)
	{
		// Gentle flatten: kill upward motion and give a soft radial nudge (no explosive splat)
		const float MaxR = MaxSpreadRadiusWorld / SimScale;
		for (int32 I = 0; I < Sim.Particles.Num(); ++I)
		{
			if (Sim.Particles[I].ID != ControlledComponentIndex || Sim.Particles[I].IsBallistic() || Sim.HitResponseTime[I] > 0.0f) { continue; }
			FVector3f& Vel = Sim.Velocity[I];
			Vel.Y = FMath::Min(Vel.Y, 0.0f) * 0.35f;
			const FParticle& P = Sim.Particles[I];
			FVector3f Radial(P.Position.X - CoreSimPos.X, 0.0f, P.Position.Z - CoreSimPos.Z);
			const float RadLen = Radial.Length();
			if (RadLen > 1e-3f && RadLen < MaxR)
			{
				const float Scale = P.IsCore() ? 0.2f : 0.7f;
				Vel += (Radial / RadLen) * (2.2f * Scale);
			}
		}
		SpreadRecoverRemaining = 0.0f;
	}
	else if (!bInSpread && bSpread)
	{
		// Soft reform: damp any leftover outward / upward spray so release isn't an explosion
		for (int32 I = 0; I < Sim.Particles.Num(); ++I)
		{
			if (Sim.Particles[I].ID != ControlledComponentIndex || Sim.Particles[I].IsBallistic() || Sim.HitResponseTime[I] > 0.0f) { continue; }
			FVector3f& Vel = Sim.Velocity[I];
			Vel.Y = FMath::Clamp(Vel.Y, -4.0f, 0.8f);
			Vel.X *= 0.55f;
			Vel.Z *= 0.55f;
		}
		SpreadRecoverRemaining = SpreadRecoverDuration;
		StunRemaining = 0.0f; // don't blank cohesion during reform
	}
	bSpread = bInSpread;
}

void USlimeSimulationComponent::ApplyLandingSquash(float WorldImpactSpeed)
{
	if (WorldImpactSpeed < LandingSquashMinSpeed)
	{
		return;
	}
	const float SimImpact = WorldImpactSpeed / SimScale;
	// Soft-body pancake: flatten in place. No cohesion stun, no upward rebound spray.
	const float Push = FMath::Min(SimImpact * LandingSquashStrength, 1.8f);
	StunRemaining = 0.0f;
	LandingSettleRemaining = FMath::Max(LandingSettleRemaining, LandingSettleDuration);
	if (bGPUActive)
	{
		FSlimeGPUCommand Command;
		Command.Metadata.X = uint32(ESlimeGPUCommand::Landing);
		Command.PointRadius = FVector4f(CoreSimPos, GetBodyRestHeight());
		Command.DirectionStrength.W = Push;
		Command.Extra = FVector4f(Sim.FloorY, 0, 0, 0);
		QueueGPUCommand(Command);
		return;
	}
	// Do NOT arm SpreadRecoverRemaining here — that path was boosting restore after settle ended

	for (int32 I = 0; I < Sim.Particles.Num(); ++I)
	{
		if (Sim.Particles[I].IsBallistic() || Sim.Particles[I].ID != ControlledComponentIndex || Sim.HitResponseTime[I] > 0.0f)
		{
			continue;
		}
		const FParticle& P = Sim.Particles[I];
		FVector3f Radial(P.Position.X - CoreSimPos.X, 0.0f, P.Position.Z - CoreSimPos.Z);
		const float RadLen = Radial.Length();
		const FVector3f RadialDir = RadLen > 1e-3f ? Radial / RadLen : FVector3f::ZeroVector;
		const float HeightAboveFloor = FMath::Max(P.Position.Y - Sim.FloorY, 0.0f);
		const float HighBias = FMath::Clamp(HeightAboveFloor / FMath::Max(GetBodyRestHeight(), 0.1f), 0.0f, 1.0f);
		const float Scale = P.IsCore() ? 0.15f : 0.55f;
		// Only a whisper of outward flow on the upper mass; never launch droplets
		Sim.Velocity[I] += RadialDir * (Push * HighBias * Scale);
		Sim.Velocity[I].X *= 0.85f;
		Sim.Velocity[I].Z *= 0.85f;
		// Kill all upward motion — soft body settles, it does not splash
		Sim.Velocity[I].Y = FMath::Min(Sim.Velocity[I].Y, 0.0f) * 0.2f - 0.35f * HighBias;
	}
}

bool USlimeSimulationComponent::CanSplit() const
{
	// Chain splitting allowed: keep cutting until we hit the piece budget; F recalls.
	return bSimulationInitialized && IsActive() && GetOwner()
		&& SplitCooldownRemaining <= 0.0f
		&& GetBlobCount() < MaxSplitPieces
		&& RecallRemaining <= 0.0f;
}

bool USlimeSimulationComponent::CanLaunch() const
{
	return bSimulationInitialized && IsActive()
		&& GetBlobCount() < MaxSplitPieces && RecallRemaining <= 0.0f;
}

bool USlimeSimulationComponent::LaunchChunk(const FVector& WorldVelocity, float Fraction)
{
	if (!CanLaunch() || WorldVelocity.IsNearlyZero())
	{
		return false;
	}
	if (bGPUActive)
	{
		FSlimeGPUCommand Command;
		Command.Metadata.X = uint32(ESlimeGPUCommand::Launch);
		Command.PointRadius = FVector4f(CoreSimPos.X, Sim.FloorY + GetBodyRestHeight() * .5f, CoreSimPos.Z, 0);
		Command.DirectionStrength = FVector4f(WorldToSimDirection(WorldVelocity), WorldVelocity.Size() / SimScale * .5f);
		Command.Extra = FVector4f(6.f, 9.f, 1.5f, FMath::Clamp(Fraction, 0.f, 1.f));
		QueueGPUCommand(Command);
		SplitCooldownRemaining = FMath::Max(SplitCooldownRemaining, .35f);
		bWasSplit = true;
		return true;
	}

	// Candidates: non-core, non-ballistic particles of the controlled blob
	TArray<int32> Candidates;
	Candidates.Reserve(Sim.Particles.Num());
	for (int32 I = 0; I < Sim.Particles.Num(); ++I)
	{
		const FParticle& P = Sim.Particles[I];
		if (!P.IsCore() && !P.IsBallistic() && P.ID == ControlledComponentIndex)
		{
			Candidates.Add(I);
		}
	}

	const int32 Take = FMath::Clamp(FMath::RoundToInt(Candidates.Num() * Fraction), 24, Candidates.Num());
	if (Candidates.Num() - Take < 60)
	{
		return false; // keep enough body to stay controllable
	}

	const FVector3f DirSim = WorldToSimDirection(WorldVelocity.GetSafeNormal());
	Candidates.Sort([this, DirSim](int32 A, int32 B)
	{
		return FVector3f::DotProduct(Sim.Particles[A].Position, DirSim)
			> FVector3f::DotProduct(Sim.Particles[B].Position, DirSim);
	});

	const FVector3f SimVel = WorldToSimVector(WorldVelocity) * 0.5f;
	const FVector3f BodyCenter(CoreSimPos.X, Sim.FloorY + GetBodyRestHeight() * 0.5f, CoreSimPos.Z);
	// Push well clear of the body so the remaining dome visibly shrinks
	const float Detach = 9.0f;
	constexpr float BallisticSeconds = 6.0f;
	for (int32 K = 0; K < Take; ++K)
	{
		const int32 Idx = Candidates[K];
		Sim.Velocity[Idx] = SimVel;
		Sim.Particles[Idx].Position += DirSim * Detach;
		// Also bias away from body center so density connectivity breaks immediately
		FVector3f Away = Sim.Particles[Idx].Position - BodyCenter;
		Away.Y = FMath::Max(Away.Y, 0.0f);
		if (Away.Normalize())
		{
			Sim.Particles[Idx].Position += Away * 1.5f;
		}
		Sim.Particles[Idx].BallisticLife = BallisticSeconds;
		Sim.Particles[Idx].ID = -1;
	}

	SplitCooldownRemaining = FMath::Max(SplitCooldownRemaining, 0.35f);
	bWasSplit = true;
	return true;
}

int32 USlimeSimulationComponent::GetBallisticParticleCount() const
{
	if (bGPUActive) { return GPUBallisticCount; }
	return Sim.CountBallisticParticles();
}

bool USlimeSimulationComponent::HasBallisticInSphere(FVector WorldCenter, float WorldRadius) const
{
	if (bGPUActive)
	{
		for (const FBox& Box : GPUBallisticBounds)
		{
			if (FVector::DistSquared(Box.GetClosestPointTo(WorldCenter), WorldCenter) <= FMath::Square(WorldRadius)) { return true; }
		}
		return false;
	}
	const FVector3f Center = WorldToSim(WorldCenter);
	const float R2 = FMath::Square(FMath::Max(WorldRadius, 1.0f) / SimScale);
	for (const FParticle& P : Sim.Particles)
	{
		if (P.IsBallistic() && (P.Position - Center).SquaredLength() <= R2)
		{
			return true;
		}
	}
	return false;
}

int32 USlimeSimulationComponent::ConsumeBallisticInSphere(FVector WorldCenter, float WorldRadius)
{
	if (bGPUActive)
	{
		if (!HasBallisticInSphere(WorldCenter, WorldRadius)) { return 0; }
		FSlimeGPUCommand Command;
		Command.Metadata.X = uint32(ESlimeGPUCommand::ConsumeBallistic);
		Command.PointRadius = FVector4f(WorldToSim(WorldCenter), WorldRadius / SimScale);
		Command.DirectionStrength = FVector4f(CoreSimVel, 0);
		Command.Extra = FVector4f(GetBodyRestHeight(), Sim.FloorY, CoreSimPos.X, CoreSimPos.Z);
		QueueGPUCommand(Command);
		return 1;
	}
	const FVector3f Center = WorldToSim(WorldCenter);
	const float R2 = FMath::Square(FMath::Max(WorldRadius, 1.0f) / SimScale);
	const FVector3f Home(CoreSimPos.X, Sim.FloorY + GetBodyRestHeight() * 0.55f, CoreSimPos.Z);
	int32 Consumed = 0;
	int32 Packed = 0;
	for (int32 I = 0; I < Sim.Particles.Num(); ++I)
	{
		FParticle& P = Sim.Particles[I];
		if (!P.IsBallistic() || (P.Position - Center).SquaredLength() > R2)
		{
			continue;
		}
		P.BallisticLife = 0.0f;
		P.ID = ControlledComponentIndex;
		const float Ang = static_cast<float>(Packed++) * 2.399963f;
		const float Rad = 1.2f * FMath::Frac(static_cast<float>(I) * 0.6180339887f);
		const float YOff = GetBodyRestHeight() * (0.15f + 0.55f * FMath::Frac(static_cast<float>(I) * 0.37f));
		P.Position = FVector3f(Home.X + FMath::Cos(Ang) * Rad, Sim.FloorY + YOff, Home.Z + FMath::Sin(Ang) * Rad);
		Sim.Velocity[I] = CoreSimVel * 0.2f;
		++Consumed;
	}
	return Consumed;
}

void USlimeSimulationComponent::ForceCutSplit(const FVector& WorldHitPos, const FVector& WorldHitDir, float WorldRadius, float Strength, bool bIgnoreCooldown)
{
	if (RecallRemaining > 0.0f || GetBlobCount() >= MaxSplitPieces)
	{
		return;
	}
	if (!bIgnoreCooldown && SplitCooldownRemaining > 0.0f)
	{
		return;
	}
	// Temporarily clear cooldown so ApplyCutSplit's CanSplit passes
	const float SavedCooldown = SplitCooldownRemaining;
	SplitCooldownRemaining = 0.0f;
	ApplyCutSplit(WorldHitPos, WorldHitDir, WorldRadius, Strength);
	if (!bIgnoreCooldown)
	{
		SplitCooldownRemaining = FMath::Max(SplitCooldownRemaining, SavedCooldown);
	}
}

void USlimeSimulationComponent::ResetSimulationToInitial()
{
	const AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World || World->GetNetMode() == NM_DedicatedServer || bConsumedByFusion)
	{
		return;
	}
	StopGPU();

	if (!bSimulationInitialized) { MassParticleCount = FMath::Clamp(InitialParticleCount, 128, 8192); }
	SimScale = FMath::Max(SimScale, 1.0f);
	if (InitialSimScale <= 0.0f) { InitialSimScale = SimScale; }
	const FVector OwnerLocation = Owner->GetActorLocation();
	SimOrigin = OwnerLocation;
	float CoreHalfHeight = 50.0f;
	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		CoreHalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	SimOrigin.Z -= CoreHalfHeight;
	FloorComponent.Reset();
	FHitResult Hit;
	FCollisionQueryParams FloorParams(SCENE_QUERY_STAT(SlimeFloorReset), false, Owner);
	if (World->LineTraceSingleByChannel(Hit, OwnerLocation, OwnerLocation - FVector(0, 0, 2000), ECC_WorldStatic, FloorParams))
	{
		SimOrigin = FVector(OwnerLocation.X, OwnerLocation.Y, Hit.ImpactPoint.Z);
		FloorComponent = Hit.GetComponent();
	}

	Sim.Gravity = Gravity;
	Sim.ViscosityStrength = ViscosityStrength;
	Sim.CoreFraction = CoreFraction;
	Sim.ColliderFriction = ColliderFriction;
	Sim.RestHeight = GetBodyRestHeight();
	Sim.Init(Concentration, MassParticleCount);
	Effects.Init();
	// An enemy can spawn or be reset above the ground. Start its body at the
	// capsule feet instead of leaving the rendered slime on a distant floor.
	const float InitialLift = FMath::Max(0.0f, static_cast<float>(OwnerLocation.Z - CoreHalfHeight - SimOrigin.Z)) / SimScale;
	for (FParticle& Particle : Sim.Particles)
	{
		Particle.Position.Y += InitialLift;
	}
	for (FController& Controller : Sim.Controllers)
	{
		Controller.Center.Y += InitialLift;
	}

	CoreSimPos = WorldToSim(OwnerLocation);
	CoreSimVel = FVector3f::ZeroVector;
	Sim.BodyCeilingY = CoreSimPos.Y + MaxBodyHeightWorld * GetMassLinearScale() / SimScale;

	TimeAccumulator = 0.0f;
	StunRemaining = 0.0f;
	SpreadRecoverRemaining = 0.0f;
	LandingSettleRemaining = 0.0f;
	HitImpulseRemaining = 0.0f;
	bHopCompressed = false;
	SplitElapsed = 0.0f;
	SplitCooldownRemaining = 0.0f;
	RecallRemaining = 0.0f;
	RecallElapsed = 0.0f;
	WrigglePhase = 0.0f;
	bWasSplit = false;
	bRecallHeld = false;
	bSpread = false;
	bFusionGathering = false;
	ControlledComponentIndex = 0;
	Sim.PlayerControllerIndex = 0;
	bSimulationInitialized = true;
	Sim.RebuildSpatialLookup();
	Recon.Reconstruct(Sim, bUseAnisotropic);
	Effects.FindConnectedComponents(Recon, Threshold);
	UpdateParticleOwnership();
	InitializeGPU();
	UpdateSurfaceMesh();
}

int32 USlimeSimulationComponent::ApplyHitImpulse(const FVector& WorldHitPos, const FVector& WorldHitDir, float WorldRadius, float WorldSpeed)
{
	if (!bSimulationInitialized || !IsActive() || !GetOwner()
		|| WorldHitPos.ContainsNaN() || WorldHitDir.ContainsNaN()
		|| !FMath::IsFinite(WorldRadius) || WorldRadius <= 0.0f
		|| !FMath::IsFinite(WorldSpeed) || WorldSpeed <= 0.0f
		|| !FMath::IsFinite(SimScale) || SimScale <= 0.0f)
	{
		return 0;
	}

	const FVector3f HitSim = WorldToSim(WorldHitPos);
	FVector3f Direction = WorldToSimDirection(WorldHitDir);
	if (Direction.IsNearlyZero())
	{
		Direction = WorldToSimDirection(GetOwner()->GetActorForwardVector());
	}
	const float Radius = WorldRadius / SimScale;
	const float RadiusSquared = Radius * Radius;
	const float Speed = WorldSpeed / SimScale;
	if (bGPUActive)
	{
		FSlimeGPUCommand Command;
		Command.Metadata.X = uint32(ESlimeGPUCommand::HitImpulse);
		Command.Metadata.W = 1u; // Preserve body-centered hit routing, resolved against current GPU geometry.
		Command.PointRadius = FVector4f(HitSim, Radius);
		Command.DirectionStrength = FVector4f(Direction, Speed);
		QueueGPUCommand(Command);
		HitImpulseRemaining = FMath::Max(HitImpulseRemaining, .36f);
		return 1; // Accepted asynchronous physical command; never wait for a GPU particle count.
	}
	int32 AffectedParticles = 0;
	for (int32 Index = 0; Index < Sim.Particles.Num(); ++Index)
	{
		const FParticle& Particle = Sim.Particles[Index];
		const FVector3f Offset = Particle.Position - HitSim;
		const float DistanceSquared = Offset.SizeSquared();
		if (DistanceSquared >= RadiusSquared)
		{
			continue;
		}

		const float Falloff = 1.0f - DistanceSquared / RadiusSquared;
		// Let the shell move farther than the core, creating a local squeeze and
		// rebound without teleporting the character or disabling body cohesion.
		const float Response = Particle.IsCore() ? 0.35f : 1.0f;
		const FVector3f Shear = (Offset - Direction * FVector3f::DotProduct(Offset, Direction)).GetSafeNormal();
		const FVector3f Impulse = Direction + Shear * 0.18f + FVector3f(0.0f, 0.12f, 0.0f);
		Sim.Velocity[Index] += Impulse * (Speed * Falloff * Response);
		Sim.HitResponseTime[Index] = FMath::Max(Sim.HitResponseTime[Index], 0.36f * SlimeSimulationComponentPrivate::PhysicsSubsteps);
		++AffectedParticles;
	}
	if (AffectedParticles > 0)
	{
		// The normal jelly controller clamps relative motion to 4.2 sim units/s.
		// Briefly let the impact deform the body before that sticky follow resumes;
		// the simulation's ordinary global speed limit remains in effect.
		HitImpulseRemaining = FMath::Max(HitImpulseRemaining, 0.36f);
		for (FController& Controller : Sim.Controllers)
		{
			Controller.bUnlimitedSpeed = true;
		}
	}
	return AffectedParticles;
}

void USlimeSimulationComponent::ApplyCutSplit(const FVector& WorldHitPos, const FVector& WorldHitDir, float WorldRadius, float Strength)
{
	if (!CanSplit() || WorldHitPos.ContainsNaN() || WorldHitDir.ContainsNaN()
		|| !FMath::IsFinite(WorldRadius) || WorldRadius <= 0.0f || !FMath::IsFinite(Strength) || Strength <= 0.0f)
	{
		return;
	}
	if (bGPUActive)
	{
		FVector FlatDirection(WorldHitDir.X, WorldHitDir.Y, 0);
		if (!FlatDirection.Normalize()) { FlatDirection = GetOwner()->GetActorForwardVector(); }
		FSlimeGPUCommand Command;
		Command.Metadata.X = uint32(ESlimeGPUCommand::Cut);
		Command.Metadata.W = 1u; // Resolve the selected visible body's center on GPU at execution time.
		Command.PointRadius = FVector4f(WorldToSim(WorldHitPos), WorldRadius / SimScale);
		Command.DirectionStrength = FVector4f(WorldToSimDirection(FlatDirection), Strength * 1.5f);
		Command.Extra = FVector4f(.72f, FMath::Min(CutPlaneWidth / SimScale, 1.35f), Strength * .08f, .35f);
		QueueGPUCommand(Command);
		bFusionGathering = false;
		StunRemaining = SplitStunTime;
		HitImpulseRemaining = FMath::Max(HitImpulseRemaining, .36f);
		SplitElapsed = 0.f;
		SplitCooldownRemaining = SplitCooldown;
		bWasSplit = true;
		return;
	}
	// A new cut cancels gathering so fusion cannot overwrite the new fragments' IDs.
	UpdateParticleOwnership();
	int32 TargetId = INDEX_NONE;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FSlimeFragmentState& State : GetFragmentStates())
	{
		const double Distance = FVector::DistSquared(WorldHitPos, FBox(State.BoundsMin, State.BoundsMax).GetClosestPointTo(WorldHitPos));
		if (Distance < BestDistance) { BestDistance = Distance; TargetId = State.Id; }
	}
	if (TargetId == INDEX_NONE || BestDistance > FMath::Square(static_cast<double>(WorldRadius))) { return; }

	const FVector3f HitSim = WorldToSim(WorldHitPos);
	FVector FlatDir(WorldHitDir.X, WorldHitDir.Y, 0.0);
	if (!FlatDir.Normalize()) { FlatDir = GetOwner()->GetActorForwardVector(); }
	const FVector3f PlaneN = WorldToSimDirection(FlatDir);
	const float SimRadius2 = FMath::Square(WorldRadius / SimScale);
	TArray<int32> Candidates;
	int32 Positive = 0, Negative = 0, PositiveCore = 0, NegativeCore = 0;
	for (int32 Index = 0; Index < Sim.Particles.Num(); ++Index)
	{
		const FParticle& Particle = Sim.Particles[Index];
		if (Particle.ID != TargetId || Particle.IsBallistic() || (Particle.Position - HitSim).SizeSquared() > SimRadius2) { continue; }
		Candidates.Add(Index);
		const bool bPositive = FVector3f::DotProduct(Particle.Position - HitSim, PlaneN) >= 0.0f;
		if (bPositive) { ++Positive; PositiveCore += Particle.IsCore() ? 1 : 0; }
		else { ++Negative; NegativeCore += Particle.IsCore() ? 1 : 0; }
	}
	if (Positive < 8 || Negative < 8) { return; }
	const float MainSide = PositiveCore != NegativeCore ? (PositiveCore > NegativeCore ? 1.0f : -1.0f)
		: (Positive >= Negative ? 1.0f : -1.0f);
	// Open a narrow material seam by displacing, never deleting, the affected
	// particles. The separation exceeds the density kernel, so high viscosity
	// cannot reconnect two halves before the next topology update.
	const float HalfGap = FMath::Min(CutPlaneWidth / SimScale, 1.35f * H);
	for (const int32 Index : Candidates)
	{
		FParticle& Particle = Sim.Particles[Index];
		const float Side = FVector3f::DotProduct(Particle.Position - HitSim, PlaneN) >= 0.0f ? 1.0f : -1.0f;
		Particle.Position += PlaneN * (Side * HalfGap);
		if (Side != MainSide) { Particle.SetCore(false); }
		const float Response = Particle.IsCore() ? 0.35f : 1.0f;
		Sim.Velocity[Index] += PlaneN * (Side * Strength * 1.5f * Response);
		Sim.Velocity[Index].Y += Strength * 0.08f * Response;
		Sim.HitResponseTime[Index] = FMath::Max(Sim.HitResponseTime[Index], 0.36f * SlimeSimulationComponentPrivate::PhysicsSubsteps);
	}
	bFusionGathering = false;
	StunRemaining = SplitStunTime;
	HitImpulseRemaining = FMath::Max(HitImpulseRemaining, 0.36f);
	SplitElapsed = 0.0f;
	SplitCooldownRemaining = SplitCooldown;
	bWasSplit = true;
	Sim.RebuildSpatialLookup();
	Recon.Reconstruct(Sim, bUseAnisotropic);
	Effects.FindConnectedComponents(Recon, Threshold);
	UpdateParticleOwnership();
	BuildControllers();
	UpdateSurfaceMesh();
}
void USlimeSimulationComponent::ApplySplitImpulse(const FVector& WorldPos, const FVector& WorldDir, float WorldRadius, float Strength)
{
	ApplyCutSplit(WorldPos, WorldDir, WorldRadius, Strength);
}

int32 USlimeSimulationComponent::PickControlledComponent() const
{
	// Core flags identify the retained material, not a permanent right to follow
	// the actor. Select its visible body before clearing flags on detached pieces.
	TArray<int32> CoreCounts;
	CoreCounts.Init(0, Effects.Components.Num());
	for (const FParticle& Particle : Sim.Particles)
	{
		if (Particle.IsCore() && !Particle.IsBallistic() && CoreCounts.IsValidIndex(Particle.ID)) { ++CoreCounts[Particle.ID]; }
	}
	int32 Best = 0;
	int32 BestCoreCount = 0;
	float BestDist = FLT_MAX;
	bool bBestSizeable = false;
	for (int32 I = 0; I < Effects.Components.Num(); ++I)
	{
		const FComponentBlob& C = Effects.Components[I];
		const FVector3f CenterSim = Recon.MinPos + C.Center * CellSize;
		const float Dx = CenterSim.X - CoreSimPos.X;
		const float Dz = CenterSim.Z - CoreSimPos.Z;
		const float Dist = Dx * Dx + Dz * Dz;
		const bool bSizeable = C.CellCount >= MinFragmentCells;
		if (CoreCounts[I] > BestCoreCount || (CoreCounts[I] == BestCoreCount
			&& ((bSizeable && !bBestSizeable) || (bSizeable == bBestSizeable && Dist < BestDist))))
		{
			Best = I;
			BestCoreCount = CoreCounts[I];
			BestDist = Dist;
			bBestSizeable = bSizeable;
		}
	}
	return Best;
}

void USlimeSimulationComponent::UpdateParticleOwnership()
{
	Effects.AssignParticleIDs(Sim, Recon, INDEX_NONE);
	ControlledComponentIndex = PickControlledComponent();
	Sim.PlayerControllerIndex = ControlledComponentIndex;
	for (FParticle& Particle : Sim.Particles)
	{
		if (Particle.ID != ControlledComponentIndex || Particle.IsBallistic()) { Particle.SetCore(false); }
	}
}

FVector USlimeSimulationComponent::GetControlledCenterWorld() const
{
	if (bGPUActive)
	{
		for (const FSlimeFragmentState& State : GetFragmentStates()) { if (State.bControlled) { return State.Center; } }
		return SimToWorld(CoreSimPos);
	}
	// Actual center of the controlled blob (rubber-band + camera target)
	if (Effects.Components.IsValidIndex(ControlledComponentIndex))
	{
		const FComponentBlob& C = Effects.Components[ControlledComponentIndex];
		return SimToWorld(Recon.MinPos + C.Center * CellSize);
	}
	return SimToWorld(CoreSimPos);
}

// ---------------- Tick ----------------

void USlimeSimulationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsActive() || !bSimulationInitialized || !GetOwner() || !GetWorld())
	{
		return;
	}
	// CharacterMovement may have advanced after an owner's external SetCoreState.
	// Its explicit tick prerequisite gives us the current launch/landing state;
	// generic actors continue to use the caller-supplied core state.
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		SetCoreState(Character->GetActorLocation(), Character->GetVelocity());
	}

	Sim.Gravity = bSpread ? Gravity * 1.8f : Gravity;
	Sim.ViscosityStrength = ViscosityStrength;
	Sim.ColliderFriction = ColliderFriction;
	Sim.CoreFraction = CoreFraction;
	Sim.RestHeight = GetBodyRestHeight();
	// Dynamic soft ceiling: follows the capsule so jumps aren't flattened against a world-floor cap
	Sim.BodyCeilingY = CoreSimPos.Y + MaxBodyHeightWorld * GetMassLinearScale() / SimScale;
	const bool bRecallActive = RecallRemaining > 0.0f;
	// Normal: enough headroom to follow MaxWalkSpeed (~28 sim u/s). Recall: unlimited pull.
	Sim.MaxParticleSpeed = bRecallActive ? 220.0f : 36.0f;
	// A falling enemy and a spreading puddle both use real geometry so the
	// previous platform's infinite floor cannot suspend the body above a ledge.
	Sim.bDisableFlatFloorClamp = bSpread;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (const UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Sim.bDisableFlatFloorClamp |= Movement->IsFalling();
			if (Movement->IsFalling())
			{
				// Ground settling clamps world-up velocity. Never suppress the next jump.
				LandingSettleRemaining = 0.f;
				SpreadRecoverRemaining = 0.f;
			}

		}
	}
	// Hold F: fly through world geometry and fuse — no collider blocking the pull.
	Sim.bSkipWorldCollision = bRecallActive;
	if (bGPUActive) { TickGPU(DeltaTime); return; }

	TimeAccumulator += DeltaTime;
	int32 StepsThisFrame = 0;
	while (TimeAccumulator >= FixedDeltaTime && StepsThisFrame < 3)
	{
		TimeAccumulator -= FixedDeltaTime;
		FixedStep();
		++StepsThisFrame;
	}
	// Avoid spiral-of-death on hitches
	TimeAccumulator = FMath::Min(TimeAccumulator, FixedDeltaTime);

	if (StepsThisFrame > 0)
	{
		UpdateSurfaceMesh();
	}

	if (bDrawDebugComponents)
	{
		for (const FComponentBlob& C : Effects.Components)
		{
			const FVector Center = SimToWorld(Recon.MinPos + C.Center * CellSize);
			const FVector3f Extent = (C.BoundsMax - C.BoundsMin) * 0.5f * CellSize * SimScale;
			DrawDebugBox(GetWorld(), Center, FVector(Extent.X, Extent.Z, Extent.Y), FColor::Green, false, -1, 0, 1.0f);
		}
		for (const FSimCollider& Col : Sim.Colliders)
		{
			const FVector Center = SimToWorld(Col.Center);
			DrawDebugBox(GetWorld(), Center,
				FVector((Col.AabbMax.X - Col.AabbMin.X) * 0.5f * SimScale,
					(Col.AabbMax.Z - Col.AabbMin.Z) * 0.5f * SimScale,
					(Col.AabbMax.Y - Col.AabbMin.Y) * 0.5f * SimScale),
				FColor::Orange, false, -1, 0, 1.0f);
		}
	}
}

void USlimeSimulationComponent::FixedStep()
{
	HitImpulseRemaining = FMath::Max(0.0f, HitImpulseRemaining - FixedDeltaTime);
	UpdateSimFloor();
	if (RecallRemaining > 0.0f)
	{
		// Collision ignored while recalling — no need to gather world colliders.
		Sim.Colliders.Reset();
		Sim.ConvexPlanes.Reset();
	}
	else
	{
		GatherWorldColliders();
	}

	// Refresh launch/landing mode and driving velocity before the solver, rather
	// than letting a newly airborne body run a full step with its ground controller.
	if (RecallRemaining > 0.0f) { ApplyRecallForces(); }
	BuildControllers();

	// Two PBF substeps per fixed update (matches Unity)
	for (int32 Substep = 0; Substep < SlimeSimulationComponentPrivate::PhysicsSubsteps; ++Substep)
	{
		Sim.Step();
		++CPUSolverSteps;
	}

	Recon.Reconstruct(Sim, bUseAnisotropic);

	Effects.FindConnectedComponents(Recon, Threshold);
	if (bFusionGathering && Effects.Components.Num() == 1)
	{
		bFusionGathering = false;
	}

	UpdateParticleOwnership();

	if (RecallRemaining > 0.0f)
	{
		// Force every fragment onto the home controller so PBF treats them as one body.
		ControlledComponentIndex = 0;
		Sim.PlayerControllerIndex = 0;
		for (FParticle& P : Sim.Particles)
		{
			P.BallisticLife = 0.0f;
			P.ID = 0;
		}
		ApplyRecallForces();
	}

	BuildControllers();

	++FrameSeed;
	WrigglePhase += FixedDeltaTime * 7.5f;

	// Split/merge timers
	if (StunRemaining > 0.0f)
	{
		StunRemaining -= FixedDeltaTime;
	}
	if (SpreadRecoverRemaining > 0.0f)
	{
		SpreadRecoverRemaining -= FixedDeltaTime;
	}
	if (LandingSettleRemaining > 0.0f)
	{
		LandingSettleRemaining -= FixedDeltaTime;
		// Soft settle for the whole reform window — kill upward spray continuously
		for (int32 I = 0; I < Sim.Particles.Num(); ++I)
		{
			if (Sim.Particles[I].IsBallistic() || Sim.Particles[I].ID != ControlledComponentIndex || Sim.HitResponseTime[I] > 0.0f)
			{
				continue;
			}
			FVector3f& Vel = Sim.Velocity[I];
			Vel.Y = FMath::Min(Vel.Y, 0.6f);
			if (Vel.Y > 0.0f)
			{
				Vel.Y *= 0.35f;
			}
		}
	}
	if (SplitCooldownRemaining > 0.0f)
	{
		SplitCooldownRemaining -= FixedDeltaTime;
	}
	if (RecallRemaining > 0.0f)
	{
		if (bRecallHeld)
		{
			RecallElapsed += FixedDeltaTime;
			RecallRemaining = 0.5f;
			if (!HasFragmentsToAbsorb())
			{
				// Clean finish — do NOT snap a complete body
				bRecallHeld = false;
				RecallRemaining = 0.0f;
				RecallElapsed = 0.0f;
			}
			else if (RecallElapsed >= RecallMaxTime)
			{
				SnapFragmentsHome();
			}
		}
		else
		{
			RecallRemaining -= FixedDeltaTime;
			if (!HasFragmentsToAbsorb())
			{
				RecallRemaining = 0.0f;
			}
		}
	}
	// No auto-merge: fragments stay independent until the player presses F
	if (Effects.Components.Num() <= 1)
	{
		SplitElapsed = 0.0f;
		if (bWasSplit && RecallRemaining <= 0.0f)
		{
			bWasSplit = false;
			SplitCooldownRemaining = FMath::Max(SplitCooldownRemaining, SplitCooldown);
		}
	}
	else
	{
		SplitElapsed += FixedDeltaTime;
	}
}

void USlimeSimulationComponent::ApplyRecallForces()
{
	if (!HasFragmentsToAbsorb())
	{
		return;
	}

	const FVector3f Core(CoreSimPos.X, Sim.FloorY + GetBodyRestHeight(), CoreSimPos.Z);
	const float TimeLeft = FMath::Max(0.05f, RecallMaxTime - RecallElapsed);
	const float Progress = FMath::Clamp(RecallElapsed / FMath::Max(RecallMaxTime, 0.01f), 0.0f, 1.0f);
	const float BasePull = FMath::Max(RecallSpeed, 12.0f);
	const float HomeR = FMath::Max(MergeRadius * 1.5f, 2.5f) * GetMassLinearScale();

	for (int32 I = 0; I < Sim.Particles.Num(); ++I)
	{
		FParticle& P = Sim.Particles[I];
		P.BallisticLife = 0.0f;
		P.ID = 0;
		if (Sim.HitResponseTime[I] > 0.0f) { continue; }
		const FVector3f ToCore = Core - P.Position;
		const float Dist = ToCore.Length();
		// Leave particles already inside the dome alone — they fuse via PBF
		if (P.IsCore() || Dist < HomeR)
		{
			Sim.Velocity[I] = FMath::Lerp(Sim.Velocity[I], CoreSimVel, 0.35f);
			continue;
		}

		// Guarantee arrival within remaining time (collision is disabled)
		const float NeedSpeed = Dist / TimeLeft;
		const float Speed = FMath::Max(BasePull, NeedSpeed * 1.15f);
		Sim.Velocity[I] = ToCore / Dist * Speed + CoreSimVel * 0.2f;

		// Progressive hard home: early soft nudge → late strong lerp so nothing misses 5s
		const float Alpha = FMath::Clamp(Progress * Progress * 0.55f, 0.0f, 0.55f);
		if (Alpha > 0.0f)
		{
			P.Position = FMath::Lerp(P.Position, Core, Alpha * FixedDeltaTime * 8.0f);
		}
	}
}

void USlimeSimulationComponent::SnapFragmentsHome()
{
	const FVector3f Core(CoreSimPos.X, Sim.FloorY + GetBodyRestHeight(), CoreSimPos.Z);
	const float HomeR = FMath::Max(MergeRadius * 1.5f, 2.5f) * GetMassLinearScale();
	const float Rad = 2.0f;
	int32 Packed = 0;
	for (int32 I = 0; I < Sim.Particles.Num(); ++I)
	{
		FParticle& P = Sim.Particles[I];
		P.BallisticLife = 0.0f;
		P.ID = 0;
		if (Sim.HitResponseTime[I] > 0.0f) { continue; }
		if (P.IsCore())
		{
			continue;
		}
		const float Dist = (P.Position - Core).Length();
		if (Dist <= HomeR)
		{
			Sim.Velocity[I] *= 0.3f;
			continue;
		}
		const float Ang = static_cast<float>(Packed++) * 2.399963f;
		const float R = Rad * FMath::Frac(static_cast<float>(I) * 0.6180339887f);
		const float YOff = GetBodyRestHeight() * (0.2f + 0.5f * FMath::Frac(static_cast<float>(I) * 0.37f));
		P.Position = FVector3f(Core.X + FMath::Cos(Ang) * R, Sim.FloorY + YOff, Core.Z + FMath::Sin(Ang) * R);
		Sim.Velocity[I] = CoreSimVel * 0.3f;
	}
	bWasSplit = false;
	RecallRemaining = 0.0f;
	RecallElapsed = 0.0f;
	bRecallHeld = false;
}

bool USlimeSimulationComponent::HasFragmentsToAbsorb() const
{
	if (bGPUActive) { return GPUFragments.Num() > 1 || GPUBallisticCount > 0; }
	if (Effects.Components.Num() > 1)
	{
		return true;
	}
	const FVector3f Core(CoreSimPos.X, Sim.FloorY + GetBodyRestHeight(), CoreSimPos.Z);
	const float HomeR2 = FMath::Square(FMath::Max(MergeRadius * 1.5f, 2.5f) * GetMassLinearScale());
	int32 Far = 0;
	for (const FParticle& P : Sim.Particles)
	{
		if (P.IsBallistic())
		{
			return true;
		}
		if (P.IsCore())
		{
			continue;
		}
		if ((P.Position - Core).SquaredLength() > HomeR2)
		{
			if (++Far > 8)
			{
				return true;
			}
		}
	}
	return false;
}

bool USlimeSimulationComponent::AreFragmentsMerged() const
{
	return !HasFragmentsToAbsorb();
}

void USlimeSimulationComponent::UpdateSimFloor()
{
	// Keep the sim floor plane glued to the ground under the capsule core
	const FVector Center = GetOwner()->GetActorLocation();
	FHitResult Hit;
	bool bFoundFloor = false;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (const UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			if (Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor())
			{
				Hit = Movement->CurrentFloor.HitResult;
				bFoundFloor = true;
			}
		}
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SlimeFloorTrack), false, GetOwner());
	if (!bFoundFloor && !GetWorld()->LineTraceSingleByChannel(Hit, Center, Center - FVector(0, 0, 1500), ECC_WorldStatic, Params))
	{
		FloorComponent.Reset();
		return;
	}

	FloorComponent = Hit.GetComponent();

	// Follow slopes/steps quickly enough that the flat FloorY plane doesn't lag into the mesh
	const float Delta = FMath::Clamp(static_cast<float>(Hit.ImpactPoint.Z - SimOrigin.Z), -12.0f, 12.0f);
	if (FMath::Abs(Delta) < 0.05f)
	{
		return;
	}

	SimOrigin.Z += Delta;
	const float SimDelta = Delta / SimScale;
	for (FParticle& P : Sim.Particles)
	{
		P.Position.Y -= SimDelta;
	}
	CoreSimPos.Y -= SimDelta;
	// Rebase every cached absolute sim position together. Leaving last step's
	// controllers/bounds in the old frame adds phantom forces on stairs/slopes.
	for (FController& Controller : Sim.Controllers)
	{
		Controller.Center.Y -= SimDelta;
	}
	for (FBubble& Bubble : Effects.Bubbles)
	{
		Bubble.Pos.Y -= SimDelta;
	}
	Recon.MinPos.Y -= SimDelta;
	Recon.MaxPos.Y -= SimDelta;
	Sim.BodyCeilingY -= SimDelta;
}

float USlimeSimulationComponent::GetEffectiveConcentration() const
{
	if (StunRemaining > 0.0f && RecallRemaining <= 0.0f)
	{
		return 0.0f;
	}
	if (RecallRemaining > 0.0f)
	{
		return RecallConcentration;
	}
	return bSpread ? SpreadConcentration : Concentration;
}

void USlimeSimulationComponent::BuildControllers()
{
	Sim.Controllers.Reset();

	const float EffectiveConcentration = GetEffectiveConcentration();
	// Each legacy PBF substep advances PredictStep (.02 s), while a game fixed
	// update also lasts .02 s. Divide only character-driven velocity so the two
	// solver passes together carry the body through one game step's displacement.
	const FVector3f DrivingVelocity = CoreSimVel / static_cast<float>(SlimeSimulationComponentPrivate::PhysicsSubsteps);
	const int32 NumComponents = Effects.Components.Num();
	const bool bRecall = RecallRemaining > 0.0f;
	bool bCoreAirborne = false;
	float AirborneHeightOffset = 0.0f;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (const UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			bCoreAirborne = Movement->IsFalling();
		}
		// Fusion grows the body while the movement capsule deliberately stays small.
		// Preserve the extra body height when switching from the floor to the moving
		// capsule, otherwise a three-body slime's target drops at takeoff.
		AirborneHeightOffset = FMath::Max(0.0f,
			GetBodyRestHeight() - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() / SimScale);
	}

	// Retained core particles identify the main body across CCA renumbering.
	// Capsule proximity is only a fallback when no visible piece retains a core.
	ControlledComponentIndex = PickControlledComponent();

	// Both original bodies keep their particle positions and momentum. A shared
	// controller brings them together through the same soft cohesion as normal
	// movement, without recall's teleport timeout or velocity replacement.
	if (bFusionGathering)
	{
		FController Home;
		Home.Center = FVector3f(CoreSimPos.X,
			bCoreAirborne ? CoreSimPos.Y + AirborneHeightOffset : Sim.FloorY + GetBodyRestHeight() * (bHopCompressed ? .75f : 1.f), CoreSimPos.Z);
		Home.Radius = 4.0f * GetMassLinearScale();
		float FurthestDistance = Home.Radius;
		for (FParticle& Particle : Sim.Particles)
		{
			Particle.ID = 0;
			Particle.BallisticLife = 0.0f;
			FurthestDistance = FMath::Max(FurthestDistance, FVector3f::Dist(Particle.Position, Home.Center));
		}
		Home.GripRadius = FMath::Max(Home.Radius * 2.2f, FurthestDistance + Home.Radius * 2.0f);
		Home.Concentration = FMath::Max(EffectiveConcentration, Concentration * 1.5f);
		Home.Velocity = DrivingVelocity;
		Home.bIsPlayer = true;
		Home.bAirborne = bCoreAirborne;
		Home.bStrongVelocityMatch = false;
		Home.bUnlimitedSpeed = HitImpulseRemaining > 0.0f;
		Home.UpwardRestore = UpwardRestore * 0.5f;
		Sim.Controllers.Add(Home);
		Sim.PlayerControllerIndex = 0;
		return;
	}

	// ---- Recall: one mega-controller, all particles already forced to ID 0 ----
	if (bRecall)
	{
		ControlledComponentIndex = 0;
		Sim.PlayerControllerIndex = 0;
		FController Home;
		Home.Center = FVector3f(CoreSimPos.X, Sim.FloorY + GetBodyRestHeight(), CoreSimPos.Z);
		Home.Radius = 16.0f;
		Home.GripRadius = 5000.0f; // whole map — cohesion + ApplyRecallForces reach any fragment
		Home.Concentration = RecallConcentration;
		Home.Velocity = DrivingVelocity;
		Home.bIsPlayer = true;
		Home.bStrongVelocityMatch = false; // keep velocities set by ApplyRecallForces
		Home.bUnlimitedSpeed = true;
		Home.UpwardRestore = UpwardRestore * 0.5f;
		Home.WriggleAmp = 0.0f;
		Sim.Controllers.Add(Home);
		return;
	}

	Sim.PlayerControllerIndex = ControlledComponentIndex;

	TArray<FVector3f> FragmentCenters, FragmentVelocities;
	TArray<int32> FragmentCounts;
	FragmentCenters.Init(FVector3f::ZeroVector, NumComponents);
	FragmentVelocities.Init(FVector3f::ZeroVector, NumComponents);
	FragmentCounts.Init(0, NumComponents);
	for (int32 Index = 0; Index < Sim.Particles.Num(); ++Index)
	{
		const FParticle& Particle = Sim.Particles[Index];
		if (!FragmentCounts.IsValidIndex(Particle.ID) || Particle.IsBallistic()) { continue; }
		++FragmentCounts[Particle.ID];
		FragmentCenters[Particle.ID] += Particle.Position;
		FragmentVelocities[Particle.ID] += Sim.Velocity[Index];
	}
	for (int32 Index = 0; Index < NumComponents; ++Index)
	{
		if (FragmentCounts[Index] > 0)
		{
			FragmentCenters[Index] /= FragmentCounts[Index];
			FragmentVelocities[Index] /= FragmentCounts[Index];
		}
	}
	float CoreExtent = 2.0f;
	for (const FParticle& P : Sim.Particles)
	{
		if (P.IsCore())
		{
			CoreExtent = FMath::Max(CoreExtent, (P.Position - CoreSimPos).Size());
		}
	}

	const float MoveSpeed = CoreSimVel.Size();
	const float Wriggle = (!bSpread && MoveSpeed > 0.4f) ? FMath::Clamp(MoveSpeed * 0.12f, 0.15f, 0.55f) : 0.0f;

	// Volume of the controlled body only (launched / cut fragments don't refill the dome)
	int32 OwnedParticles = 0;
	for (const FParticle& P : Sim.Particles)
	{
		if (P.IsBallistic())
		{
			continue;
		}
		if (P.IsCore() || P.ID == ControlledComponentIndex)
		{
			++OwnedParticles;
		}
	}
	const float LiveFrac = FMath::Clamp(
		static_cast<float>(OwnedParticles) / static_cast<float>(FMath::Max(1, Sim.Particles.Num())),
		0.35f, 1.0f);
	const float VolumeScale = FMath::Pow(LiveFrac, 0.4f);
	const float ScaledRest = GetBodyRestHeight() * VolumeScale;
	const float DomeHeight = bSpread ? 0.12f : ScaledRest * (bHopCompressed ? .75f : 1.f);

	for (int32 I = 0; I < NumComponents; ++I)
	{
		const FComponentBlob& Component = Effects.Components[I];
		const FVector3f Extent = Component.BoundsMax - Component.Center;
		const float Radius = FMath::Max(1.0f, (Extent.X + Extent.Y + Extent.Z) * CellSize * 0.6f) * VolumeScale;
		FVector3f Center = Recon.MinPos + Component.Center * CellSize;
		if (Extent.Y < 3.0f)
		{
			Center.Y += Extent.Y * 0.1f * CellSize;
		}

		FController Controller;
		Controller.bUnlimitedSpeed = HitImpulseRemaining > 0.0f;
		Controller.Radius = Radius;
		Controller.Concentration = EffectiveConcentration;
		Controller.GripRadius = Radius * 1.5f;

		if (I == ControlledComponentIndex)
		{
			// Follow capsule when airborne so the dome isn't pinned to the ground floor
			const float TargetY = bCoreAirborne ? CoreSimPos.Y + AirborneHeightOffset : (Sim.FloorY + DomeHeight);
			Controller.Center = FVector3f(CoreSimPos.X, TargetY, CoreSimPos.Z);
			Controller.Velocity = DrivingVelocity;
			Controller.bIsPlayer = true;
			Controller.bAirborne = bCoreAirborne;
			Controller.bStrongVelocityMatch = false;
			Controller.UpwardRestore = bSpread ? 0.0f : UpwardRestore;
			// Compact sticky grip (closer to Unity Radius) — large grip lets the body stretch into liquid
			Controller.GripRadius = bSpread
				? (MaxSpreadRadiusWorld / SimScale) * VolumeScale + 1.0f
				: FMath::Max(Radius * 1.35f, CoreExtent * VolumeScale * 1.15f) + 2.5f;
			Controller.WriggleAmp = Wriggle;
			Controller.WrigglePhase = WrigglePhase;
			if (bSpread)
			{
				Controller.Concentration = SpreadConcentration;
				Controller.Radius = FMath::Max(Radius * 1.2f, 6.0f * VolumeScale);
				// Anchor horizontally to the capsule; Y stays near the support under the core
				// (not a mid-air disc). Vertical motion is gravity + mesh collision only.
				Controller.Center = FVector3f(CoreSimPos.X, Sim.FloorY + DomeHeight, CoreSimPos.Z);
				Controller.UpwardRestore = 0.0f;
				Controller.Velocity = FVector3f(DrivingVelocity.X * 0.35f, 0.0f, DrivingVelocity.Z * 0.35f);
				Controller.bPuddle = true;
				Controller.SpreadPush = SpreadPushStrength;
				Controller.MaxSpreadRadius = (MaxSpreadRadiusWorld / SimScale) * VolumeScale;
			}
			else if (StunRemaining <= 0.0f && !bCoreAirborne)
			{
				const float TopSim = Recon.MinPos.Y + Component.BoundsMax.Y * CellSize;
				const float BlobHeight = TopSim - (bCoreAirborne ? (CoreSimPos.Y - ScaledRest) : Sim.FloorY);
				const float RecoverBelow = ScaledRest * 0.85f;
				const bool bFromSpread = SpreadRecoverRemaining > 0.0f;
				const bool bFromLanding = LandingSettleRemaining > 0.0f;
				const bool bStillSquashed = BlobHeight < RecoverBelow;
				if (bStillSquashed || bFromSpread || bFromLanding)
				{
					const float Deficit = FMath::Clamp(1.0f - BlobHeight / FMath::Max(RecoverBelow, 0.1f), 0.0f, 1.0f);
					// Always soft when reforming a pancake — the old "else" boost after settle
					// ended was what made the body splash a few seconds after landing.
					if (bFromLanding || bStillSquashed)
					{
						Controller.UpwardRestore = UpwardRestore * (0.2f + Deficit * 0.3f);
						Controller.Concentration = EffectiveConcentration * (0.95f + Deficit * 0.1f);
						Controller.bGentleRecover = true;
					}
					else // bFromSpread
					{
						const float Soft = FMath::Clamp(SpreadRecoverRemaining / SpreadRecoverDuration, 0.0f, 1.0f);
						Controller.UpwardRestore = UpwardRestore * (0.3f + Deficit * 0.35f) * (0.55f + Soft * 0.45f);
						Controller.Concentration = EffectiveConcentration * (0.85f + Deficit * 0.2f);
						Controller.bGentleRecover = true;
					}
				}
			}
		}
		else
		{
			// Detached jelly keeps internal cohesion but owns its center and momentum.
			// Neither tiny debris nor large chunks are pulled back to the actor/floor.
			Controller.Center = FragmentCounts[I] > 0 ? FragmentCenters[I] : Center;
			Controller.Velocity = FragmentVelocities[I];
			Controller.Concentration = Concentration * 0.85f;
			Controller.GripRadius = Radius * 2.2f;
			Controller.UpwardRestore = 0.0f;
		}
		Sim.Controllers.Add(Controller);
	}

	if (Sim.Controllers.Num() == 0)
	{
		FController Fallback;
		Fallback.bUnlimitedSpeed = HitImpulseRemaining > 0.0f;
		Fallback.Center = FVector3f(CoreSimPos.X, bCoreAirborne ? CoreSimPos.Y + AirborneHeightOffset : Sim.FloorY + DomeHeight, CoreSimPos.Z);
		Fallback.Radius = 10.0f;
		Fallback.GripRadius = 28.0f;
		Fallback.Concentration = EffectiveConcentration;
		Fallback.Velocity = DrivingVelocity;
		Fallback.bIsPlayer = true;
		Fallback.bAirborne = bCoreAirborne;
		Fallback.bStrongVelocityMatch = false;
		Fallback.UpwardRestore = bSpread ? 0.0f : UpwardRestore;
		Fallback.WriggleAmp = Wriggle;
		Fallback.WrigglePhase = WrigglePhase;
		Sim.Controllers.Add(Fallback);
		ControlledComponentIndex = 0;
		Sim.PlayerControllerIndex = 0;
	}
}

void USlimeSimulationComponent::FinalizeColliderAabb(FSimCollider& Col)
{
	constexpr float Pad = 0.35f;
	switch (Col.Type)
	{
	case ESimColliderType::Sphere:
	{
		const FVector3f R(Col.Radius + Pad);
		Col.AabbMin = Col.Center - R;
		Col.AabbMax = Col.Center + R;
		break;
	}
	case ESimColliderType::Capsule:
	{
		const float Ext = Col.Radius + Col.HalfHeight + Pad;
		const FVector3f R(Ext);
		Col.AabbMin = Col.Center - R;
		Col.AabbMax = Col.Center + R;
		// Tighter AABB along capsule axis
		const FVector3f A = Col.Center - Col.Axis[1] * Col.HalfHeight;
		const FVector3f B = Col.Center + Col.Axis[1] * Col.HalfHeight;
		const FVector3f Rad(Col.Radius + Pad);
		Col.AabbMin = A.ComponentMin(B) - Rad;
		Col.AabbMax = A.ComponentMax(B) + Rad;
		break;
	}
	case ESimColliderType::Convex:
	{
		// Already set by caller from world bounds
		Col.AabbMin -= FVector3f(Pad);
		Col.AabbMax += FVector3f(Pad);
		break;
	}
	case ESimColliderType::Box:
	default:
	{
		FVector3f Min(FLT_MAX), Max(-FLT_MAX);
		for (int32 Sx = -1; Sx <= 1; Sx += 2)
		for (int32 Sy = -1; Sy <= 1; Sy += 2)
		for (int32 Sz = -1; Sz <= 1; Sz += 2)
		{
			const FVector3f Corner = Col.Center
				+ Col.Axis[0] * (Col.Extent.X * Sx)
				+ Col.Axis[1] * (Col.Extent.Y * Sy)
				+ Col.Axis[2] * (Col.Extent.Z * Sz);
			Min = Min.ComponentMin(Corner);
			Max = Max.ComponentMax(Corner);
		}
		Col.AabbMin = Min - FVector3f(Pad);
		Col.AabbMax = Max + FVector3f(Pad);
		break;
	}
	}
}

void USlimeSimulationComponent::AddBoxCollider(const FTransform& WorldXform, const FVector& LocalCenter, const FVector& HalfExtent)
{
	if (Sim.Colliders.Num() >= MaxWorldColliders)
	{
		return;
	}

	const FVector WorldCenter = WorldXform.TransformPosition(LocalCenter);
	const FQuat WorldRot = WorldXform.GetRotation();
	const FVector Scale = WorldXform.GetScale3D().GetAbs();

	FSimCollider Col;
	Col.Type = ESimColliderType::Box;
	Col.Center = WorldToSim(WorldCenter);
	const FVector AxisX = WorldRot.GetAxisX();
	const FVector AxisY = WorldRot.GetAxisY();
	const FVector AxisZ = WorldRot.GetAxisZ();
	// World axes -> sim axes (X stays X, world Z -> sim Y, world Y -> sim Z)
	Col.Axis[0] = WorldToSimDirection(AxisX);
	Col.Axis[1] = WorldToSimDirection(AxisZ);
	Col.Axis[2] = WorldToSimDirection(AxisY);
	Col.Extent = FVector3f(
		HalfExtent.X * Scale.X,
		HalfExtent.Z * Scale.Z,
		HalfExtent.Y * Scale.Y) / SimScale + FVector3f(0.3f);
	FinalizeColliderAabb(Col);
	Sim.Colliders.Add(Col);
}

void USlimeSimulationComponent::AddSphereCollider(const FVector& WorldCenter, float WorldRadius)
{
	if (Sim.Colliders.Num() >= MaxWorldColliders)
	{
		return;
	}
	FSimCollider Col;
	Col.Type = ESimColliderType::Sphere;
	Col.Center = WorldToSim(WorldCenter);
	Col.Radius = WorldRadius / SimScale + 0.3f;
	FinalizeColliderAabb(Col);
	Sim.Colliders.Add(Col);
}

void USlimeSimulationComponent::AddCapsuleCollider(const FTransform& WorldXform, const FVector& LocalCenter, float WorldRadius, float WorldHalfHeight)
{
	if (Sim.Colliders.Num() >= MaxWorldColliders)
	{
		return;
	}

	const FVector WorldCenter = WorldXform.TransformPosition(LocalCenter);
	const FQuat WorldRot = WorldXform.GetRotation();
	const FVector Scale = WorldXform.GetScale3D().GetAbs();
	const float RadiusScale = FMath::Max(Scale.X, Scale.Y);
	const float HeightScale = Scale.Z;

	FSimCollider Col;
	Col.Type = ESimColliderType::Capsule;
	Col.Center = WorldToSim(WorldCenter);
	// UE capsules are Z-aligned; map world Z -> sim Y
	Col.Axis[0] = WorldToSimDirection(WorldRot.GetAxisX());
	Col.Axis[1] = WorldToSimDirection(WorldRot.GetAxisZ());
	Col.Axis[2] = WorldToSimDirection(WorldRot.GetAxisY());
	Col.Radius = WorldRadius * RadiusScale / SimScale + 0.3f;
	Col.HalfHeight = WorldHalfHeight * HeightScale / SimScale;
	FinalizeColliderAabb(Col);
	Sim.Colliders.Add(Col);
}

void USlimeSimulationComponent::AddConvexCollider(const FTransform& WorldXform, const TArray<FPlane>& WorldPlanes, const FBox& WorldBounds, bool bSurfaceOnly)
{
	if ((!bSurfaceOnly && Sim.Colliders.Num() >= MaxWorldColliders) || WorldPlanes.Num() == 0)
	{
		return;
	}

	FSimCollider Col;
	Col.Type = ESimColliderType::Convex;
	Col.bSurfaceOnly = bSurfaceOnly;
	Col.Center = WorldToSim(WorldBounds.GetCenter());
	Col.PlaneStart = Sim.ConvexPlanes.Num();
	Col.PlaneCount = WorldPlanes.Num();

	for (const FPlane& P : WorldPlanes)
	{
		// Transform plane to world, then to sim
		const FPlane WorldPlane = P.TransformBy(WorldXform.ToMatrixWithScale());
		const FVector NWorld(WorldPlane.X, WorldPlane.Y, WorldPlane.Z);
		FSimPlane SimPlane;
		SimPlane.Normal = WorldToSimDirection(NWorld);
		// Point on plane in world: N · X = W
		const FVector PointOnPlane = NWorld * WorldPlane.W;
		const FVector3f SimPoint = WorldToSim(PointOnPlane);
		SimPlane.Distance = FVector3f::DotProduct(SimPlane.Normal, SimPoint);
		Sim.ConvexPlanes.Add(SimPlane);
	}

	Col.AabbMin = WorldToSim(WorldBounds.Min);
	Col.AabbMax = WorldToSim(WorldBounds.Max);
	// Axis swap may invert min/max per component
	const FVector3f A = Col.AabbMin;
	const FVector3f B = Col.AabbMax;
	Col.AabbMin = A.ComponentMin(B);
	Col.AabbMax = A.ComponentMax(B);
	FinalizeColliderAabb(Col);
	Sim.Colliders.Add(Col);
}

void USlimeSimulationComponent::InvalidateProceduralTerrainCache(UProceduralMeshComponent* Terrain)
{
	check(IsInGameThread());
	SlimeSimulationComponentPrivate::TerrainCaches().Remove(Terrain);
}

void USlimeSimulationComponent::AddProceduralTerrainColliders(UProceduralMeshComponent* Terrain, const TArray<FBox>& QueryBounds)
{
	using namespace SlimeSimulationComponentPrivate;
	if (!IsValid(Terrain) || !Terrain->GetBodySetup()) { return; }
	bool bRebuilt = false;
	const FTerrainCache& Cache = GetTerrainCache(*Terrain, bRebuilt);
	TerrainCacheBuildCount += bRebuilt ? 1 : 0;
	// More than two maximum ballistic steps, even when the actor's flat floor
	// is disabled in flight. It is a finite ground slab, not an infinite plane.
	const double Depth = FMath::Max(120., 80. * SimScale * FixedDeltaTime * 2. + 10.);
	const double Skin = FMath::Max(.25, double(SimScale) * .05);
	TSet<int32> CandidateIndices;
	for (const FBox& Query : QueryBounds)
	{
		const FIntPoint Min = TerrainCell(Query.Min), Max = TerrainCell(Query.Max);
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			if (const TArray<int32>* Cell = Cache.Cells.Find(FIntPoint(X, Y)))
			{
				for (int32 Index : *Cell)
				{
					FBox Slab = Cache.Triangles[Index].Bounds.ExpandBy(Skin);
					Slab.Min.Z -= Depth;
					if (Slab.Intersect(Query)) { CandidateIndices.Add(Index); }
				}
			}
		}
	}
	TArray<int32> SortedIndices = CandidateIndices.Array();
	SortedIndices.Sort();
	for (int32 Index : SortedIndices)
	{
		const FTerrainTriangle& Triangle = Cache.Triangles[Index];
		const FVector& A = Triangle.Vertices[0];
		const FVector Center = (A + Triangle.Vertices[1] + Triangle.Vertices[2]) / 3.;
		TArray<FPlane> Planes;
		Planes.Reserve(5);
		// Plane zero is the contact normal. Vertical side planes only bound the
		// triangle footprint, so an internal mesh edge cannot kick a particle sideways.
		Planes.Emplace(A + Triangle.Normal * Skin, Triangle.Normal);
		Planes.Emplace(A - FVector::UpVector * Depth, -Triangle.Normal);
		for (int32 Edge = 0; Edge < 3; ++Edge)
		{
			const FVector& Start = Triangle.Vertices[Edge];
			const FVector Delta = Triangle.Vertices[(Edge + 1) % 3] - Start;
			FVector Normal(Delta.Y, -Delta.X, 0.);
			Normal.Normalize();
			if (FVector::DotProduct(Normal, Center - Start) > 0.) { Normal *= -1.; }
			Planes.Emplace(Start + Normal * Skin, Normal);
		}
		FBox Bounds = Triangle.Bounds.ExpandBy(Skin);
		Bounds.Min.Z -= Depth;
		AddConvexCollider(FTransform::Identity, Planes, Bounds, true);
	}
}

void USlimeSimulationComponent::GatherWorldColliders()
{
	Sim.Colliders.Reset();
	Sim.ConvexPlanes.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector BoundsMinW = SimToWorld(Recon.MinPos.ComponentMin(CoreSimPos - FVector3f(8.0f)));
	const FVector BoundsMaxW = SimToWorld(Recon.MaxPos.ComponentMax(CoreSimPos + FVector3f(8.0f)));
	const FVector QueryCenter = (BoundsMinW + BoundsMaxW) * 0.5f;
	const FVector QueryExtent = (BoundsMaxW - BoundsMinW).GetAbs() * 0.5f + FVector(100.0);
	TArray<FBox> TerrainQueryBounds;
	// Query each body separately, including independently moving fragments. Do
	// not rasterize the potentially huge empty gap between the core and a fragment.
	const double TravelMargin = 80. * SimScale * (bGPUActive ? .14 : FixedDeltaTime * 2.) + SimScale;
	for (const FSlimeFragmentState& Fragment : GetFragmentStates())
	{
		FBox Swept(Fragment.BoundsMin, Fragment.BoundsMax);
		Swept += Fragment.BoundsMin + Fragment.Velocity * .04;
		Swept += Fragment.BoundsMax + Fragment.Velocity * .04;
		TerrainQueryBounds.Add(Swept.ExpandBy(TravelMargin));
	}
	if (TerrainQueryBounds.IsEmpty()) { TerrainQueryBounds.Add(FBox(QueryCenter - QueryExtent, QueryCenter + QueryExtent)); }
	FBox BroadphaseBounds(QueryCenter - QueryExtent, QueryCenter + QueryExtent);
	// Discover a different floor before a fast fragment reaches it; otherwise
	// expanded triangle queries would never see terrain outside the old overlap.
	for (const FBox& Bounds : TerrainQueryBounds) { BroadphaseBounds += Bounds; }

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (GetBlobCount() <= 1 && StunRemaining <= 0.0f && RecallRemaining <= 0.0f)
	{
		ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	}
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SlimeColliders), false);
	QueryParams.AddIgnoredActor(GetOwner());

	World->OverlapMultiByObjectType(Overlaps, BroadphaseBounds.GetCenter(), FQuat::Identity, ObjectParams,
		FCollisionShape::MakeBox(BroadphaseBounds.GetExtent()), QueryParams);

	// Prefer CharacterMovement floor component when available
	if (const ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		if (const UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			if (Move->CurrentFloor.bBlockingHit)
			{
				FloorComponent = Move->CurrentFloor.HitResult.GetComponent();
			}
		}
	}

	struct FCandidate
	{
		const UPrimitiveComponent* Prim = nullptr;
		float DistSq = 0.0f;
	};
	TArray<FCandidate> Candidates;
	Candidates.Reserve(Overlaps.Num());
	const bool bHasDetachedParticles = bGPUActive || Sim.Particles.ContainsByPredicate([this](const FParticle& Particle)
	{
		return Particle.ID != ControlledComponentIndex || Particle.IsBallistic();
	});

	for (const FOverlapResult& Overlap : Overlaps)
	{
		const UPrimitiveComponent* Prim = Overlap.GetComponent();
		// Query-only hurtboxes and trigger volumes can overlap this query, but
		// only geometry that blocks the character should displace its soft body.
		if (!Prim || !Prim->IsCollisionEnabled() || Prim->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
		{
			continue;
		}
		// IMPORTANT: do NOT skip FloorComponent — on slopes/ramps CurrentFloor IS the slope.
		// Skipping it made particles tunnel through ramps (only a flat FloorY plane remained).
		const FBoxSphereBounds Bounds = Prim->Bounds;
		// Skip true ground slabs whose top is at/below the sim floor plane
		if (!bHasDetachedParticles && Bounds.Origin.Z + Bounds.BoxExtent.Z <= SimOrigin.Z + 5.0
			&& (!FloorComponent.IsValid() || Prim != FloorComponent.Get()))
		{
			continue;
		}
		FCandidate C;
		C.Prim = Prim;
		C.DistSq = FVector::DistSquared(Bounds.Origin, QueryCenter);
		Candidates.Add(C);
	}

	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.DistSq < B.DistSq; });

	// Always collide against the component the capsule is standing on (critical for slopes)
	TArray<UProceduralMeshComponent*> TerrainComponents;
	auto AddPrimCollider = [this, &TerrainComponents](UPrimitiveComponent* Prim)
	{
		if (!Prim || !Prim->IsCollisionEnabled()
			|| Prim->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
		{
			return;
		}
		const FTransform CompXform = Prim->GetComponentTransform();
		const UBodySetup* BodySetup = Prim->GetBodySetup();
		if (BodySetup && BodySetup->GetCollisionTraceFlag() == CTF_UseComplexAsSimple)
		{
			if (auto* Terrain = Cast<UProceduralMeshComponent>(Prim))
			{
				TerrainComponents.AddUnique(Terrain);
				return;
			}
			// Other mesh types retain their existing collision representation;
			// this path has CPU triangle data only for procedural terrain.
		}
		if (Sim.Colliders.Num() >= MaxWorldColliders) { return; }
		bool bAddedAny = false;
		if (BodySetup)
		{
			const FKAggregateGeom& Agg = BodySetup->AggGeom;
			for (const FKBoxElem& Box : Agg.BoxElems)
			{
				const FTransform ElemXform = FTransform(Box.Rotation, FVector(Box.Center)) * CompXform;
				AddBoxCollider(ElemXform, FVector::ZeroVector, FVector(Box.X, Box.Y, Box.Z) * 0.5f);
				bAddedAny = true;
			}
			for (const FKSphereElem& Sphere : Agg.SphereElems)
			{
				AddSphereCollider(CompXform.TransformPosition(Sphere.Center), Sphere.Radius * CompXform.GetMaximumAxisScale());
				bAddedAny = true;
			}
			for (const FKSphylElem& Capsule : Agg.SphylElems)
			{
				const FTransform ElemXform = FTransform(Capsule.Rotation, Capsule.Center) * CompXform;
				AddCapsuleCollider(ElemXform, FVector::ZeroVector, Capsule.Radius, Capsule.Length * 0.5f);
				bAddedAny = true;
			}
			for (const FKConvexElem& Convex : Agg.ConvexElems)
			{
				TArray<FPlane> Planes;
				Convex.GetPlanes(Planes);
				if (Planes.Num() == 0)
				{
					const FBox LocalBounds = Convex.ElemBox;
					AddBoxCollider(CompXform, LocalBounds.GetCenter(), LocalBounds.GetExtent());
					bAddedAny = true;
					continue;
				}
				const FBox WorldBounds = Convex.ElemBox.TransformBy(CompXform);
				AddConvexCollider(CompXform, Planes, WorldBounds);
				bAddedAny = true;
			}
		}
		if (!bAddedAny)
		{
			const FBoxSphereBounds LocalBounds = Prim->GetLocalBounds();
			AddBoxCollider(CompXform, LocalBounds.Origin, LocalBounds.BoxExtent);
		}
	};

	if (FloorComponent.IsValid())
	{
		AddPrimCollider(FloorComponent.Get());
	}

	TSet<const UPrimitiveComponent*> Added;
	if (FloorComponent.IsValid())
	{
		Added.Add(FloorComponent.Get());
	}

	for (const FCandidate& Cand : Candidates)
	{
		if (Added.Contains(Cand.Prim))
		{
			continue;
		}
		Added.Add(Cand.Prim);
		AddPrimCollider(const_cast<UPrimitiveComponent*>(Cand.Prim));
	}
	// The ordinary primitive budget must not silently discard supporting
	// triangles. Spatially indexed local terrain is appended once per component.
	for (UProceduralMeshComponent* Terrain : TerrainComponents) { AddProceduralTerrainColliders(Terrain, TerrainQueryBounds); }
}

void USlimeSimulationComponent::UpdateSurfaceMesh()
{
	if (bGPUActive) { OnHitGeometryUpdated.Broadcast(); return; }
	if (!MeshComponent)
	{
		OnHitGeometryUpdated.Broadcast();
		return;
	}

	TArray<int32> VertexComponents;
	MarchingCubes.Triangulate(Recon.Keys, Recon.GridLut, Recon.GridBlurred, Threshold, MCVertices, MCNormals, &Recon.GridID, &VertexComponents);
	int32 FlashComponent = INDEX_NONE;
	for (const FParticle& Particle : Sim.Particles)
	{
		if ((Particle.Flags & ParticleFlag_HitFlashAnchor) != 0)
		{
			FlashComponent = (Particle.Flags & ParticleFlag_HitFlashFollowsMain) != 0 ? ControlledComponentIndex : Particle.ID;
			break;
		}
	}

	const int32 NumVerts = MCVertices.Num();
	MeshVertices.SetNumUninitialized(NumVerts, EAllowShrinking::No);
	MeshNormals.SetNumUninitialized(NumVerts, EAllowShrinking::No);
	MeshIndices.SetNumUninitialized(NumVerts, EAllowShrinking::No);
	TArray<FVector2D> SurfaceUVs;
	SurfaceUVs.SetNumUninitialized(NumVerts);

	// Convert sim (Y-up) -> world (Z-up). The axis swap mirrors the geometry, which flips
	// the winding back to the original table order.
	ParallelFor(NumVerts, [this, &SurfaceUVs, &VertexComponents, FlashComponent](int32 I)
	{
		const FVector3f SimPos = Recon.MinPos + MCVertices[I];
		MeshVertices[I] = SimToWorld(SimPos);
		const FVector3f N = MCNormals[I];
		MeshNormals[I] = FVector(N.X, N.Z, N.Y);
		SurfaceUVs[I] = FVector2D(FlashComponent != INDEX_NONE && VertexComponents[I] == FlashComponent ? float(HitFlashToken) : 0.f, 0.f);
	});

	for (int32 I = 0; I < NumVerts; I += 3)
	{
		if (bFlipWinding)
		{
			MeshIndices[I] = I;
			MeshIndices[I + 1] = I + 2;
			MeshIndices[I + 2] = I + 1;
		}
		else
		{
			MeshIndices[I] = I;
			MeshIndices[I + 1] = I + 1;
			MeshIndices[I + 2] = I + 2;
		}
	}

	MeshComponent->CreateMeshSection_LinearColor(0, MeshVertices, MeshIndices, MeshNormals,
		SurfaceUVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);

	UMaterialInterface* RenderMaterial = RenderMaterialOverride ? RenderMaterialOverride.Get() : SlimeMaterial.Get();
	if (RenderMaterial && MeshComponent->GetMaterial(0) != RenderMaterial)
	{
		MeshComponent->SetMaterial(0, RenderMaterial);
	}
	OnHitGeometryUpdated.Broadcast();
}

