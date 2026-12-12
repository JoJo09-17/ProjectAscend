#include "Combat/AscendSaberAnimInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeProfile.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendPlayer3CComponent.h"
#include "Combat/AscendPlayer3CProfile.h"

float UAscendSaberAnimInstance::CalculateMovementDirection(const FVector& Velocity, const FRotator& Facing)
{
	const FVector Local = FRotator(0.f, Facing.Yaw, 0.f).UnrotateVector(Velocity);
	return FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
}

void UAscendSaberAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const APawn* Owner = TryGetPawnOwner();
	if (!Owner) { bSaberShouldMove = false; return; }
	const FVector Velocity = Owner->GetVelocity();
	const auto* Controls = Owner->FindComponentByClass<UAscendPlayer3CComponent>();
	const float ReferenceSpeed = Controls ? Controls->GetSettings().LocomotionReferenceSpeed : 600.f;
	SaberLocomotionPlayRate = FMath::Clamp(Velocity.Size2D() / FMath::Max(1.f, ReferenceSpeed), 1.f, 3.f);
	const bool bWasMoving = bSaberShouldMove;
	const float OldDirection = SaberMovementDirection;
	const bool bOldCombat = bSaberCombatPose;
	const auto* Combat = Owner->FindComponentByClass<UAscendMeleeCombatComponent>();
	const UAscendMeleeProfile* Profile = Combat ? Combat->Profile.Get() : nullptr;
	const auto* Character = Cast<ACharacter>(Owner);
	const auto* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	// Continue the moving pose during braking; releasing input is not yet idle.
	bSaberShouldMove = Velocity.SizeSquared2D() > FMath::Square(3.f);
	// A direction reversal briefly crosses zero velocity even though the stick is held.
	const bool bArcherStride = Profile && Profile->CombatStyle == EAscendCombatProfileStyle::Archer &&
		Movement && Movement->IsMovingOnGround() && !Movement->GetCurrentAcceleration().IsNearlyZero();
	bSaberShouldMove |= bArcherStride;
	if (bSaberShouldMove)
	{
		const FVector& Travel = bArcherStride && Velocity.SizeSquared2D() < FMath::Square(3.f)
			? Movement->GetCurrentAcceleration() : Velocity;
		SaberMovementDirection = CalculateMovementDirection(Travel, Owner->GetActorRotation());
	}
	if (!Profile) { return; }
	SaberCombatPoseBlendTime = FMath::Max(.01f, Profile->CombatPoseBlendTime);
	const bool bFalling = Movement && Movement->IsFalling();
	const auto* AscendCharacter = Cast<AAscendCharacterBase>(Owner);
	const bool bDead = AscendCharacter && AscendCharacter->IsDead();
	bool bPriorityAnimation = Combat->IsAttacking() || (AscendCharacter && AscendCharacter->IsRangedAttacking());
	const FName LocomotionGroup = Profile->CombatStyle == EAscendCombatProfileStyle::Archer ? TEXT("ArcherLocomotionGroup") : TEXT("SaberLocomotionGroup");
	// Include remote attacks, dodge, hit reactions and blending-out priority montages.
	for (const FAnimMontageInstance* Instance : MontageInstances)
	{
		if (Instance && Instance->IsActive() && Instance->Montage &&
			Instance->Montage->GetGroupName() != LocomotionGroup) { bPriorityAnimation = true; }
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (bPriorityAnimation || bHoldCombatPose) { CombatPoseUntil = Now + Profile->CombatPoseDuration; }
	bSaberCombatPose = Profile->bAlwaysCombatPose || bHoldCombatPose || Now < CombatPoseUntil;
	if (bWasFalling && !bFalling)
	{
		const UAnimSequence* Landing = bAirCombatPose ? Profile->CombatMovement.JumpEnd.Get() : Profile->RelaxedMovement.JumpEnd.Get();
		AirPoseUntil = Now + (Landing ? Landing->GetPlayLength() : .3f);
	}
	if (!bWasFalling && (bFalling || Now >= AirPoseUntil)) { bAirCombatPose = bSaberCombatPose; }
	const FAscendSaberMovementClips& AirClips = bAirCombatPose ? Profile->CombatMovement : Profile->RelaxedMovement;
	SaberJumpStart = AirClips.JumpStart; SaberJumpLoop = AirClips.JumpLoop; SaberJumpEnd = AirClips.JumpEnd;
	const float Speed = Velocity.Size2D();
	const bool bRunning = Speed >= Profile->WalkRunThreshold;
	if (bPriorityAnimation || bDead || bFalling)
	{
		StopLocomotionTransition(Profile->LocomotionTransitionBlendTime);
	}
	else if (bHasMovementSample && !bWasFalling)
	{
		if (LocomotionMontage && Montage_IsActive(LocomotionMontage) &&
			(bTransitionWasMoving != bSaberShouldMove ||
			 (bSaberShouldMove && (FMath::Abs(FMath::FindDeltaAngleDegrees(TransitionDirection, SaberMovementDirection)) > 70.f ||
				(bTransitionIsModeChange && bTransitionWasRunning != bRunning)))))
		{
			StopLocomotionTransition(Profile->LocomotionTransitionBlendTime);
		}
		if (bOldCombat != bSaberCombatPose)
		{
			// The authored mode transitions travel forward; use pose blending for strafing.
			UAnimSequence* Clip = nullptr;
			if (!bSaberShouldMove) { Clip = bSaberCombatPose ? Profile->IdleToCombat.Get() : Profile->CombatToIdle.Get(); }
			else if (FMath::Abs(SaberMovementDirection) < 45.f)
			{
				Clip = bRunning ? (bSaberCombatPose ? Profile->RunToCombat.Get() : Profile->CombatToRun.Get()) :
					(bSaberCombatPose ? Profile->WalkToCombat.Get() : Profile->CombatToWalk.Get());
			}
			PlayLocomotionTransition(Clip, Profile);
			bTransitionIsModeChange = true;
		}
		else if (bWasMoving != bSaberShouldMove)
		{
			const FAscendSaberMovementClips& Clips = bSaberCombatPose ? Profile->CombatMovement : Profile->RelaxedMovement;
			// Predict a full-input run start, without waiting for velocity to reach run speed.
			const bool bRunStart = bRunning || (Movement && Movement->GetMaxSpeed() >= Profile->WalkRunThreshold &&
				Movement->GetCurrentAcceleration().SizeSquared2D() > FMath::Square(Movement->GetMaxAcceleration() * .7f));
			const bool bRunClip = bSaberShouldMove ? bRunStart : bMovementWasRunning;
			const auto& Candidates = bSaberShouldMove ? (bRunClip ? Clips.RunStart : Clips.WalkStart) : (bRunClip ? Clips.RunStop : Clips.WalkStop);
			const float Direction = bSaberShouldMove ? SaberMovementDirection : OldDirection;
			const int32 Index = FMath::Clamp(FMath::RoundToInt((Direction + 180.f) / 45.f), 0, 8);
			PlayLocomotionTransition(Candidates.IsValidIndex(Index) ? Candidates[Index].Get() : nullptr, Profile);
			bTransitionIsModeChange = false;
		}
	}
	if (bSaberShouldMove)
	{
		if (!bWasMoving || bRunning || (Movement && !Movement->GetCurrentAcceleration().IsNearlyZero())) { bMovementWasRunning = bRunning; }
	}
	bWasFalling = bFalling; bHasMovementSample = true;
}

void UAscendSaberAnimInstance::StopLocomotionTransition(float BlendTime)
{
	if (LocomotionMontage && Montage_IsActive(LocomotionMontage)) { Montage_Stop(BlendTime, LocomotionMontage); }
}

void UAscendSaberAnimInstance::PlayLocomotionTransition(UAnimSequence* Sequence, const UAscendMeleeProfile* Profile)
{
	StopLocomotionTransition(Profile->LocomotionTransitionBlendTime);
	if (!Sequence) { return; }
	const FName Slot = Profile->CombatStyle == EAscendCombatProfileStyle::Archer ? TEXT("ArcherLocomotionSlot") : TEXT("SaberLocomotionSlot");
	LocomotionMontage = PlaySlotAnimationAsDynamicMontage(Sequence, Slot,
		Profile->LocomotionTransitionBlendTime, Profile->LocomotionTransitionBlendTime,
		FMath::Max(.1f, Profile->LocomotionTransitionPlayRate), 1);
	bTransitionWasMoving = bSaberShouldMove;
	bTransitionWasRunning = TryGetPawnOwner() && TryGetPawnOwner()->GetVelocity().Size2D() >= Profile->WalkRunThreshold;
	TransitionDirection = SaberMovementDirection;
}
