#include "AI/AscendEnemyAIController.h"
#include "Combat/Magic/AscendWaterMirage.h"

#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"

AAscendEnemyAIController::AAscendEnemyAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	bSetControlRotationFromPawnOrientation = false;

	SightPerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("SightPerception"));
	SetPerceptionComponent(*SightPerception);

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 2600.0f;
	SightConfig->LoseSightRadius = 3000.0f;
	SightConfig->PeripheralVisionAngleDegrees = 180.0f;
	SightConfig->SetMaxAge(1.5f);
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightPerception->ConfigureSense(*SightConfig);
	SightPerception->SetDominantSense(SightConfig->GetSenseImplementation());
	SightPerception->OnTargetPerceptionUpdated.AddDynamic(this, &ThisClass::HandleTargetPerceptionUpdated);
}

void AAscendEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// Update slime windup/launch decisions each frame for responsive hopping.
	SetActorTickInterval(InPawn && InPawn->IsA<AAscendSlimeCharacter>() ? 0.f : .1f);
	CombatTarget.Reset();
	NextAttackTime = 0.0;

	if (const AAscendEnemyCharacter* Enemy = Cast<AAscendEnemyCharacter>(InPawn))
	{
		SightConfig->SightRadius = Enemy->GetAwarenessRange();
		SightConfig->LoseSightRadius = Enemy->GetAwarenessRange() * 1.15f;
		SightPerception->ConfigureSense(*SightConfig);
	}
}

void AAscendEnemyAIController::OnUnPossess()
{
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
	Lure.Reset();
	CombatTarget.Reset();
	Super::OnUnPossess();
}

void AAscendEnemyAIController::HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	APawn* SensedPawn = Cast<APawn>(Actor);
	if (!SensedPawn || !SensedPawn->IsPlayerControlled())
	{
		return;
	}

	if (Stimulus.WasSuccessfullySensed() && IsValidCombatTarget(SensedPawn))
	{
		if (CombatTarget.Get() != SensedPawn && Cast<AAscendSlimeCharacter>(GetPawn()))
		{
			StopMovement();
		}
		CombatTarget = SensedPawn;
		SetFocus(SensedPawn, EAIFocusPriority::Gameplay);
	}
	else if (CombatTarget.Get() == SensedPawn)
	{
		if (auto* Slime = Cast<AAscendSlimeCharacter>(GetPawn())) { Slime->CancelSlimeHop(); }
		CombatTarget.Reset();
		StopMovement();
		ClearFocus(EAIFocusPriority::Gameplay);
	}
}

bool AAscendEnemyAIController::IsValidCombatTarget(const AActor* Actor) const
{
	if (!IsValid(Actor) || Actor->IsActorBeingDestroyed())
	{
		return false;
	}
	if (const AAscendCharacterBase* TargetCharacter = Cast<AAscendCharacterBase>(Actor))
	{
		return !TargetCharacter->IsDead();
	}
	return true;
}

void AAscendEnemyAIController::LureTo(AAscendWaterMirage* Mirage)
{
    if (Lure.Get() == Mirage) return;
    StopMovement();
    Lure = Mirage;
    SetFocus(Mirage);
}

void AAscendEnemyAIController::ForgetMirage(AAscendWaterMirage* Mirage)
{
    if (Lure.Get(true) != Mirage) return;
    Lure.Reset();
    StopMovement();
    if (IsValidCombatTarget(CombatTarget.Get())) SetFocus(CombatTarget.Get());
    else ClearFocus(EAIFocusPriority::Gameplay);
}

void AAscendEnemyAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AAscendEnemyCharacter* Enemy = Cast<AAscendEnemyCharacter>(GetPawn());
	APawn* Target = Lure.IsValid() ? static_cast<APawn*>(Lure.Get()) : CombatTarget.Get();
	if (Lure.IsValid() && GetFocusActor() != Target) SetFocus(Target);
	if (!Enemy || Enemy->IsDead() || !IsValidCombatTarget(Target))
	{
		if (auto* Slime = Cast<AAscendSlimeCharacter>(GetPawn())) { Slime->CancelSlimeAttack(); }
		StopMovement();
		CombatTarget.Reset();
		return;
	}

	if (Enemy->IsHitReacting()) { if (auto* Slime = Cast<AAscendSlimeCharacter>(GetPawn())) { Slime->CancelSlimeHop(); } StopMovement(); return; }
	const float DistanceSquared = FVector::DistSquared2D(Enemy->GetActorLocation(), Target->GetActorLocation());
	if (!Lure.IsValid() && DistanceSquared > FMath::Square(Enemy->GetAwarenessRange() * 1.15f))
	{
		if (auto* Slime = Cast<AAscendSlimeCharacter>(GetPawn())) { Slime->CancelSlimeHop(); }
		CombatTarget.Reset();
		StopMovement();
		ClearFocus(EAIFocusPriority::Gameplay);
		return;
	}

	if (auto* Slime = Cast<AAscendSlimeCharacter>(GetPawn()))
	{
		UpdateSlimeCombat(*Slime, *Target, DeltaSeconds);
	}
	else if (Enemy->GetCombatStyle() == EAscendEnemyCombatStyle::Ranged)
	{
		UpdateRangedCombat(*Enemy, *Target, DeltaSeconds);
	}
	else { UpdateMeleeCombat(*Enemy, *Target, DeltaSeconds); }
}

void AAscendEnemyAIController::UpdateSlimeCombat(AAscendSlimeCharacter& Enemy, APawn& Target, float DeltaSeconds)
{
	if (Enemy.IsStaggered() || Enemy.IsSlimeAttacking() || (Enemy.MeleeCombat && Enemy.MeleeCombat->IsAttackMovementLocked()))
	{
		Enemy.CancelSlimeHop();
		return;
	}
	if (GetMoveStatus() != EPathFollowingStatus::Idle) { StopMovement(); }
	if (Enemy.IsSlimeHopAirborne() || Enemy.GetCharacterMovement()->IsFalling()) { return; }
	const FVector Offset = Target.GetActorLocation() - Enemy.GetActorLocation();
	const FVector Direction = Offset.GetSafeNormal2D();
	Enemy.SetActorRotation(FMath::RInterpTo(Enemy.GetActorRotation(), Direction.Rotation(), DeltaSeconds, 10.f));
	if (Offset.Size2D() > Enemy.GetMeleeAttackRange())
	{
		Enemy.UpdateSlimeHop(&Target);
		return;
	}
	Enemy.CancelSlimeHop();
	Enemy.GetCharacterMovement()->StopMovementImmediately();
	if (FMath::Abs(Offset.Z) < 120.f && LineOfSightTo(&Target) && FVector::DotProduct(Enemy.GetActorForwardVector(), Direction) > .8f)
	{
		Enemy.StartSlimeAttack(&Target);
	}
}

void AAscendEnemyAIController::UpdateMeleeCombat(AAscendEnemyCharacter& Enemy, APawn& Target, float DeltaSeconds)
{
	if (!Enemy.MeleeCombat || !Enemy.MeleeCombat->Profile) { StopMovement(); return; }
	if (Enemy.MeleeCombat->IsAttacking())
	{
		StopMovement();
		Enemy.GetCharacterMovement()->StopMovementImmediately();
		return;
	}
	const FVector Offset = Target.GetActorLocation() - Enemy.GetActorLocation();
	const FVector Direction = Offset.GetSafeNormal2D();
	Enemy.SetActorRotation(FMath::RInterpTo(Enemy.GetActorRotation(), Direction.Rotation(), DeltaSeconds, 10.f));
	if (Offset.Size2D() > Enemy.GetMeleeAttackRange())
	{
		if (MoveToActor(&Target, Enemy.GetMeleeAttackRange() * 0.7f, false, true, true, nullptr, true) == EPathFollowingRequestResult::Failed)
			MoveInDirection(Enemy, Direction);
		return;
	}
	StopMovement();
	Enemy.GetCharacterMovement()->StopMovementImmediately();
	if (FMath::Abs(Offset.Z) < 100.f && GetWorld()->GetTimeSeconds() >= NextAttackTime && LineOfSightTo(&Target)
		&& FVector::DotProduct(Enemy.GetActorForwardVector(), Direction) > 0.8f)
	{
		Enemy.SetActorRotation(Direction.Rotation());
		if (Enemy.MeleeCombat->RequestAttack(false))
		{
			NextAttackTime = GetWorld()->GetTimeSeconds() + Enemy.GetMeleeAttackCooldown() / Enemy.GetCombatAttackSpeed();
		}
	}
}

void AAscendEnemyAIController::UpdateRangedCombat(AAscendEnemyCharacter& Enemy, APawn& Target, float DeltaSeconds)
{
	if (Enemy.IsRangedAttacking()) { StopMovement(); return; }
	const FVector ToTarget = Target.GetActorLocation() - Enemy.GetActorLocation();
	const float Distance = ToTarget.Size2D();
	const FVector TargetDirection = ToTarget.GetSafeNormal2D();
	if (!TargetDirection.IsNearlyZero())
	{
		Enemy.SetActorRotation(FMath::RInterpTo(
			Enemy.GetActorRotation(), TargetDirection.Rotation(), DeltaSeconds, 12.0f));
	}

	if (Distance < Enemy.GetRetreatDistance())
	{
		MoveInDirection(Enemy, -TargetDirection);
	}
	else if (Distance > Enemy.GetPreferredAttackDistance())
	{
		if (MoveToActor(&Target, Enemy.GetPreferredAttackDistance() * 0.9f, true, true, true, nullptr, true) ==
			EPathFollowingRequestResult::Failed)
		{
			MoveInDirection(Enemy, TargetDirection);
		}
	}
	else
	{
		StopMovement();
		Enemy.GetCharacterMovement()->StopMovementImmediately();
	}

	if (Distance <= Enemy.GetAttackRange() && GetWorld()->GetTimeSeconds() >= NextAttackTime && LineOfSightTo(&Target))
	{
		FireProjectile(Enemy, Target);
		NextAttackTime = GetWorld()->GetTimeSeconds() + Enemy.GetAttackCooldown() / Enemy.GetCombatAttackSpeed();
	}
}

bool AAscendEnemyAIController::MoveInDirection(AAscendEnemyCharacter& Enemy, const FVector& Direction)
{
	const FVector SafeDirection = Direction.GetSafeNormal2D();
	if (SafeDirection.IsNearlyZero())
	{
		return false;
	}

	const FVector DesiredLocation = Enemy.GetActorLocation() + SafeDirection * 500.0f;
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation ProjectedLocation;
		if (Navigation->ProjectPointToNavigation(DesiredLocation, ProjectedLocation, FVector(300.0f, 300.0f, 300.0f)) &&
			MoveToLocation(ProjectedLocation.Location, 50.0f, true, true, true, true, nullptr, true) !=
			EPathFollowingRequestResult::Failed)
		{
			return true;
		}
	}

	StopMovement();
	if (UCharacterMovementComponent* Movement = Enemy.GetCharacterMovement())
	{
		// RequestDirectMove drives CharacterMovement even when the level has no
		// usable NavMesh. This keeps collision and acceleration while avoiding a
		// path-following request that can be accepted but never produce velocity.
		Movement->RequestDirectMove(SafeDirection * Movement->MaxWalkSpeed, false);
		return true;
	}

	Enemy.AddMovementInput(SafeDirection, 1.0f, true);
	return false;
}

void AAscendEnemyAIController::FireProjectile(AAscendEnemyCharacter& Enemy, APawn& Target)
{
	if (Enemy.IsRangedAttacking()) { return; }
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Origin = Enemy.GetActorLocation() + FVector(0.0f, 0.0f, 55.0f);
	const FVector AimPoint = Target.GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
	const FVector Direction = (AimPoint - Origin).GetSafeNormal();
	const FVector Facing = Direction.GetSafeNormal2D();
	if (Facing.IsNearlyZero()) { return; }
	Enemy.SetActorRotation(Facing.Rotation());
	if (!Enemy.PlayRangedAttackAnimation()) { return; }
	// Authored ranged profiles emit from their release notify (or their explicit
	// no-animation fallback). Keep the legacy projectile path for unconfigured AI.
	if (Enemy.MeleeCombat && Enemy.MeleeCombat->Profile) { return; }

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = &Enemy;
	SpawnParameters.Instigator = &Enemy;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (AAscendRangedProjectile* Projectile = World->SpawnActor<AAscendRangedProjectile>(
		AAscendRangedProjectile::StaticClass(), Origin, Direction.Rotation(), SpawnParameters))
	{
		Projectile->InitializeProjectile(
			Direction,
			Enemy.MeleeCombat && Enemy.MeleeCombat->Profile ? Enemy.MeleeCombat->Profile->EnemyRangedAttack.Damage : Enemy.GetProjectileDamage(),
			Enemy.MeleeCombat && Enemy.MeleeCombat->Profile ? Enemy.MeleeCombat->Profile->EnemyRangedAttack.ProjectileSpeed : Enemy.GetProjectileSpeed(),
			Enemy.MeleeCombat && Enemy.MeleeCombat->Profile ? Enemy.MeleeCombat->Profile->EnemyRangedAttack.ProjectileRadius : Enemy.GetProjectileRadius());
	}
}
