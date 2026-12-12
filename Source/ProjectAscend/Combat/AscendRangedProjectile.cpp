#include "Combat/AscendRangedProjectile.h"
#include "Combat/Magic/AscendMagicField.h"
#include "Combat/AscendArrowMovement.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/AscendProjectileProfile.h"
#include "NiagaraComponent.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "Effects/AscendArrowFluidTrail.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "NiagaraFunctionLibrary.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Combat/AscendRangedDamageEffect.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Net/UnrealNetwork.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Components/SphereComponent.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AAscendRangedProjectile::AAscendRangedProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.SetTickFunctionEnable(false);
	bReplicates = true;
	SetReplicateMovement(true);
	InitialLifeSpan = 3.0f;

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	CollisionComponent->InitSphereRadius(12.0f);
	CollisionComponent->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionComponent->SetCanEverAffectNavigation(false);
	CollisionComponent->SetNotifyRigidBodyCollision(true);
	CollisionComponent->OnComponentHit.AddDynamic(this, &ThisClass::OnProjectileHit);
	CollisionComponent->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnProjectileOverlap);
	RootComponent = CollisionComponent;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(CollisionComponent);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetCanEverAffectNavigation(false);
	VisualMesh->SetRelativeScale3D(FVector(0.15f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		VisualMesh->SetStaticMesh(SphereMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArrowAsset(TEXT("/Game/ArtAsset/Animations/Archer/Demo/Characters/Mannequins/Meshes/Arrow.Arrow"));
	ArrowMesh = ArrowAsset.Object;
	ProjectileMovement = CreateDefaultSubobject<UAscendArrowMovement>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = CollisionComponent;
	ProjectileMovement->InitialSpeed = 2600.0f;
	ProjectileMovement->MaxSpeed = 2600.0f;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	// InitializeProjectile supplies a world vector before deferred spawning finishes.
	ProjectileMovement->bInitialVelocityInLocalSpace = false;
}

void AAscendRangedProjectile::InitializeProjectile(const FVector& Direction, float InDamage, float InSpeed, float InRadius, bool bInPierceEnemies)
{
	bPierceEnemies = bInPierceEnemies;
	// Capture at launch: changing the shooter's element must not restyle a flying projectile.
	if (GetOwner()) if (auto* Elements = GetOwner()->FindComponentByClass<UAscendElementComponent>())
    {
        EnvironmentElement = Elements->GetElement();
    }
    if (ProjectileProfile) WorldTrailSystem = ProjectileProfile->WorldTrailByElement.FindRef(EnvironmentElement);
    if (!WorldTrailSystem && ProjectileProfile && ProjectileProfile->bElementFluidTrail && GetOwner() && EnvironmentElement != EAscendElement::None)
    {
        if (auto* Canvas = GetOwner()->FindComponentByClass<UFluidNinjaCppComponent>())
        {
            TrailPreset = Canvas->LoadedPresetAsset ? Canvas->LoadedPresetAsset : Canvas->DefaultPresetAsset;
            if (Canvas->OutputMaterials.IsValidIndex(Canvas->OutputMaterialSelected))
                TrailMaterial = Canvas->OutputMaterials[Canvas->OutputMaterialSelected];
        }
    }
    Damage = InDamage;
	// Ignoring the owner in the hit callback alone does not prevent movement from stopping.
	CastChecked<UPrimitiveComponent>(GetRootComponent())->IgnoreActorWhenMoving(GetOwner(), true);
	if (GetOwner())
	{
		if (UPrimitiveComponent* OwnerCollision = Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent()))
		{
			OwnerCollision->IgnoreActorWhenMoving(this, true);
		}
	}
	CollisionComponent->SetSphereRadius(InRadius);
	if (RootComponent != VisualMesh) VisualMesh->SetRelativeScale3D(FVector(InRadius / 80.0f));
	OnRepPierceEnemies();
	if (ProjectileProfile) { OnRepProjectileProfile(); }
	ProjectileMovement->InitialSpeed = InSpeed;
	ProjectileMovement->MaxSpeed = InSpeed;
	ProjectileMovement->Velocity = Direction.GetSafeNormal() * InSpeed;
}

void AAscendRangedProjectile::ConfigureBezier(FGuid Group, FVector Origin, FVector Direction, FVector Peak, float Distance, float Speed)
{
    ArrowPath.Group = Group;
    ArrowPath.Origin = Origin;
    ArrowPath.Forward = Direction.GetSafeNormal();
    ArrowPath.Peak = Peak;
    ArrowPath.Distance = FMath::Max(1.f, Distance);
    ArrowPath.Speed = Speed;
    OnRepArrowPath();
}

void AAscendRangedProjectile::OnRepArrowPath()
{
    if (!ArrowPath.Group.IsValid()) return;
    ProjectileMovement->bForceSubStepping = true;
    ProjectileMovement->MaxSimulationTimeStep = 1.f / 90.f;
    ProjectileMovement->Velocity = ArrowPath.Forward * ArrowPath.Speed;
    for (TActorIterator<AAscendRangedProjectile> It(GetWorld()); It; ++It)
    {
        if (*It == this || It->ArrowPath.Group != ArrowPath.Group) continue;
        CastChecked<UPrimitiveComponent>(RootComponent)->IgnoreActorWhenMoving(*It, true);
        CastChecked<UPrimitiveComponent>(It->GetRootComponent())->IgnoreActorWhenMoving(this, true);
    }
}

void AAscendRangedProjectile::SetProjectileProfile(UAscendProjectileProfile* InProfile, UNiagaraSystem* InFlightOverride)
{
 FlightOverride = InFlightOverride;
 ProjectileProfile = InProfile;
 OnRepProjectileProfile();
}

void AAscendRangedProjectile::BeginPlay()
{
 Super::BeginPlay();
 OnRepProjectileProfile();
}

void AAscendRangedProjectile::OnRepProjectileProfile()
{
 if (bGuided)
 {
  SetActorEnableCollision(false);
  ProjectileMovement->Deactivate();
 }
 else if (ProjectileProfile)
 {
 VisualMesh->SetStaticMesh(ProjectileProfile->Mesh);
 if (ProjectileProfile->bUseMeshForCollision && ProjectileProfile->Mesh)
 {
  if (RootComponent != VisualMesh)
  {
   const FTransform Pose = GetActorTransform();
   CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   VisualMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
   SetRootComponent(VisualMesh);
   VisualMesh->SetWorldTransform(Pose);
   CollisionComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
   VisualMesh->SetVisibility(false);
   VisualMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
   VisualMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
   VisualMesh->SetNotifyRigidBodyCollision(true);
   VisualMesh->OnComponentHit.AddUniqueDynamic(this, &ThisClass::OnProjectileHit);
   VisualMesh->OnComponentBeginOverlap.AddUniqueDynamic(this, &ThisClass::OnProjectileOverlap);
   VisualMesh->IgnoreActorWhenMoving(GetOwner(), true);
   ProjectileMovement->SetUpdatedComponent(VisualMesh);
   OnRepPierceEnemies();
  }
 }
 else VisualMesh->SetRelativeTransform(ProjectileProfile->MeshTransform);
 VisualMesh->SetMaterial(0,ProjectileProfile->MaterialOverride);
 ProjectileMovement->ProjectileGravityScale = ProjectileProfile->GravityScale;
 if (HasAuthority()) { SetLifeSpan(FMath::Max(.1f,ProjectileProfile->LifeSpan)); }
 }
 // Build cosmetics only after BeginPlay, so deferred spawning has established the flight rotation.
 if ((!HasActorBegunPlay() && !IsActorBeginningPlay()) || GetNetMode()==NM_DedicatedServer) { return; }
 const bool bHasFluidTrail = ProjectileProfile && TrailPreset && TrailMaterial;
 if (ProjectileProfile && ProjectileProfile->TrailWindProfile && !TrailWindMotor &&
     (ProjectileProfile->bEmitWorldWind || bHasFluidTrail))
 {
  TrailWindMotor = NewObject<UAscendWindMotorComponent>(this, TEXT("ArrowWindMotor"));
  TrailWindMotor->Profile = ProjectileProfile->TrailWindProfile;
  if (ProjectileProfile->bEmitWorldWind) TrailWindMotor->BoundsPredictionSeconds = ProjectileProfile->LifeSpan;
  TrailWindMotor->StrengthScale = ProjectileProfile->TrailWindStrengthScale;
  TrailWindMotor->SetupAttachment(RootComponent);
  TrailWindMotor->SetRelativeTransform(ProjectileProfile->TrailWindTransform);
  TrailWindMotor->AddTickPrerequisiteComponent(ProjectileMovement);
  TrailWindMotor->RegisterComponent();
 }
 if (bHasFluidTrail && !FluidTrail.IsValid())
 {
  FluidTrail = AAscendArrowFluidTrail::Start(this, ProjectileProfile, TrailPreset, TrailMaterial);
 }
 UNiagaraSystem* System = WorldTrailSystem ? WorldTrailSystem.Get() : FlightOverride.Get();
 if (!System && ProjectileProfile) System = ProjectileProfile->FlightNiagara;
 if (bGuided) VisualMesh->SetVisibility(System == nullptr);
 if (IsValid(FlightFX) && FlightFX->GetAsset() == System) return;
 if (IsValid(FlightFX)) { FlightFX->DestroyComponent(); FlightFX = nullptr; }
 if (System)
 {
  if (WorldTrailSystem)
  {
   // A world-owned component survives the projectile's destruction.
   FlightFX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, GetActorLocation(),
       GetActorRotation(), FVector::OneVector, true, false);
   if (FlightFX)
   {
    FlightFX->SetAbsolute(false, false, false);
    FlightFX->AttachToComponent(RootComponent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    FlightFX->AddTickPrerequisiteComponent(ProjectileMovement);
   }
  }
  else FlightFX = UNiagaraFunctionLibrary::SpawnSystemAttached(System,RootComponent,NAME_None,FVector::ZeroVector,FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,true,false);
  if (FlightFX)
  {
   if (ProjectileProfile) FlightFX->SetRelativeTransform(ProjectileProfile->FlightFXTransform);
   FVector Direction = GetActorForwardVector();
   if (ProjectileProfile && ProjectileProfile->bDirectionInLocalSpace) { Direction = FlightFX->GetComponentTransform().InverseTransformVectorNoScale(Direction).GetSafeNormal(); }
   if (ProjectileProfile && !ProjectileProfile->DirectionParameter.IsNone()) { FlightFX->SetVariableVec3(ProjectileProfile->DirectionParameter,Direction); }
   if (WorldTrailSystem && GetOwner())
   {
    auto* Binding = GetOwner()->FindComponentByClass<UAscendNinjaCanvasBindingComponent>();
    if (!Binding)
    {
     Binding = NewObject<UAscendNinjaCanvasBindingComponent>(GetOwner());
     GetOwner()->AddInstanceComponent(Binding);
     Binding->RegisterComponent();
    }
    Binding->BindNiagara(FlightFX, false);
   }
   FlightFX->Activate(true);
  }
 }
}

void AAscendRangedProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (IsValid(PendingDelivery)) PendingDelivery->Destroy();
    PendingDelivery = nullptr;
    if (FluidTrail.IsValid()) FluidTrail->Stop(GetActorLocation());
    if (IsValid(FlightFX))
    {
        if (EndPlayReason == EEndPlayReason::Destroyed && WorldTrailSystem && ProjectileProfile)
        {
            FlightFX->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
            FlightFX->Deactivate();
            // Some projectile systems include infinite-lived core particles.
            // Let finite particles finish, then retire any remaining emitters.
            FTimerHandle CleanupTimer;
            GetWorldTimerManager().SetTimer(CleanupTimer,
                FTimerDelegate::CreateWeakLambda(FlightFX.Get(), [Tail = FlightFX.Get()] { Tail->DestroyComponent(); }),
                FMath::Max(.1f, ProjectileProfile->TrailDissipationTime), false);
        }
        else
        {
            FlightFX->DestroyComponent();
        }
        FlightFX = nullptr;
    }
	if (GetOwner())
	{
		if (UPrimitiveComponent* OwnerCollision = Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent()))
		{
			OwnerCollision->IgnoreActorWhenMoving(this, false);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AAscendRangedProjectile::OnProjectileHit(
	UPrimitiveComponent* HitComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (!HasAuthority() || bHasImpacted || !OtherActor || OtherActor == GetOwner())
	{
		return;
	}

	bHasImpacted = true;
	if (auto* Environment = GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>())
		Environment->ApplyElement(Hit.ImpactPoint, 180.f, EnvironmentElement);
	UE_LOG(LogTemp, Display, TEXT("[AscendCombat] Projectile hit %s."), *OtherActor->GetName());
	const bool bEnemyHit = CanChase(OtherActor);
    const bool bExplodeOnHit = bBurst && bEnemyHit;
    if (bExplodeOnHit) MulticastStopBurstPresentation();
    ApplyDamageTo(OtherActor,&Hit);
    if (bEnemyHit) SpawnHeavyImpactField(Hit, OtherComponent);
    if (bExplodeOnHit) BurstAt(OtherActor);
	Destroy();
}

void AAscendRangedProjectile::MulticastStopBurstPresentation_Implementation()
{
    SetActorEnableCollision(false);
    SetActorHiddenInGame(true);
    if (IsValid(FlightFX)) FlightFX->DestroyComponent();
    FlightFX = nullptr;
    if (auto* Trail = FluidTrail.Get()) Trail->Destroy();
    FluidTrail.Reset();
}

void AAscendRangedProjectile::ApplyDamageTo(AActor* Target,const FHitResult* Impact)
{
	// Ranged enemies share a faction for now. Keeping this check in the shared
	// projectile makes later melee/ranged archetypes safe without duplicating it.
	if (Cast<AAscendEnemyCharacter>(GetOwner()) && Cast<AAscendEnemyCharacter>(Target))
	{
		return;
	}

	if (IAbilitySystemInterface* TargetAbilitySystemOwner = Cast<IAbilitySystemInterface>(Target))
	{
		if (UAbilitySystemComponent* TargetASC = TargetAbilitySystemOwner->GetAbilitySystemComponent())
		{
			UAbilitySystemComponent* SourceASC = nullptr;
			if (const IAbilitySystemInterface* SourceAbilitySystemOwner = Cast<IAbilitySystemInterface>(GetOwner()))
			{
				SourceASC = SourceAbilitySystemOwner->GetAbilitySystemComponent();
			}
			UAbilitySystemComponent* SpecASC = SourceASC ? SourceASC : TargetASC;
			FGameplayEffectContextHandle Context = SpecASC->MakeEffectContext();
			Context.AddInstigator(GetOwner(), this);
			Context.AddSourceObject(this);
			if (Impact) { Context.AddHitResult(*Impact,true); }

			FGameplayEffectSpecHandle DamageSpec = SpecASC->MakeOutgoingSpec(
				UAscendRangedDamageEffect::StaticClass(), 1.0f, Context);
			if (DamageSpec.IsValid())
			{
				DamageSpec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Damage);
				const float HealthBefore = TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
				SpecASC->ApplyGameplayEffectSpecToTarget(*DamageSpec.Data.Get(), TargetASC);
				const float HealthAfter = TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
                if (bLightShot && HealthAfter < HealthBefore && CanChase(Target))
                    if (auto* Hero = Cast<AAscendCharacterBase>(GetOwner()))
                        if (auto* Companion = Hero->FreedomArrow.Get()) Companion->QueueCompanionAttack(Target);
				// The shooter's own camera and gamepad react to a confirmed hit.
				if (const auto* Shooter = Cast<AAscendCharacterBase>(GetOwner()))
				{
					const auto* FeedbackTarget = Cast<AAscendEnemyCharacter>(Target);
					if (Shooter->CombatFeedback) { Shooter->CombatFeedback->PlayHitLanded(Target->GetActorLocation() - Shooter->GetActorLocation(),
						FeedbackTarget ? FeedbackTarget->GetReceivedHitFeedbackScale() : 1.f); }
				}
				UE_LOG(LogTemp, Display, TEXT("[AscendCombat] Applied %.1f damage to %s: health %.1f -> %.1f"),
					Damage, *Target->GetName(), HealthBefore, HealthAfter);
				return;
			}

			UE_LOG(LogTemp, Warning, TEXT("[AscendCombat] Failed to create damage effect spec for %s."), *Target->GetName());
		}
	}

	// Keeps the projectile useful against non-GAS test actors as well.
	Target->TakeDamage(Damage, FDamageEvent(), GetInstigatorController(), this);
}

void AAscendRangedProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME(AAscendRangedProjectile, bPierceEnemies);
 DOREPLIFETIME(AAscendRangedProjectile, bBurst);
 DOREPLIFETIME(AAscendRangedProjectile, bGuided);
 DOREPLIFETIME(AAscendRangedProjectile, ProjectileProfile);
 DOREPLIFETIME_CONDITION(AAscendRangedProjectile, ArrowPath, COND_InitialOnly);
 DOREPLIFETIME(AAscendRangedProjectile, FlightOverride);
 DOREPLIFETIME(AAscendRangedProjectile, WorldTrailSystem);
 DOREPLIFETIME(AAscendRangedProjectile, TrailPreset);
 DOREPLIFETIME(AAscendRangedProjectile, TrailMaterial);
}

void AAscendRangedProjectile::OnRepPierceEnemies()
{
 auto* Collider = CastChecked<UPrimitiveComponent>(GetRootComponent());
 Collider->SetCollisionResponseToChannel(ECC_Pawn, (bPierceEnemies || bBurst) ? ECR_Overlap : ECR_Block);
 Collider->SetGenerateOverlapEvents(bPierceEnemies || bBurst);
 if (!ProjectileProfile && bPierceEnemies && ArrowMesh)
 {
  VisualMesh->SetStaticMesh(ArrowMesh);
  VisualMesh->SetRelativeRotation(FRotator(0,-90,0));
  VisualMesh->SetRelativeScale3D(FVector(0.9f));
  VisualMesh->SetRelativeLocation(FVector(-40.f,0,0));
 }
}

void AAscendRangedProjectile::OnProjectileOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
 if (!HasAuthority() || (!bBurst && !bPierceEnemies) || bHasImpacted || !OtherActor || OtherActor == GetOwner() || PiercedActors.Contains(OtherActor)) { return; }
 const auto* Character = Cast<AAscendCharacterBase>(OtherActor);
 if (!Character || Character->IsDead() || !UAscendMeleeCombatComponent::AreHostile(GetOwner(), OtherActor)) { return; }
 if (bBurst)
 {
  OnProjectileHit(OverlappedComponent, OtherActor, OtherComponent, FVector::ZeroVector, SweepResult);
  return;
 }
 PiercedActors.Add(OtherActor);
 ApplyDamageTo(OtherActor,&SweepResult);
 SpawnHeavyImpactField(SweepResult, OtherComponent);
 UE_LOG(LogTemp, Display, TEXT("[AscendCombat] Arrow pierced %s."), *OtherActor->GetName());
}
