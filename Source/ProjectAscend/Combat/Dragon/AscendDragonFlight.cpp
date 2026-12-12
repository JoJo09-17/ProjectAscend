#include "Combat/Dragon/AscendElementalDragon.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"

UAnimMontage* AAscendElementalDragon::SelectHitReaction(const FVector& SourceLocation) const
{
	return bAirborne && Settings().AirHitMontage ? Settings().AirHitMontage.Get() : Super::SelectHitReaction(SourceLocation);
}

void AAscendElementalDragon::MulticastFlightMode_Implementation(bool bFlying)
{
	bAirborne = bFlying;
	auto* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	Movement->SetAvoidanceEnabled(!bFlying);
	Movement->MaxFlySpeed = Settings().FlightSpeed;
	Movement->BrakingDecelerationFlying = Movement->BrakingDecelerationWalking;
	Movement->SetMovementMode(bFlying ? MOVE_Flying : MOVE_Walking);
}

bool AAscendElementalDragon::IsFlightPathClear(const FVector& Start, const FVector& End) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DragonFlight), false, this);
	return !GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(GetCapsuleComponent()->GetScaledCapsuleRadius(), GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), Params);
}

bool AAscendElementalDragon::BeginTakeOff()
{
	const auto& S = Settings();
	if (!HasAuthority() || !S.bEnableFlight || bAirborne || IsDead() || IsHitReacting() || ActionMontage || !IsTargetAlive()
		|| MeleeCombat->IsAttackMovementLocked() || !S.TakeOffMontage || !S.LandMontage || !GetCharacterMovement()->IsMovingOnGround()) { return false; }
	NextFlightTime = GetWorld()->GetTimeSeconds() + S.FlightCooldown;
	TakeOffOrigin = GetActorLocation();
	if (!IsFlightPathClear(TakeOffOrigin, TakeOffOrigin + FVector(0, 0, S.FlightHeight))) { return false; }
	StopMoving();
	bWantsLanding = false; bReturnAfterLanding = false; bLandingTouchdown = false;
	FlightBlockedSince = 0.;
	FlightUntil = GetWorld()->GetTimeSeconds() + S.FlightDuration + S.TakeOffMontage->GetPlayLength();
	MulticastFlightMode(true);
	MulticastPlayAction(S.TakeOffMontage, 1.f, INDEX_NONE, EAscendDragonState::TakingOff);
	if (!ActionMontage) { MulticastFlightMode(false); return false; }
	return true;
}

void AAscendElementalDragon::SteerFlight(const FVector& Goal, float Speed, float DeltaSeconds)
{
	if (IsHitReacting() || MeleeCombat->IsAttackMovementLocked()) { return; }
	auto* Movement = GetCharacterMovement();
	const FVector Offset = Goal - GetActorLocation();
	const float Distance = Offset.Size();
	if (Distance < 8.f) { Movement->StopMovementImmediately(); return; }
	Movement->MaxFlySpeed = FMath::Min(Speed, FMath::Max(25.f, Distance * 2.f));
	FVector Direction = Offset.GetSafeNormal();
	const float Probe = FMath::Min(Distance, Settings().FlightObstacleLookAhead);
	if (!IsFlightPathClear(GetActorLocation(), GetActorLocation() + Direction * Probe))
	{
		bool bFound = false;
		for (float Angle : {45.f, -45.f, 90.f, -90.f})
		{
			const FVector Candidate = Direction.RotateAngleAxis(Angle, FVector::UpVector);
			if (IsFlightPathClear(GetActorLocation(), GetActorLocation() + Candidate * Probe)) { Direction = Candidate; bFound = true; break; }
		}
		if (!bFound)
		{
			Movement->StopMovementImmediately();
			if (FlightBlockedSince == 0.) { FlightBlockedSince = GetWorld()->GetTimeSeconds(); }
			if (GetWorld()->GetTimeSeconds() - FlightBlockedSince > Settings().FlightBlockedTimeout) { bWantsLanding = true; }
			return;
		}
	}
	FlightBlockedSince = 0.;
	AddMovementInput(Direction, 1.f);
}

bool AAscendElementalDragon::FindLandingSpot(FVector& OutLocation) const
{
	const FVector Here = GetActorLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DragonLanding), false, this);
	if (DragonTarget) { Params.AddIgnoredActor(DragonTarget); }
	for (int32 I = 0; I < 10; ++I)
	{
		FVector Candidate = I == 9 ? HomeLocation : Here;
		if (I > 0 && I < 9) { Candidate += FVector(Settings().LandingSearchRadius, 0, 0).RotateAngleAxis((I-1) * 45.f, FVector::UpVector); }
		FHitResult Ground;
		if (!GetWorld()->LineTraceSingleByChannel(Ground, FVector(Candidate.X, Candidate.Y, Here.Z),
			FVector(Candidate.X, Candidate.Y, FMath::Min(Here.Z, HomeLocation.Z) - Settings().FlightHeight - 600.f), ECC_Visibility, Params)
			|| !GetCharacterMovement()->IsWalkable(Ground) || Cast<APawn>(Ground.GetActor())) { continue; }
		FNavLocation Nav;
		auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		if (Navigation && Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
		{
			if (!Navigation->ProjectPointToNavigation(Ground.ImpactPoint, Nav, FVector(100,100,120))) { continue; }
			// A distant floor under a roof is not a valid navigation landing point.
			if (FVector::Dist2D(Nav.Location, Ground.ImpactPoint) > 80.f || FMath::Abs(Nav.Location.Z-Ground.ImpactPoint.Z) > 30.f) { continue; }
		}
		Candidate = Ground.ImpactPoint + FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f);
		if (!IsFlightPathClear(Candidate, Candidate + FVector(0,0,1.f))) { continue; }
		const FVector Approach(Candidate.X, Candidate.Y, Here.Z);
		if (!IsFlightPathClear(Here, Approach) || !IsFlightPathClear(Approach, Candidate)) { continue; }
		OutLocation = Candidate;
		return true;
	}
	return false;
}

void AAscendElementalDragon::BeginLanding(bool bReturnHome)
{
	bWantsLanding = true;
	bReturnAfterLanding |= bReturnHome;
	if (DragonState == EAscendDragonState::Landing) { return; }
	MulticastCancelAction();
	StopMoving();
	if (!FindLandingSpot(LandingLocation)) { SetState(EAscendDragonState::Flying); return; }
	bLandingTouchdown = false; bLandingAnimationStarted = false;
	LandingRetryTime = GetWorld()->GetTimeSeconds() + Settings().LandingRetrySeconds;
	SetState(EAscendDragonState::Landing);
}

void AAscendElementalDragon::FinishLanding()
{
	MulticastCancelAction();
	StopMoving();
	MulticastFlightMode(false);
	bWantsLanding = false; bLandingTouchdown = false;
	NextFlightTime = GetWorld()->GetTimeSeconds() + Settings().FlightCooldown;
	if (bReturnAfterLanding || !IsTargetAlive()) { bReturnAfterLanding = false; BeginReturn(); }
	else { SetState(EAscendDragonState::Recover); StateUntil = GetWorld()->GetTimeSeconds() + Settings().InterruptedRecovery; }
}

void AAscendElementalDragon::UpdateFlight(float DeltaSeconds)
{
	const auto& S = Settings();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextPerceptionTime)
	{
		NextPerceptionTime = Now + S.PerceptionInterval;
		if (IsTargetAlive() && CanSee(DragonTarget)) { LastSeenTime = Now; LastSeenLocation = DragonTarget->GetActorLocation(); }
	}
	if (!IsTargetAlive() || Now - LastSeenTime > S.LoseSightSeconds || FVector::Dist2D(GetActorLocation(), HomeLocation) > S.LeashRadius
		|| (DragonTarget && FVector::Dist2D(DragonTarget->GetActorLocation(), HomeLocation) > S.LeashRadius))
	{
		DragonTarget = nullptr; bWantsLanding = true; bReturnAfterLanding = true;
	}
	if (Now >= FlightUntil) { bWantsLanding = true; }
	if (bWantsLanding && DragonState != EAscendDragonState::Landing) { BeginLanding(bReturnAfterLanding); }
	if (DragonState == EAscendDragonState::Landing)
	{
		if (!bLandingTouchdown && Now > LandingRetryTime)
		{
			// Moving blockers can invalidate the previously checked descent corridor.
			MulticastCancelAction(); SetState(EAscendDragonState::Flying); BeginLanding(bReturnAfterLanding); return;
		}
		const FVector Here = GetActorLocation();
		if (FVector::Dist2D(Here, LandingLocation) > 25.f)
		{
			SteerFlight(FVector(LandingLocation.X, LandingLocation.Y, Here.Z), S.FlightSpeed, DeltaSeconds); return;
		}
		const float Height = Here.Z - LandingLocation.Z;
		if (!ActionMontage && Height < S.LandingSpeed * S.LandMontage->GetPlayLength() * .5f && !bLandingAnimationStarted)
		{
			bLandingAnimationStarted = true;
			MulticastPlayAction(S.LandMontage, 1.f, INDEX_NONE, EAscendDragonState::Landing);
		}
		if (Height <= 10.f)
		{
			StopMoving(); bLandingTouchdown = true;
			if (!ActionMontage) { FinishLanding(); }
		}
		else { SteerFlight(LandingLocation, S.LandingSpeed, DeltaSeconds); }
		return;
	}
	if (DragonState == EAscendDragonState::TakingOff && ActionMontage)
	{
		const float Fraction = GetMesh()->GetAnimInstance()->Montage_GetPosition(ActionMontage) / ActionMontage->GetPlayLength();
		const float Alpha = FMath::Clamp((Fraction-S.LiftOffFraction)/(1.f-S.LiftOffFraction),0.f,1.f);
		SteerFlight(TakeOffOrigin+FVector(0,0,S.FlightHeight*FMath::SmoothStep(0.f,1.f,Alpha)), S.FlightSpeed, DeltaSeconds);
		return;
	}
	if (ActionMontage)
	{
		if (IsTargetAlive() && S.Attacks.IsValidIndex(ActiveAttack))
		{
			if (!bAimLocked && GetMesh()->GetAnimInstance()->Montage_GetPosition(ActionMontage) < ActionMontage->GetPlayLength()*S.Attacks[ActiveAttack].AimLockFraction)
			{
				LockedAimLocation = DragonTarget->GetActorLocation(); FaceLocation(LockedAimLocation, DeltaSeconds, S.AttackTurnRate);
			}
			else { bAimLocked = true; }
		}
		return;
	}
	SetState(EAscendDragonState::Flying);
	if (bWantsLanding) { SteerFlight(FVector(HomeLocation.X,HomeLocation.Y,TakeOffOrigin.Z+S.FlightHeight),S.FlightSpeed,DeltaSeconds); return; }
	const FVector Target = LastSeenLocation;
	const FVector Radial = (GetActorLocation()-Target).GetSafeNormal2D();
	const FVector Outward = Radial.IsNearlyZero() ? -GetActorForwardVector() : Radial;
	FVector Goal = Target + Outward * S.FlightAttackDistance + FVector::CrossProduct(Outward,FVector::UpVector)*S.FlightOrbitSpeed;
	Goal.Z = FMath::Max(Target.Z,TakeOffOrigin.Z) + S.FlightHeight;
	FaceLocation(Target,DeltaSeconds,S.FlightTurnRate);
	const float Distance = FVector::Dist(GetActorLocation(),Target);
	const float Angle = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,(Target-GetActorLocation()).Rotation().Yaw);
	const int32 Attack = SelectAttack(Distance,Angle,Now);
	if (Now >= FlightRecoveryUntil && FMath::Abs(GetActorLocation().Z-Goal.Z)<100.f && Attack != INDEX_NONE && BeginAttack(Attack)) { return; }
	SteerFlight(Goal,S.FlightSpeed,DeltaSeconds);
}

void AAscendElementalDragon::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (HasAuthority() && bAirborne && IsDead()) { FinishAirDeath(); }
}

void AAscendElementalDragon::FinishAirDeath()
{
	MulticastCancelAction();
	MulticastFlightMode(false);
	SetState(EAscendDragonState::Dead);
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Settings().AirDeathMontage) { MulticastPlayAction(Settings().AirDeathMontage,1.f,INDEX_NONE,EAscendDragonState::Dead); }
	HandleDeathFinished();
}
