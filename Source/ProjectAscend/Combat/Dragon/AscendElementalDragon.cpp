#include "Combat/Dragon/AscendElementalDragon.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendRangedProjectile.h"
#include "AscendGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "UI/AscendAbilitySystemWidget.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"

AAscendElementalDragon::AAscendElementalDragon()
{
	PrimaryActorTick.bCanEverTick = true;
	AIControllerClass = AAIController::StaticClass();
	GetCapsuleComponent()->InitCapsuleSize(95.f, 110.f);
	GetMesh()->SetRelativeLocation(FVector(0, 0, -110.f));
	GetMesh()->SetRelativeRotation(FRotator(0, -90.f, 0));
	GetMesh()->SetRelativeScale3D(FVector(.8f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetCharacterMovement()->MaxAcceleration = 900.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 1000.f;
	GetCharacterMovement()->bUseRVOAvoidance = true;
	GetCharacterMovement()->AvoidanceConsiderationRadius = 500.f;
	bUseControllerRotationYaw = false;
	WorldHealthBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("WorldHealthBar"));
	WorldHealthBar->SetupAttachment(GetCapsuleComponent());
	WorldHealthBar->SetRelativeLocation(FVector(0, 0, 190.f));
	WorldHealthBar->SetWidgetSpace(EWidgetSpace::Screen);
	WorldHealthBar->SetDrawSize(FVector2D(200, 200));
	WorldHealthBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

const UAscendDragonProfile& AAscendElementalDragon::Settings() const
{
	return DragonProfile ? *DragonProfile : *GetDefault<UAscendDragonProfile>();
}

void AAscendElementalDragon::SpawnDefaultController()
{
	// The generic enemy's legacy controller repair must never install its separate attack policy.
	AIControllerClass = AAIController::StaticClass();
	ACharacter::SpawnDefaultController();
}

void AAscendElementalDragon::BeginPlay()
{
	Super::BeginPlay();
	WorldHealthBar->InitWidget();
	if (auto* Widget = Cast<UAscendAbilitySystemWidget>(WorldHealthBar->GetUserWidgetObject()))
	{
		Widget->InitializeAbilitySystemWidget(GetAbilitySystemComponent());
	}
	HomeLocation = GetActorLocation();
	AttackReadyTimes.Init(0., Settings().Attacks.Num());
	NextIdleTime = GetWorld()->GetTimeSeconds() + 2.f;
	NextFlightTime = GetWorld()->GetTimeSeconds() + Settings().FirstFlightDelay;
}

void AAscendElementalDragon::InitializeGAS()
{
	if (auto* Affinity = FindComponentByClass<UAscendElementComponent>(); Affinity && DragonProfile) { Affinity->InitialElement = Settings().Element; }
	Super::InitializeGAS();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!HasAuthority() || !ASC || bInitializedHealth) { return; }
	if (!ASC->GetSet<UAscendAttributeSet>()) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(this)); }
	if (auto* Affinity = FindComponentByClass<UAscendElementComponent>()) { Affinity->InitializeAbilitySystem(ASC); }
	bInitializedHealth = true;
	// Health/MaxHealth/AttackSpeed come from the normal startup AbilitySet DA.
	HealthHandle = ASC->GetGameplayAttributeValueChangeDelegate(UAscendAttributeSet::GetHealthAttribute()).AddUObject(this, &ThisClass::OnDragonHealthChanged);
}

void AAscendElementalDragon::EndPlay(const EEndPlayReason::Type Reason)
{
	CancelTakeOffSkill();
	if (auto* ASC = GetAbilitySystemComponent()) { ASC->GetGameplayAttributeValueChangeDelegate(UAscendAttributeSet::GetHealthAttribute()).Remove(HealthHandle); }
	bDamageOpen = false;
	++ActionSerial;
	Super::EndPlay(Reason);
}

void AAscendElementalDragon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAscendElementalDragon, DragonState);
	DOREPLIFETIME(AAscendElementalDragon, DragonTarget);
	DOREPLIFETIME(AAscendElementalDragon, bAirborne);
}

void AAscendElementalDragon::SetState(EAscendDragonState State)
{
	if (DragonState == State) { return; }
	DragonState = State;
	if (HasAuthority()) { UE_LOG(LogTemp, Display, TEXT("[AscendDragon] %s state=%s"), *GetName(), *UEnum::GetValueAsString(State)); }
}

bool AAscendElementalDragon::IsTargetAlive() const
{
	const auto* Character = Cast<AAscendCharacterBase>(DragonTarget);
	return IsValid(DragonTarget) && DragonTarget->IsPlayerControlled() && (!Character || !Character->IsDead());
}

bool AAscendElementalDragon::CanSee(const AActor* Target) const
{
	if (!IsValid(Target)) { return false; }
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DragonSight), false, this);
	Params.AddIgnoredActor(Target);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Params);
}

void AAscendElementalDragon::FindTarget()
{
	if (DragonState == EAscendDragonState::ReturnHome) { return; }
	float Best = Settings().SightRange;
	APawn* Chosen = nullptr;
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Candidate = It->IsValid() ? It->Get()->GetPawn() : nullptr;
		const auto* Character = Cast<AAscendCharacterBase>(Candidate);
		if (!Candidate || (Character && Character->IsDead())) { continue; }
		const FVector Offset = Candidate->GetActorLocation() - GetActorLocation();
		const float Distance = Offset.Size();
		if (Distance > Best || FVector::Dist2D(Candidate->GetActorLocation(), HomeLocation) > Settings().LeashRadius) { continue; }
		if (Distance > Settings().CloseAwarenessRange && FVector::DotProduct(Offset.GetSafeNormal2D(), GetActorForwardVector()) < FMath::Cos(FMath::DegreesToRadians(Settings().PeripheralAngle))) { continue; }
		if (CanSee(Candidate)) { Chosen = Candidate; Best = Distance; }
	}
	if (!Chosen) { return; }
	DragonTarget = Chosen;
	LastSeenLocation = Chosen->GetActorLocation();
	LastSeenTime = GetWorld()->GetTimeSeconds();
	MulticastCancelAction();
	StopMoving();
	SetState(EAscendDragonState::Alert);
	StateUntil = LastSeenTime + Settings().AlertSeconds;
	if (Settings().AlertMontage) { MulticastPlayAction(Settings().AlertMontage, 1.f, INDEX_NONE, EAscendDragonState::Alert); }
}

void AAscendElementalDragon::StopMoving()
{
	if (auto* AI = Cast<AAIController>(GetController())) { AI->StopMovement(); }
	GetCharacterMovement()->StopMovementImmediately();
}

void AAscendElementalDragon::FaceLocation(const FVector& Location, float DeltaSeconds, float Rate)
{
	const FVector Direction = Location - GetActorLocation();
	if (Direction.SizeSquared2D() < 1.f) { return; }
	FRotator Facing = GetActorRotation();
	Facing.Yaw = FMath::FixedTurn(Facing.Yaw, Direction.Rotation().Yaw, FMath::Max(0.f, Rate) * DeltaSeconds);
	SetActorRotation(Facing);
}

void AAscendElementalDragon::MoveToward(const FVector& Location, float Speed, float Acceptance)
{
	if (MeleeCombat->IsAttackMovementLocked() || IsDead()) { return; }
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextMoveTime) { return; }
	NextMoveTime = Now + FMath::Max(.1f, Settings().RepathInterval);
	if (auto* AI = Cast<AAIController>(GetController())) { AI->MoveToLocation(Location, Acceptance, false, true, true, false, nullptr, true); }
}

int32 AAscendElementalDragon::SelectAttack(float Distance, float Angle, double Now) const
{
	TArray<TPair<int32, float>> Choices;
	float Total = 0.f;
	for (int32 Index = 0; Index < Settings().Attacks.Num(); ++Index)
	{
		const auto& Attack = Settings().Attacks[Index];
		if (Attack.bAirOnly != bAirborne) { continue; }
		if (!Attack.Montage || Distance < Attack.MinRange || Distance > Attack.MaxRange || Angle < Attack.MinAngle || Angle > Attack.MaxAngle || (AttackReadyTimes.IsValidIndex(Index) && Now < AttackReadyTimes[Index])) { continue; }
		const float Weight = FMath::Max(0.f, Attack.Weight) * (Index == LastAttack ? .15f : 1.f);
		Choices.Emplace(Index, Weight); Total += Weight;
	}
	float Roll = FMath::FRand() * Total;
	for (const auto& Choice : Choices) { Roll -= Choice.Value; if (Roll < 0.f) { return Choice.Key; } }
	return INDEX_NONE;
}

bool AAscendElementalDragon::BeginAttack(int32 Index)
{
	if (!HasAuthority() || IsDead() || IsHitReacting() || ActionMontage || !IsTargetAlive() || !Settings().Attacks.IsValidIndex(Index) || MeleeCombat->IsAttackMovementLocked()) { return false; }
	const auto& Attack = Settings().Attacks[Index];
	if (Attack.bAirOnly != bAirborne || (bAirborne && (bWantsLanding || DragonState == EAscendDragonState::TakingOff))) { return false; }
	if (!Attack.Montage || !GetMesh()->GetAnimInstance() || !CanSee(DragonTarget)) { return false; }
	StopMoving();
	LockedAimLocation = DragonTarget->GetActorLocation();
	MulticastPlayAction(Attack.Montage, Attack.PlayRate * GetCombatAttackSpeed(), Index, bAirborne ? EAscendDragonState::AirAttack : EAscendDragonState::Attack);
	if (ActiveAttack != Index) { return false; }
	if (AttackReadyTimes.Num() != Settings().Attacks.Num()) { AttackReadyTimes.Init(0., Settings().Attacks.Num()); }
	AttackReadyTimes[Index] = GetWorld()->GetTimeSeconds() + Attack.Cooldown;
	LastAttack = Index;
	return true;
}

void AAscendElementalDragon::MulticastPlayAction_Implementation(UAnimMontage* Montage, float Rate, int32 AttackIndex, EAscendDragonState State)
{
	if (!Montage || (IsDead() && State != EAscendDragonState::Dead && State != EAscendDragonState::DyingAir)) { return; }
	MulticastCancelAction_Implementation();
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (!Anim || Anim->Montage_Play(Montage, FMath::Max(.1f, Rate)) <= 0.f) { return; }
	ActionMontage = Montage;
	ActiveAttack = AttackIndex;
	SetState(State);
	bReleased = false; bAimLocked = false;
	const auto* Instance = Anim->GetActiveInstanceForMontage(Montage);
	ActionInstance = Instance ? Instance->GetInstanceID() : INDEX_NONE;
	const int32 Serial = ++ActionSerial;
	if (State != EAscendDragonState::TakingOff && State != EAscendDragonState::Landing && State != EAscendDragonState::DyingAir) { MeleeCombat->LockAttackMovement(); }
	if (State == EAscendDragonState::DyingAir)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		if (Montage->CompositeSections.Num()) { const FName Section = Montage->CompositeSections[0].SectionName; Anim->Montage_SetNextSection(Section, Section, Montage); }
	}
	else if (State == EAscendDragonState::Dead)
	{
		GetCharacterMovement()->DisableMovement();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	FOnMontageEnded End;
	End.BindWeakLambda(this, [this, Serial](UAnimMontage* Ended, bool Interrupted) { FinishAction(Ended, Interrupted, Serial); });
	Anim->Montage_SetEndDelegate(End, Montage);
}

void AAscendElementalDragon::MulticastCancelAction_Implementation()
{
	UAnimMontage* Old = ActionMontage;
	++ActionSerial;
	ActionMontage = nullptr; ActionInstance = INDEX_NONE; ActiveAttack = INDEX_NONE;
	bDamageOpen = false; bReleased = false; bAimLocked = false; HitActors.Reset();
	if (Old && GetMesh()->GetAnimInstance()) { GetMesh()->GetAnimInstance()->Montage_Stop(.16f, Old); }
	if (!IsHitReacting()) { MeleeCombat->UnlockAttackMovement(); }
}

void AAscendElementalDragon::CancelDragonAction()
{
	if (!HasAuthority() || IsDead()) { return; }
	CancelTakeOffSkill();
	MulticastCancelAction();
	StopMoving();
	SetState(bAirborne ? EAscendDragonState::Flying : EAscendDragonState::Recover);
	StateUntil = GetWorld()->GetTimeSeconds() + Settings().InterruptedRecovery;
	FlightRecoveryUntil = StateUntil;
}

void AAscendElementalDragon::FinishAction(UAnimMontage* Montage, bool bInterrupted, int32 Serial)
{
	if (Serial != ActionSerial || ActionMontage != Montage) { return; }
	const float Recovery = Settings().Attacks.IsValidIndex(ActiveAttack) ? Settings().Attacks[ActiveAttack].Recovery : Settings().InterruptedRecovery;
	const EAscendDragonState EndState = DragonState;
	ActionMontage = nullptr; ActiveAttack = INDEX_NONE; ActionInstance = INDEX_NONE;
	bDamageOpen = false; HitActors.Reset();
	if (!IsHitReacting()) { MeleeCombat->UnlockAttackMovement(); }
	if (!HasAuthority() || IsDead()) { return; }
	if (IsHitReacting()) { SetState(EAscendDragonState::HitReact); return; }
	if (bAirborne)
	{
		if (EndState == EAscendDragonState::Landing) { if (bLandingTouchdown) { FinishLanding(); } return; }
		SetState(EAscendDragonState::Flying);
		FlightRecoveryUntil = GetWorld()->GetTimeSeconds() + Recovery;
		return;
	}
	SetState(DragonTarget ? EAscendDragonState::Recover : EAscendDragonState::Idle);
	StateUntil = GetWorld()->GetTimeSeconds() + Recovery;
}

void AAscendElementalDragon::HandleCombatNotify(UAnimSequenceBase* Animation, int32 InstanceID, EAscendDragonEvent Event)
{
	if (!HasAuthority() || IsDead() || IsHitReacting() || !ActionMontage || Animation != ActionMontage || InstanceID != ActionInstance) { return; }
	if (Event == EAscendDragonEvent::Roar && DragonState == EAscendDragonState::Alert)
	{ if (!bReleased) { bReleased = true; ReleaseRoar(); } return; }
	if (Event == EAscendDragonEvent::TakeOffSkill && DragonState == EAscendDragonState::TakingOff)
	{ if (!bReleased) { bReleased = true; StartTakeOffSkill(); } return; }
	if (!HasAuthority() || IsDead() || IsHitReacting() || (DragonState != EAscendDragonState::Attack && DragonState != EAscendDragonState::AirAttack) || Animation != ActionMontage || InstanceID != ActionInstance || !Settings().Attacks.IsValidIndex(ActiveAttack)) { return; }
	if (Event == EAscendDragonEvent::Release) { ReleaseProjectile(); }
	else if (Event == EAscendDragonEvent::DamageOpen && !Settings().Attacks[ActiveAttack].bProjectile)
	{
		if (!bDamageOpen) { bDamageOpen = true; PreviousHitLocation = HitLocation(); TraceMelee(); }
	}
	else if (Event == EAscendDragonEvent::DamageClose) { if (bDamageOpen) { TraceMelee(); } bDamageOpen = false; }
}

FVector AAscendElementalDragon::HitLocation() const
{
	if (!Settings().Attacks.IsValidIndex(ActiveAttack)) { return GetActorLocation(); }
	const auto& Attack = Settings().Attacks[ActiveAttack];
	return GetMesh()->GetSocketTransform(Attack.HitBone).TransformPosition(Attack.HitOffset);
}

void AAscendElementalDragon::TraceMelee()
{
	if (!bDamageOpen || IsDead() || IsHitReacting() || !Settings().Attacks.IsValidIndex(ActiveAttack)) { return; }
	const auto Attack = Settings().Attacks[ActiveAttack];
	const FVector Current = HitLocation();
	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DragonMelee), false, this);
	GetWorld()->SweepMultiByObjectType(Hits, PreviousHitLocation, Current, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Attack.HitRadius), Params);
	PreviousHitLocation = Current;
	if (bDrawCombatDebug) { DrawDebugSphere(GetWorld(), Current, Attack.HitRadius, 12, FColor::Orange, false, .1f); }
	for (const FHitResult& Hit : Hits)
	{
		auto* Victim = Cast<AAscendCharacterBase>(Hit.GetActor());
		if (!Victim || !Victim->IsPlayerControlled() || Victim->IsDead() || HitActors.Contains(Victim) || !CanSee(Victim)) { continue; }
		auto* Source = GetAbilitySystemComponent();
		auto* Target = Victim->GetAbilitySystemComponent();
		if (!Source || !Target) { continue; }
		auto Context = Source->MakeEffectContext(); Context.AddInstigator(this, this); Context.AddHitResult(Hit);
		auto Spec = Source->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, Context);
		if (!Spec.IsValid()) { continue; }
		HitActors.Add(Victim);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Attack.Damage);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier, 0.f);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target);
		if (IsDead() || !bDamageOpen) { break; }
	}
}

void AAscendElementalDragon::ReleaseProjectile()
{
	if (bReleased || !Settings().Attacks[ActiveAttack].bProjectile || !IsTargetAlive() || !CanSee(DragonTarget)) { return; }
	bReleased = true;
	const auto& S = Settings();
	const FVector Mouth = GetMesh()->GetSocketTransform(S.MouthBone).TransformPosition(S.MouthOffset);
	const FVector Direction = (LockedAimLocation - Mouth).GetSafeNormal();
	// A nearby wall blocks the mouth as well as the body sight line.
	FHitResult Wall;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DragonMuzzle), false, this);
	Params.AddIgnoredActor(DragonTarget);
	if (GetWorld()->LineTraceSingleByChannel(Wall, GetActorLocation(), Mouth, ECC_Visibility, Params)) { return; }
	const FTransform Transform(Direction.Rotation(), Mouth);
	if (auto* Projectile = GetWorld()->SpawnActorDeferred<AAscendRangedProjectile>(AAscendRangedProjectile::StaticClass(), Transform, this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Projectile->SetProjectileProfile(S.EnemyRangedAttack.ProjectileProfile);
		Projectile->InitializeProjectile(Direction, S.EnemyRangedAttack.Damage, S.EnemyRangedAttack.ProjectileSpeed, S.EnemyRangedAttack.ProjectileRadius);
		Projectile->FinishSpawning(Transform);
	}
}

void AAscendElementalDragon::OnDragonHealthChanged(const FOnAttributeChangeData& Data)
{
	if (!HasAuthority() || IsDead() || Data.NewValue <= 0.f || Data.NewValue >= Data.OldValue) { return; }
	if (!IsTargetAlive()) { FindTarget(); }
	// The attribute set invokes the standard enemy reaction from MeleeCombat->Profile.
}

void AAscendElementalDragon::BeginReturn()
{
	CancelTakeOffSkill();
	if (bAirborne) { DragonTarget = nullptr; BeginLanding(true); return; }
	MulticastCancelAction();
	DragonTarget = nullptr;
	SetState(EAscendDragonState::ReturnHome);
	NextMoveTime = 0.;
}

void AAscendElementalDragon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && !IsDead() && DragonProfile)
	{
		UpdateBrain(DeltaSeconds);
		UpdateTakeOffSkill();
		if (bDamageOpen) { TraceMelee(); }
	}
}

void AAscendElementalDragon::UpdateBrain(float DeltaSeconds)
{
	const auto& S = Settings();
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsHitReacting())
	{
		if (Settings().TakeOffSkill && Settings().TakeOffSkill->bCancelOnCasterHit) { CancelTakeOffSkill(); }
		if (ActionMontage) { MulticastCancelAction(); }
		StopMoving(); SetState(EAscendDragonState::HitReact); return;
	}
	if (DragonState == EAscendDragonState::HitReact)
	{
		SetState(bAirborne ? EAscendDragonState::Flying : EAscendDragonState::Recover); StateUntil = Now + S.InterruptedRecovery;
		FlightRecoveryUntil = StateUntil;
	}
	if (bAirborne) { UpdateFlight(DeltaSeconds); return; }
	if (DragonState == EAscendDragonState::ReturnHome)
	{
		if (FVector::Dist2D(GetActorLocation(), HomeLocation) < 100.f) { StopMoving(); SetState(EAscendDragonState::Idle); NextIdleTime = Now + 3.f; }
		else { MoveToward(HomeLocation, S.TrotSpeed, 60.f); FaceLocation(GetActorLocation() + GetVelocity(), DeltaSeconds, S.TurnRate); }
		return;
	}
	if (Now >= NextPerceptionTime)
	{
		NextPerceptionTime = Now + FMath::Max(.05f, S.PerceptionInterval);
		if (!IsTargetAlive())
		{
			if (DragonTarget) { BeginReturn(); return; }
			FindTarget();
		}
		else if (CanSee(DragonTarget) && FVector::Dist2D(GetActorLocation(), DragonTarget->GetActorLocation()) < S.SightRange * 1.2f)
		{
			LastSeenTime = Now; LastSeenLocation = DragonTarget->GetActorLocation();
		}
	}
	if (IsTargetAlive() && (FVector::Dist2D(GetActorLocation(), HomeLocation) > S.LeashRadius || FVector::Dist2D(DragonTarget->GetActorLocation(), HomeLocation) > S.LeashRadius || Now - LastSeenTime > S.LoseSightSeconds)) { BeginReturn(); return; }
	if (ActionMontage)
	{
		if (ActiveAttack != INDEX_NONE && IsTargetAlive())
		{
			const auto& Attack = S.Attacks[ActiveAttack];
			const float Position = GetMesh()->GetAnimInstance()->Montage_GetPosition(ActionMontage);
			if (!bAimLocked && Position < ActionMontage->GetPlayLength() * Attack.AimLockFraction)
			{
				LockedAimLocation = DragonTarget->GetActorLocation();
				if (Attack.MinAngle > -100.f && Attack.MaxAngle < 100.f) { FaceLocation(LockedAimLocation, DeltaSeconds, S.AttackTurnRate); }
			}
			else { bAimLocked = true; }
		}
		return;
	}
	if (!IsTargetAlive())
	{
		SetState(EAscendDragonState::Idle);
		if (Now >= NextIdleTime && S.IdleMontages.Num())
		{
			NextIdleTime = Now + FMath::FRandRange(S.IdleInterval.X, S.IdleInterval.Y);
			MulticastPlayAction(S.IdleMontages[FMath::RandHelper(S.IdleMontages.Num())], 1.f, INDEX_NONE, EAscendDragonState::Idle);
		}
		return;
	}
	if (DragonState == EAscendDragonState::Alert && Now < StateUntil) { FaceLocation(LastSeenLocation, DeltaSeconds, S.TurnRate); return; }
	if (S.Roar.bEnabled && Now >= NextRoarTime && S.AlertMontage && FVector::Dist2D(GetActorLocation(), DragonTarget->GetActorLocation()) <= S.Roar.KnockbackRadius)
	{
		NextRoarTime = Now + FMath::Max(1.f, S.Roar.Cooldown);
		MulticastPlayAction(S.AlertMontage, 1.f, INDEX_NONE, EAscendDragonState::Alert); return;
	}
	if (DragonState == EAscendDragonState::Recover)
	{
		FaceLocation(LastSeenLocation, DeltaSeconds, S.TurnRate);
		if (Now < StateUntil) { return; }
		if (FMath::FRand() < S.RepositionChance && FVector::Dist2D(GetActorLocation(), LastSeenLocation) < S.MeleeDistance * 1.6f)
		{
			FNavLocation Projected;
			auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			const FVector Goal = GetActorLocation() - GetActorForwardVector() * S.RepositionDistance;
			if (Nav && Nav->ProjectPointToNavigation(Goal, Projected, FVector(100,100,180)))
			{
				RepositionGoal = Projected.Location; StateUntil = Now + S.RepositionSeconds; NextMoveTime = 0.; SetState(EAscendDragonState::Reposition);
			}
		}
		if (DragonState == EAscendDragonState::Recover) { SetState(EAscendDragonState::Chase); }
	}
	if (DragonState == EAscendDragonState::Reposition)
	{
		FaceLocation(LastSeenLocation, DeltaSeconds, S.TurnRate);
		if (Now < StateUntil && FVector::Dist2D(GetActorLocation(), RepositionGoal) > 45.f) { MoveToward(RepositionGoal, S.BackwardSpeed, 25.f); return; }
		StopMoving(); SetState(EAscendDragonState::Chase);
	}
	const FVector Offset = LastSeenLocation - GetActorLocation();
	const float Distance = Offset.Size2D();
	const float Angle = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Offset.Rotation().Yaw);
	if (Distance >= S.FlightMinRange && Now >= NextFlightTime && BeginTakeOff()) { return; }
	const int32 Attack = SelectAttack(Distance, Angle, Now);
	if (Attack != INDEX_NONE && CanSee(DragonTarget) && BeginAttack(Attack)) { return; }
	SetState(EAscendDragonState::Chase);
	if (Distance > S.MeleeDistance || !CanSee(DragonTarget))
	{
		MoveToward(LastSeenLocation, Distance > S.RunDistance ? S.RunSpeed : S.TrotSpeed, S.MeleeDistance * .7f);
		FaceLocation(GetActorLocation() + (GetVelocity().IsNearlyZero() ? Offset : GetVelocity()), DeltaSeconds, S.TurnRate);
	}
	else { StopMoving(); FaceLocation(LastSeenLocation, DeltaSeconds, S.TurnRate); }
}

void AAscendElementalDragon::HandleDeathStarted()
{
	CancelTakeOffSkill();
	const bool bDiedInFlight = bAirborne;
	MulticastCancelAction();
	StopMoving(); DragonTarget = nullptr;
	WorldHealthBar->SetVisibility(false);
	Super::HandleDeathStarted();
	if (bDiedInFlight)
	{
		SetState(EAscendDragonState::DyingAir);
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		if (Settings().AirFallMontage) { MulticastPlayAction(Settings().AirFallMontage, 1.f, INDEX_NONE, EAscendDragonState::DyingAir); }
		return;
	}
	SetState(EAscendDragonState::Dead);
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Settings().DeathMontage) { MulticastPlayAction(Settings().DeathMontage, 1.f, INDEX_NONE, EAscendDragonState::Dead); }
}

void AAscendElementalDragon::HandleDeathFinished()
{
	// Keep collision/gravity until Landed; the death ability can finish immediately.
	if (bAirborne) { SetLifeSpan(FMath::Max(20.f, Settings().CorpseSeconds)); return; }
	// Keep the authored final death pose (montage auto blend out is disabled), without ragdoll snapping.
	GetCharacterMovement()->DisableMovement();
	SetLifeSpan(FMath::Max(Settings().CorpseSeconds, Settings().DeathMontage ? Settings().DeathMontage->GetPlayLength() + 1.f : 1.f));
}
