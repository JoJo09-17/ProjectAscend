#include "Character/Enemy/AscendSlimeCharacter.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystem/Data/AscendAbilitySet.h"
#include "AscendGameplayTags.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeProfile.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/Slime/AscendSlimeProfile.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProceduralMeshComponent.h"
#include "TimerManager.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Net/UnrealNetwork.h"
#include "UI/AscendAbilitySystemWidget.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

AAscendSlimeCharacter::AAscendSlimeCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	CombatStyle = EAscendEnemyCombatStyle::Melee;
	Tags.AddUnique(TEXT("slime"));
	GetCapsuleComponent()->InitCapsuleSize(34.f, 44.f);
	GetMesh()->SetVisibility(false);
	GetMesh()->SetHiddenInGame(true);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->MaxWalkSpeed = 220.f;
	GetCharacterMovement()->MaxAcceleration = 900.f;
	GetCharacterMovement()->bRunPhysicsWithNoController = true;

	SlimeHurtbox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("SlimeHurtbox"));
	SlimeHurtbox->SetupAttachment(GetCapsuleComponent());
	SlimeHurtbox->InitCapsuleSize(60.f, 90.f);
	SlimeHurtbox->SetRelativeLocation(FVector(0, 0, 90.f - 44.f));
	SlimeHurtbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SlimeHurtbox->SetCollisionObjectType(ECC_Pawn);
	SlimeHurtbox->SetCollisionResponseToAllChannels(ECR_Overlap);
	SlimeHurtbox->SetGenerateOverlapEvents(false);
	SlimeHurtbox->SetCanEverAffectNavigation(false);

	SlimeSurface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SlimeSurface"));
	SlimeSurface->SetupAttachment(GetCapsuleComponent());
	// The imported reconstruction emits world-space vertices.
	SlimeSurface->SetAbsolute(true, true, true);
	SlimeSurface->SetWorldTransform(FTransform::Identity);
	SlimeSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SlimeSurface->SetCanEverAffectNavigation(false);
	SlimeSurface->bUseAsyncCooking = true;
	SlimeSurface->bCastVolumetricTranslucentShadow = true;
	SlimeSimulation = CreateDefaultSubobject<USlimeSimulationComponent>(TEXT("SlimeSimulation"));
	SlimeSimulation->AddTickPrerequisiteActor(this);

	WorldHealthBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("WorldHealthBar"));
	WorldHealthBar->SetupAttachment(GetCapsuleComponent());
	WorldHealthBar->SetWidgetSpace(EWidgetSpace::Screen);
	WorldHealthBar->SetDrawSize(FVector2D(180, 180));
	WorldHealthBar->SetRelativeLocation(FVector(0, 0, 100));
}

const UAscendSlimeProfile* AAscendSlimeCharacter::GetSlimeProfile() const
{
	const auto* Profile = Cast<UAscendSlimeProfile>(Super::GetResolvedCharacterProfile());
	return Profile ? Profile : GetDefault<UAscendSlimeProfile>();
}

UAscendCharacterProfile* AAscendSlimeCharacter::GetResolvedCharacterProfile() const
{
	if (auto* Profile = Super::GetResolvedCharacterProfile()) { return Profile; }
	return GetMutableDefault<UAscendSlimeProfile>();
}

bool AAscendSlimeCharacter::ApplyCharacterProfile()
{
	if (!Super::ApplyCharacterProfile()) { return false; }
	ConfigureHurtbox();
	const auto* Settings = GetSlimeProfile();
	// Spawn-time configuration must not resize or rebase an already-fused body.
	if (!HasActorBegunPlay())
	{
		SlimeSimulation->InitialParticleCount = FMath::Clamp(Settings->ParticleCount, 128, 8192);
		SlimeSimulation->bUseGPU = Settings->bUseGPU;
		SlimeSimulation->SimScale = FMath::Clamp(Settings->SimScale, 1.f, 100.f);
		SlimeSimulation->Gravity = FMath::Clamp(Settings->Gravity, -10.f, 10.f);
		SlimeSimulation->ViscosityStrength = FMath::Clamp(Settings->ViscosityStrength, 0.f, 100.f);
		SlimeSimulation->Concentration = FMath::Clamp(Settings->Concentration, 0.1f, 100.f);
		SlimeSimulation->RestHeight = FMath::Clamp(Settings->RestHeight, 0.5f, 10.f);
		SlimeSimulation->UpwardRestore = FMath::Clamp(Settings->UpwardRestore, 0.f, 50.f);
		SlimeSimulation->CoreFraction = FMath::Clamp(Settings->CoreFraction, 0.05f, 0.9f);
		SlimeSimulation->CoreImpulseResistance = FMath::Clamp(Settings->CoreImpulseResistance, 0.f, 1.f);
		SlimeSimulation->ColliderFriction = FMath::Clamp(Settings->ColliderFriction, 0.f, 1.f);
		SlimeSimulation->MaxBodyHeightWorld = FMath::Clamp(Settings->MaxBodyHeightWorld, 50.f, 500.f);
		SlimeSimulation->LandingSquashStrength = FMath::Clamp(Settings->LandingSquashStrength, 0.f, 2.f);
		SlimeSimulation->LandingSettleDuration = FMath::Clamp(Settings->LandingSettleDuration, 0.f, 6.f);
		SlimeSimulation->SpreadConcentration = FMath::Clamp(Settings->SpreadConcentration, 0.f, 100.f);
		SlimeSimulation->SpreadRecoverDuration = FMath::Clamp(Settings->SpreadRecoverDuration, 0.2f, 4.f);
		SlimeSimulation->Threshold = FMath::Clamp(Settings->Threshold, 0.05f, 5.f);
		SlimeSimulation->bUseAnisotropic = Settings->bUseAnisotropic;
		SlimeSimulation->MinFragmentCells = FMath::Clamp(Settings->MinFragmentCells, 1, 1024);
		SlimeSimulation->SplitCooldown = FMath::Clamp(Settings->SplitCooldown, 0.f, 10.f);
		SlimeSimulation->CutPlaneWidth = FMath::Clamp(Settings->CutPlaneWidth, 1.f, 200.f);
	}
	AwarenessRange = FMath::Max(Settings->AwarenessRadius, 100.f);
	MeleeAttackRange = FMath::Max(Settings->AttackDistance, 1.f);
	MeleeAttackCooldown = FMath::Max(Settings->AttackCooldown, .1f);
	if (Settings->SlimeMaterial)
	{
		SlimeSimulation->SlimeMaterial = Settings->SlimeMaterial;
		SlimeSurface->SetMaterial(0, Settings->SlimeMaterial);
	}
	return true;
}

UAscendMaterialController* AAscendSlimeCharacter::GetHitReactionMaterial() const
{
	return GetSlimeProfile()->HitReactionMaterial;
}

float AAscendSlimeCharacter::GetReceivedHitFeedbackScale() const
{
	return FMath::Clamp(GetSlimeProfile()->HitFeedbackScale, 0.f, 3.f);
}

void AAscendSlimeCharacter::BindSlimeHitMaterial()
{
	if (!MaterialController || GetNetMode() == NM_DedicatedServer) { return; }
	UMeshComponent* Surface = SlimeSimulation->GetRenderedSurface();
	if (!Surface || (MaterialSurface == Surface && Surface->GetMaterial(0) == MaterialController->GetDynamicMaterial(0))) { return; }
	ClearHitReactionMaterial();
	SlimeSimulation->SetRenderMaterialOverride(nullptr);
	MaterialSurface = Surface;
	if (MaterialController->InitializeMaterials(Surface))
	{
		SlimeSimulation->SetRenderMaterialOverride(MaterialController->GetDynamicMaterial(0));
	}
}

void AAscendSlimeCharacter::ConfigureHurtbox()
{
	if (!SlimeHurtbox) { return; }
	const auto* Settings = GetSlimeProfile();
	const float Scale = FMath::Max(FusionBodyScale, 1.f);
	const float Radius = FMath::Max(Settings->HurtboxRadius, 1.f) * Scale;
	const float HalfHeight = FMath::Max(Settings->HurtboxHalfHeight * Scale, Radius);
	SlimeHurtbox->SetCapsuleSize(Radius, HalfHeight);
	// Both capsules inherit the same actor scale; align their local-space bottoms.
	SlimeHurtbox->SetRelativeLocation(FVector(0, 0, HalfHeight - GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	SlimeHurtbox->SetCollisionEnabled(IsDead() || bFusionConsumed ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	SlimeHurtbox->SetCollisionObjectType(ECC_Pawn);
	SlimeHurtbox->SetCollisionResponseToAllChannels(ECR_Overlap);
	SlimeHurtbox->SetGenerateOverlapEvents(false);
	SlimeHurtbox->SetCanEverAffectNavigation(false);
	if (WorldHealthBar) { WorldHealthBar->SetRelativeLocation(FVector(0, 0, 100.f * Scale)); }
}

void AAscendSlimeCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAscendSlimeCharacter, FusionBodyScale);
}

void AAscendSlimeCharacter::DisableSlimeHitProxies()
{
	for (UBoxComponent* Proxy : BodyHitProxies)
	{
		if (Proxy) { Proxy->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	}
}

void AAscendSlimeCharacter::RefreshSlimeHitProxies()
{
	if (!HasActorBegunPlay() || IsDead() || bFusionConsumed || IsActorBeingDestroyed() || !SlimeSimulation->IsActive() ||
		SlimeHurtbox->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
	{
		DisableSlimeHitProxies();
		return;
	}
	BindSlimeHitMaterial();
	TArray<FBox> Bounds;
	SlimeSimulation->GetHitProxyWorldBounds(Bounds);
	for (int32 Index = 0; Index < Bounds.Num(); ++Index)
	{
		if (!BodyHitProxies.IsValidIndex(Index))
		{
			auto* Proxy = NewObject<UBoxComponent>(this);
			Proxy->SetupAttachment(GetCapsuleComponent());
			// Particle positions are already in world space; root hops must not
			// also translate detached fragments' hit volumes.
			Proxy->SetAbsolute(true, true, true);
			Proxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Proxy->SetCollisionObjectType(ECC_Pawn);
			Proxy->SetCollisionResponseToAllChannels(ECR_Overlap);
			Proxy->SetGenerateOverlapEvents(false);
			Proxy->SetCanEverAffectNavigation(false);
			Proxy->ComponentTags.Add(TEXT("SlimeBodyHitProxy"));
			Proxy->SetHiddenInGame(true);
			Proxy->RegisterComponent();
			BodyHitProxies.Add(Proxy);
		}
		UBoxComponent* Proxy = BodyHitProxies[Index];
		if (!Bounds[Index].IsValid) { Proxy->SetCollisionEnabled(ECollisionEnabled::NoCollision); continue; }
		const FVector Extent = Bounds[Index].GetExtent() + FVector(FMath::Max(GetSlimeProfile()->HitProxyPadding, 0.f));
		Proxy->SetBoxExtent(Extent.ComponentMax(FVector(1.f)), false);
		Proxy->SetWorldTransform(FTransform(FQuat::Identity, Bounds[Index].GetCenter(), FVector::OneVector), false, nullptr, ETeleportType::TeleportPhysics);
		Proxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	for (int32 Index = Bounds.Num(); Index < BodyHitProxies.Num(); ++Index)
	{
		BodyHitProxies[Index]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AAscendSlimeCharacter::OnRep_FusionBodyScale()
{
	ConfigureHurtbox();
}

void AAscendSlimeCharacter::UpdateSlimeFusion()
{
	if (!HasAuthority() || IsDead() || bFusionInProgress || bFusionConsumed || !GetSlimeProfile()->bEnableFusion) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextFusionScanAt) { return; }
	NextFusionScanAt = Now + .1;
	const float Radius = FMath::Max(GetSlimeProfile()->FusionRadius, 0.f);
	if (Radius <= 0.f) { return; }
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius),
		FCollisionQueryParams(SCENE_QUERY_STAT(SlimeFusion), false, this));
	TArray<AAscendSlimeCharacter*> Candidates;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (auto* Other = Cast<AAscendSlimeCharacter>(Overlap.GetActor()); IsValid(Other) && Other != this)
		{
			Candidates.AddUnique(Other);
		}
	}
	Candidates.Sort([](const AAscendSlimeCharacter& A, const AAscendSlimeCharacter& B) { return A.GetUniqueID() < B.GetUniqueID(); });
	for (AAscendSlimeCharacter* Other : Candidates)
	{
		// Failed/blocked candidates must not prevent another valid neighbour from fusing.
		TryFuseWith(Other);
		if (IsDead() || bFusionConsumed || IsActorBeingDestroyed()) { break; }
	}
}

bool AAscendSlimeCharacter::TryFuseWith(AAscendSlimeCharacter* Other)
{
	if (!HasAuthority() || !IsValid(Other) || Other == this || Other->GetWorld() != GetWorld() || !Other->HasAuthority() ||
		!HasActorBegunPlay() || !Other->HasActorBegunPlay() || IsDead() || Other->IsDead() ||
		IsActorBeingDestroyed() || Other->IsActorBeingDestroyed() || bFusionConsumed || Other->bFusionConsumed ||
		bFusionInProgress || Other->bFusionInProgress ||
		!GetSlimeProfile()->bEnableFusion || !Other->GetSlimeProfile()->bEnableFusion) { return false; }
	if (GetUniqueID() > Other->GetUniqueID()) { return Other->TryFuseWith(this); }
	const float Radius = FMath::Min(GetSlimeProfile()->FusionRadius, Other->GetSlimeProfile()->FusionRadius);
	if (Radius <= 0.f || FVector::DistSquared(GetActorLocation(), Other->GetActorLocation()) > FMath::Square(Radius)) { return false; }
	FCollisionObjectQueryParams Obstacles;
	Obstacles.AddObjectTypesToQuery(ECC_WorldStatic); Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SlimeFusionCover), false, this);
	Query.AddIgnoredActor(Other);
	if (FAscendCombatOcclusion::IsBlocked(GetWorld(), GetActorLocation(), Other->GetActorLocation(), Obstacles, Query)) { return false; }
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	UAbilitySystemComponent* OtherASC = Other->GetAbilitySystemComponent();
	if (!ASC || !OtherASC) { return false; }
	const float Health = ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
	const float OtherHealth = OtherASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
	const float CombinedHealth = Health + OtherHealth;
	const float CombinedMaxHealth = ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute()) +
		OtherASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute());
	if (Health <= 0.f || OtherHealth <= 0.f || !FMath::IsFinite(CombinedHealth) || !FMath::IsFinite(CombinedMaxHealth)) { return false; }
	TGuardValue<bool> LockSurvivor(bFusionInProgress, true);
	TGuardValue<bool> LockDonor(Other->bFusionInProgress, true);
	if (!SlimeSimulation->AbsorbSimulation(Other->SlimeSimulation)) { return false; }
	Other->bFusionConsumed = true;
	CancelActionsForFusion();
	Other->CancelActionsForFusion();
	// MaxHealth adjusts Health proportionally in the shared attribute set. Write
	// the cached sum afterwards so neither wounded slime is healed by the merge.
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), CombinedMaxHealth);
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), CombinedHealth);
	FusionBodyScale = SlimeSimulation->GetSimulationVolumeScale();
	ConfigureHurtbox();
	MulticastSlimeFusion(Other, FusionBodyScale, CombinedHealth, CombinedMaxHealth);
	ForceNetUpdate();
	// Absorption is not a kill: no death ability, rewards, energy drops or death delegate.
	Other->Destroy();
	return true;
}

void AAscendSlimeCharacter::CancelActionsForFusion()
{
	const bool bAirborne = GetCharacterMovement()->IsFalling();
	const FVector AirborneVelocity = GetVelocity();
	const bool bAirborneHop = bHopInFlight && bAirborne;
	CancelSlimeAttack();
	bHopWindup = false; bHopInFlight = bAirborneHop; HopLaunchAt = 0.;
	SlimeSimulation->SetHopCompression(false);
	GetCharacterMovement()->ClearAccumulatedForces();
	if (GetController()) { GetController()->StopMovement(); }
	// Let an existing airborne arc land normally, but discard queued takeoffs.
	if (bAirborne) { GetCharacterMovement()->Velocity = AirborneVelocity; }
	else { GetCharacterMovement()->StopMovementImmediately(); }
	ConsumeMovementInputVector();
	NextHopAt = GetWorld()->GetTimeSeconds() + FMath::Max(GetSlimeProfile()->HopRestDuration, .05f);
	NextAttackAt = FMath::Max(NextAttackAt, GetWorld()->GetTimeSeconds() + .1);
}

void AAscendSlimeCharacter::MulticastSlimeFusion_Implementation(AAscendSlimeCharacter* Other, float BodyScale, float Health, float MaxHealth)
{
	if (!HasAuthority())
	{
		if (IsValid(Other) && !Other->bFusionConsumed)
		{
			SlimeSimulation->AbsorbSimulation(Other->SlimeSimulation);
			Other->bFusionConsumed = true;
			Other->CancelActionsForFusion();
			Other->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Other->SlimeHurtbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Other->SlimeSimulation->Deactivate();
			Other->SetActorHiddenInGame(true);
			Other->SetActorTickEnabled(false);
		}
		CancelActionsForFusion();
		if (auto* ASC = GetAbilitySystemComponent())
		{
			ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), MaxHealth);
			ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), Health);
		}
	}
	FusionBodyScale = BodyScale;
	ConfigureHurtbox();
}

void AAscendSlimeCharacter::InitializeGAS()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	// Attributes must exist before the shared initializer applies any authored effect.
	if (ASC && !ASC->GetSet<UAscendAttributeSet>()) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(this)); }
	Super::InitializeGAS();
	ASC = GetAbilitySystemComponent();
	if (!HasAuthority() || !ASC || bSlimeAttributesInitialized) { return; }
	bSlimeAttributesInitialized = true;
	if (!DefaultAttributes && (!AbilitySet || !AbilitySet->HasAttributeInitializers()))
	{
		const float Health = FMath::Max(GetSlimeProfile()->MaxHealth, 1.f);
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), Health);
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), Health);
	}
}

void AAscendSlimeCharacter::BeginPlay()
{
	// Reapply native collision rules to instances placed before this component existed.
	ConfigureHurtbox();
	SlimeSurface->SetWorldTransform(FTransform::Identity);
	SlimeSimulation->SetRenderComponents(SlimeSurface);
	SlimeSimulation->OnHitGeometryUpdated.AddUObject(this, &AAscendSlimeCharacter::RefreshSlimeHitProxies);
	Super::BeginPlay();
	SlimeSimulation->ApplyRenderMaterials();
	RefreshSlimeHitProxies();
	GetCharacterMovement()->AirControl = 0.f;
	GetCharacterMovement()->FallingLateralFriction = 0.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 0.f;
	NextHopAt = GetWorld()->GetTimeSeconds() + GetSlimeProfile()->HopRestDuration;
	NextFusionScanAt = GetWorld()->GetTimeSeconds() + .1;
	WorldHealthBar->InitWidget();
	if (auto* UI = Cast<UAscendAbilitySystemWidget>(WorldHealthBar->GetUserWidgetObject()))
	{
		UI->InitializeAbilitySystemWidget(GetAbilitySystemComponent());
	}
}

void AAscendSlimeCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead() || bFusionConsumed) { return; }
	if (!IsHidden() && WorldHealthBar->IsVisible())
	{
		if (auto* UI = Cast<UAscendAbilitySystemWidget>(WorldHealthBar->GetUserWidgetObject());
			UI && UI->GetOwnerAbilitySystemComponent() != GetAbilitySystemComponent())
		{
			UI->InitializeAbilitySystemWidget(GetAbilitySystemComponent());
		}
	}
	LastVelocity = GetVelocity();
	if (HasAuthority())
	{
		UpdateSlimeFusion();
		if (IsDead() || bFusionConsumed || IsActorBeingDestroyed()) { return; }
		const FVector Center = SlimeSimulation->GetControlledCenterWorld();
		const FVector Location = GetActorLocation();
		const FVector Offset = Location - Center;
		const float Limit = FMath::Max(GetSlimeProfile()->MaxAnchorDistance, 10.f);
		if (!GetCharacterMovement()->IsFalling() && !bHopInFlight && GetNetMode() != NM_DedicatedServer && SlimeSimulation->IsActive() && Offset.SizeSquared2D() > FMath::Square(Limit))
		{
			const FVector Clamped = Center + Offset.GetSafeNormal2D() * Limit;
			SetActorLocation(FVector(Clamped.X, Clamped.Y, Location.Z), true);
		}
		UpdateSlimeAttack();
	}
	SlimeSimulation->SetCoreState(GetActorLocation(), GetVelocity());
}

void AAscendSlimeCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const bool bWasHop = bHopInFlight;
	bHopInFlight = false;
	NextHopAt = GetWorld()->GetTimeSeconds() + FMath::Max(GetSlimeProfile()->HopRestDuration, .05f);
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();
	const float ImpactSpeed = FMath::Abs(LastVelocity.Z);
	// Ordinary hops already squash against geometry. The source component's
	// extra fall splat is deliberately much softer/slower and flattens repeat hops.
	if (!IsDead() && (!bWasHop || ImpactSpeed > GetSlimeProfile()->HopVerticalSpeed * 1.25f))
	{
		SlimeSimulation->ApplyLandingSquash(ImpactSpeed);
	}
}

void AAscendSlimeCharacter::CancelSlimeHop()
{
	if (bHopWindup && HasAuthority()) { MulticastSlimeHopPose(false); }
	bHopWindup = false;
	if (bHopInFlight && !GetCharacterMovement()->IsFalling())
	{
		// Withdraw only our queued takeoff; ordinary cancellation must not erase
		// a stagger/knockback launch supplied by another combat system.
		GetCharacterMovement()->ClearAccumulatedForces();
		bHopInFlight = false;
	}
	ConsumeMovementInputVector();
}

void AAscendSlimeCharacter::UpdateSlimeHop(AActor* Target)
{
	if (!HasAuthority() || !GetWorld()) { return; }
	if (!IsValid(Target) || IsDead() || bFusionConsumed || bFusionInProgress || IsStaggered() || IsHitReacting() || bAttackActive ||
		(MeleeCombat && MeleeCombat->IsAttackMovementLocked())) { CancelSlimeHop(); return; }
	auto* Movement = GetCharacterMovement();
	if (bHopInFlight || Movement->IsFalling()) { return; }
	Movement->StopMovementImmediately();
	ConsumeMovementInputVector();
	if (!Movement->IsMovingOnGround()) { CancelSlimeHop(); return; }
	const auto* Settings = GetSlimeProfile();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextHopAt) { return; }
	if (!bHopWindup)
	{
		bHopWindup = true;
		HopLaunchAt = Now + FMath::Max(Settings->HopWindupDuration, .01f);
		MulticastSlimeHopPose(true);
		return;
	}
	if (Now < HopLaunchAt) { return; }
	FVector Destination = Target->GetActorLocation();
	// Use a navigation corner to steer each hop, never a walking path-following request.
	if (auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation Start, End;
		const FVector Extent(100, 100, 250);
		if (Nav->ProjectPointToNavigation(GetActorLocation(), Start, Extent) &&
			Nav->ProjectPointToNavigation(Destination, End, Extent))
		{
			const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Start.Location, End.Location, this);
			if (!Path || !Path->IsValid() || Path->PathPoints.Num() < 2)
			{
				CancelSlimeHop(); NextHopAt = Now + Settings->HopRestDuration; return;
			}
			Destination = Path->PathPoints[1];
		}
	}
	const FVector Offset = Destination - GetActorLocation();
	const float FlightTime = 2.f * Settings->HopVerticalSpeed / FMath::Max(FMath::Abs(Movement->GetGravityZ()), 1.f);
	const float TargetDistance = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation());
	const float Travel = FMath::Min(Offset.Size2D(), FMath::Max(0.f, TargetDistance - Settings->AttackDistance * .7f));
	const float Speed = FMath::Min(Settings->HopHorizontalSpeed, Travel / FMath::Max(FlightTime, .1f));
	bHopWindup = false;
	bHopInFlight = true;
	MulticastSlimeHopPose(false);
	LaunchCharacter(Offset.GetSafeNormal2D() * Speed + FVector(0, 0, Settings->HopVerticalSpeed), true, true);
}

bool AAscendSlimeCharacter::IsHitReacting() const
{
	return !IsDead() && GetWorld() && GetWorld()->GetTimeSeconds() < HitReactUntil;
}

bool AAscendSlimeCharacter::StartSlimeAttack(AActor* Target)
{
	if (!HasAuthority() || !GetWorld() || IsDead() || bFusionConsumed || bFusionInProgress || IsStaggered() || IsHitReacting() || bAttackActive || bHopInFlight || GetCharacterMovement()->IsFalling() ||
		!IsValid(Target) || Target == this || Target->IsActorBeingDestroyed() ||
		GetWorld()->GetTimeSeconds() < NextAttackAt || (MeleeCombat && MeleeCombat->IsAttackMovementLocked())) { return false; }
	if (const auto* Character = Cast<AAscendCharacterBase>(Target); Character && Character->IsDead()) { return false; }
	if (!UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)) { return false; }
	const FVector Offset = Target->GetActorLocation() - GetActorLocation();
	if (Offset.SizeSquared2D() > FMath::Square(GetSlimeProfile()->AttackDistance) || FMath::Abs(Offset.Z) > 120.f) { return false; }
	if (!Offset.IsNearlyZero()) { SetActorRotation(Offset.GetSafeNormal2D().Rotation()); }
	const auto* Settings = GetSlimeProfile();
	const float Speed = GetCombatAttackSpeed();
	const double Now = GetWorld()->GetTimeSeconds();
	HitAt = Now + FMath::Max(Settings->AttackWindup, .01f) / Speed;
	RecoveryAt = HitAt + FMath::Max(Settings->AttackRecovery, .01f) / Speed;
	NextAttackAt = FMath::Max(RecoveryAt, Now + FMath::Max(Settings->AttackCooldown, .1f) / Speed);
	CancelSlimeHop();
	AttackTarget = Target;
	bAttackActive = true;
	bHitResolved = false;
	if (MeleeCombat) { MeleeCombat->LockAttackMovement(); }
	MulticastSlimePose(true);
	return true;
}

void AAscendSlimeCharacter::UpdateSlimeAttack()
{
	if (!bAttackActive) { return; }
	const auto* Character = Cast<AAscendCharacterBase>(AttackTarget.Get());
	if (IsDead() || IsStaggered() || IsHitReacting() || !AttackTarget.IsValid() ||
		AttackTarget->IsActorBeingDestroyed() || (Character && Character->IsDead()))
	{
		CancelSlimeAttack();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bHitResolved && Now >= HitAt)
	{
		// Retire the one damage event before applying GAS, which may synchronously kill an actor.
		bHitResolved = true;
		MulticastSlimePose(false);
		ResolveSlimeHit();
	}
	if (Now >= RecoveryAt) { CancelSlimeAttack(); }
}

void AAscendSlimeCharacter::ResolveSlimeHit()
{
	AActor* Target = AttackTarget.Get();
	if (!Target || IsDead() || IsStaggered() || IsHitReacting()) { return; }
	const auto* Settings = GetSlimeProfile();
	const FVector Origin = GetActorLocation();
	const FVector HitCenter = Origin + GetActorForwardVector() * Settings->HitForwardOffset;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SlimeAttack), false, this);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, HitCenter, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(FMath::Max(Settings->HitRadius, 1.f)), Query);
	if (!Overlaps.ContainsByPredicate([Target](const FOverlapResult& Hit) { return Hit.GetActor() == Target; })) { return; }
	Query.AddIgnoredActor(Target);
	FCollisionObjectQueryParams Cover;
	Cover.AddObjectTypesToQuery(ECC_WorldStatic); Cover.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (FAscendCombatOcclusion::IsBlocked(GetWorld(), Origin, Target->GetActorLocation(), Cover, Query)) { return; }
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponent();
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if (!SourceASC || !TargetASC) { return; }
	FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
	Context.AddInstigator(this, this);
	FHitResult Hit(Target, Cast<UPrimitiveComponent>(Target->GetRootComponent()), Target->GetActorLocation(), -GetActorForwardVector());
	Context.AddHitResult(Hit);
	FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, FMath::Max(Settings->AttackDamage, 0.f));
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
	}
}

void AAscendSlimeCharacter::CancelSlimeAttack()
{
	CancelSlimeHop();
	const bool bWasActive = bAttackActive;
	bAttackActive = false; bHitResolved = true; AttackTarget.Reset();
	if (bWasActive && MeleeCombat) { MeleeCombat->UnlockAttackMovement(); }
	if (bWasActive && HasAuthority()) { MulticastSlimePose(false); }
}

void AAscendSlimeCharacter::InterruptCombatForStagger()
{
	CancelSlimeAttack();
	Super::InterruptCombatForStagger();
}

void AAscendSlimeCharacter::HandleDamageReaction(AActor* DamageSource, const FHitResult* Hit)
{
	if (!HasAuthority() || IsDead() || bFusionConsumed || !GetWorld()) { return; }
	CancelSlimeAttack();
	HitReactUntil = GetWorld()->GetTimeSeconds() + FMath::Max(GetSlimeProfile()->HitStunDuration, 0.f);
	if (CrowdControl) { CrowdControl->ApplyStagger(GetSlimeProfile()->HitStunDuration, FVector::ZeroVector); }
	if (GetController()) { GetController()->StopMovement(); }
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();
	PlaySlimeHitImpact(DamageSource, Hit);
}

void AAscendSlimeCharacter::HandleOutOfHealth(const FAscendAttributeSetExecutionData& ExecutionData)
{
	if (bFusionConsumed) { return; }
	// The shared attribute set only calls HandleDamageReaction for surviving hits.
	// Deliver the fatal impact before the base class marks this enemy dead.
	if (HasAuthority() && !IsDead() && ExecutionData.Context.IsValid())
	{
		CancelSlimeAttack();
		AActor* Causer = ExecutionData.Context.GetEffectCauser();
		PlaySlimeHitImpact(Causer ? Causer : ExecutionData.SourceActor.Get(), ExecutionData.Context.GetHitResult());
	}
	Super::HandleOutOfHealth(ExecutionData);
}

void AAscendSlimeCharacter::PlaySlimeHitImpact(AActor* DamageSource, const FHitResult* Hit)
{
	FVector Direction = DamageSource ? (GetActorLocation() - DamageSource->GetActorLocation()).GetSafeNormal2D() : -GetActorForwardVector();
	FVector Point = GetActorLocation();
	if (Hit)
	{
		// An initial overlap has no unique contact face. Its real sweep center
		// still identifies the struck fragment, even far from the character root.
		Point = Hit->bStartPenetrating ? Hit->Location : Hit->ImpactPoint;
		const FVector SweepDirection = (Hit->TraceEnd - Hit->TraceStart).GetSafeNormal();
		if (!SweepDirection.IsNearlyZero()) { Direction = SweepDirection; }
		else if (!Hit->ImpactNormal.IsNearlyZero()) { Direction = -Hit->ImpactNormal.GetSafeNormal(); }
	}
	const auto* SourceCharacter = Cast<AAscendCharacterBase>(DamageSource);
	const UAscendMeleeCombatComponent* SourceCombat = SourceCharacter ? SourceCharacter->MeleeCombat.Get() : nullptr;
	// Projectiles retain their projectile actor as effect causer. A saber
	// owner's unrelated spell must not become a blade cut just from its profile.
	const bool bBladeHit = Hit && SourceCombat && SourceCombat->Profile &&
		SourceCombat->Profile->CombatStyle == EAscendCombatProfileStyle::Saber && SourceCombat->IsAttacking() &&
		(SourceCombat->IsDamageWindowOpen() || SourceCombat->IsBladeInFlight());
	MulticastSlimeHit(Point, Direction, bBladeHit);
}

void AAscendSlimeCharacter::MulticastSlimeHopPose_Implementation(bool bWindup)
{
	if (!IsDead() && !bFusionConsumed) { SlimeSimulation->SetHopCompression(bWindup); }
}

void AAscendSlimeCharacter::MulticastSlimePose_Implementation(bool bWindup)
{
	if (!IsDead() && !bFusionConsumed) { SlimeSimulation->SetSpread(bWindup); }
}

void AAscendSlimeCharacter::MulticastSlimeHit_Implementation(FVector Point, FVector Direction, bool bBladeHit)
{
	if (IsDead() || bFusionConsumed) { return; }
	const auto* Settings = GetSlimeProfile();
	HitReactUntil = GetWorld()->GetTimeSeconds() + FMath::Max(Settings->HitStunDuration, 0.f);
	BindSlimeHitMaterial();
	const int32 FlashToken = SlimeSimulation->SelectHitFlashTarget(Point, Settings->HitSplitRadius);
	if (UMeshComponent* Surface = SlimeSimulation->GetRenderedSurface())
	{
		Surface->SetCustomPrimitiveDataFloat(0, float(FlashToken));
	}
	PlayHitReactionMaterial();
	// Project forgiving/high hurtbox contacts onto the nearest actual blob.
	// Crucially, a detached fragment keeps its own impact instead of hitting the root body.
	FVector BodyPoint;
	// GPU commands resolve the selected body's current center when they execute.
	// Keep the original world contact here so delayed CPU observations cannot retarget a cut.
	if (!SlimeSimulation->IsGPUActive() && SlimeSimulation->ResolveHitPoint(Point, BodyPoint)) { Point = BodyPoint; }
	Direction = Direction.GetSafeNormal();
	SlimeSimulation->ApplyHitImpulse(Point, Direction, Settings->HitSplitRadius, Settings->HitImpulseSpeed);
	if (bBladeHit && Settings->bCutOnBladeHits && Settings->HitSplitStrength > 0.f)
	{
		SlimeSimulation->ForceCutSplit(Point, Direction, Settings->HitSplitRadius, Settings->HitSplitStrength, Settings->bBladeCutsIgnoreCooldown);
	}
}

void AAscendSlimeCharacter::HandleDeathStarted()
{
	CancelSlimeAttack(); HitReactUntil = 0.;
	Super::HandleDeathStarted();
	MulticastSlimeDeath();
}

void AAscendSlimeCharacter::MulticastSlimeDeath_Implementation()
{
	bAttackActive = false; bHitResolved = true; AttackTarget.Reset(); HitReactUntil = 0.;
	if (GetController()) { GetController()->StopMovement(); GetController()->SetActorTickEnabled(false); }
	if (MeleeCombat) { MeleeCombat->UnlockAttackMovement(); }
	ConsumeMovementInputVector();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SlimeHurtbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DisableSlimeHitProxies();
	WorldHealthBar->SetVisibility(false);
	SlimeSimulation->SetSpread(false);
	SlimeSimulation->SetRecalling(false);
	SlimeSimulation->SetCoreState(GetActorLocation(), FVector::ZeroVector);
	GetWorldTimerManager().ClearTimer(DeathImpactTimer);
	const float Duration = FMath::Max(GetSlimeProfile()->DeathImpactDuration, 0.f);
	if (Duration > 0.f && SlimeSimulation->IsActive())
	{
		GetWorldTimerManager().SetTimer(DeathImpactTimer, this, &AAscendSlimeCharacter::StopDeathSimulation, Duration, false);
	}
	else { StopDeathSimulation(); }
	SetActorTickEnabled(false);
}

void AAscendSlimeCharacter::StopDeathSimulation()
{
	SlimeSimulation->Deactivate();
}

void AAscendSlimeCharacter::HandleDeathFinished()
{
	// The enemy parent ragdolls a skeletal mesh; this enemy owns a procedural surface.
	AAscendCharacterBase::HandleDeathFinished();
	SetLifeSpan(FMath::Max(GetSlimeProfile()->DeathLifetime, FMath::Max(GetSlimeProfile()->DeathImpactDuration, 0.f) + .1f));
}

void AAscendSlimeCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	CancelSlimeAttack();
	SlimeSimulation->OnHitGeometryUpdated.RemoveAll(this);
	DisableSlimeHitProxies();
	GetWorldTimerManager().ClearTimer(DeathImpactTimer);
	SlimeSimulation->Deactivate();
	Super::EndPlay(Reason);
}
