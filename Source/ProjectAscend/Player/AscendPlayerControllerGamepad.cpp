#include "Player/AscendPlayerController.h"

#include "AscendGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Energy/AscendEnergyComponent.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "InputCoreTypes.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

FVector AAscendPlayerController::GamepadDirectionToWorld(const FVector2D& Stick) const
{
	const float CameraYaw = PlayerCameraManager ? PlayerCameraManager->GetCameraRotation().Yaw : 0.0f;
	const FRotationMatrix Basis(FRotator(0.0f, CameraYaw, 0.0f));
	return Basis.GetUnitAxis(EAxis::X) * Stick.Y + Basis.GetUnitAxis(EAxis::Y) * Stick.X;
}

void AAscendPlayerController::ProcessGamepadInput(float DeltaTime)
{
	const AAscendCharacterBase* Avatar = Cast<AAscendCharacterBase>(GetPawn());
	if (!GetPawn() || (Avatar && Avatar->IsDead())) { LockedTarget.Reset(); return; }
	float MouseX = 0.0f, MouseY = 0.0f;
	GetInputMouseDelta(MouseX, MouseY);
	if (FMath::Abs(MouseX) + FMath::Abs(MouseY) > 1.0f) { bUsingGamepad = false; }
	if (!bUsingGamepad) { return; }
	if (!GamepadMoveValue.IsNearlyZero())
	{
		LastMoveDirection = GamepadDirectionToWorld(GamepadMoveValue).GetSafeNormal2D();
		const auto* Melee = GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>();
		if ((!Melee || !Melee->IsAttacking()) && (!Avatar || !Avatar->IsRangedAttacking()))
		{
			const FVector Direction = GamepadDirectionToWorld(GamepadMoveValue).GetSafeNormal2D();
			GetPawn()->AddMovementInput(Direction, FMath::Min(GamepadMoveValue.Size(), 1.0f));
			GetPawn()->SetActorRotation(Direction.Rotation());
		}
	}
	const bool Switch = GamepadSwitchValue.Size() > 0.6f && !bTargetSwitchLatched;
	RefreshLockTarget(Switch ? GamepadSwitchValue.GetSafeNormal() : FVector2D::ZeroVector);
	if (GamepadSwitchValue.Size() > 0.6f) { bTargetSwitchLatched = true; }
	else if (GamepadSwitchValue.Size() < 0.3f) { bTargetSwitchLatched = false; }
	if (LockedTarget.IsValid())
	{
		DrawDebugSphere(GetWorld(), LockedTarget->GetActorLocation() + FVector(0, 0, 120), 18, 12, FColor::Yellow, false, -1, 0, 2);
	}
}

void AAscendPlayerController::BindCombatActions()
{
	UEnhancedInputComponent* Enhanced = CastChecked<UEnhancedInputComponent>(InputComponent);
	// Asset references are kept by the mapping context; physical keys live exclusively in IMC_Default.
	const TCHAR* Buttons[] = {
		TEXT("IA_LightAttack"), TEXT("IA_HeavyAttack"),
		TEXT("IA_GamepadLightAttack"), TEXT("IA_GamepadHeavyAttack"), TEXT("IA_GamepadDodge"),
		TEXT("IA_GamepadSkill1"), TEXT("IA_GamepadSkill2"), TEXT("IA_GamepadSkill3")
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Buttons); ++Index)
	{
		const FString Path = FString(TEXT("/Game/Input/Actions/")) + Buttons[Index];
		UInputAction* Action = LoadObject<UInputAction>(nullptr, *Path);
		if (!ensureMsgf(Action, TEXT("Missing input asset: %s"), *Path)) { continue; }
		const int32 Command = Index < 2 ? Index : Index - 2;
		const bool bGamepad = Index >= 2;
		Enhanced->BindAction(Action, ETriggerEvent::Started, this, &ThisClass::HandleMappedButton, Command, bGamepad, true);
		Enhanced->BindAction(Action, ETriggerEvent::Completed, this, &ThisClass::HandleMappedButton, Command, bGamepad, false);
		Enhanced->BindAction(Action, ETriggerEvent::Canceled, this, &ThisClass::HandleMappedButton, Command, bGamepad, false);
	}
	const TCHAR* Sticks[] = { TEXT("IA_GamepadMove"), TEXT("IA_GamepadSwitchTarget") };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UInputAction* Action = LoadObject<UInputAction>(nullptr, *(FString(TEXT("/Game/Input/Actions/")) + Sticks[Index]));
		if (!ensure(Action)) { continue; }
		for (ETriggerEvent Event : { ETriggerEvent::Triggered, ETriggerEvent::Completed, ETriggerEvent::Canceled })
		{
			Enhanced->BindAction(Action, Event, this, &ThisClass::HandleGamepadStick, Index == 0);
		}
	}
	if (UInputAction* Move = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move")))
	{
		Enhanced->BindAction(Move, ETriggerEvent::Triggered, this, &ThisClass::HandleKeyboardActivity);
	}
	// Skill2 is unbound on purpose: RT now holds the elemental energy absorb.
	if (UInputAction* Absorb = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_GamepadAbsorbEnergy")))
	{
		Enhanced->BindAction(Absorb, ETriggerEvent::Started, this, &ThisClass::HandleEnergyAbsorbInput, true);
		Enhanced->BindAction(Absorb, ETriggerEvent::Completed, this, &ThisClass::HandleEnergyAbsorbInput, false);
		Enhanced->BindAction(Absorb, ETriggerEvent::Canceled, this, &ThisClass::HandleEnergyAbsorbInput, false);
	}
}

void AAscendPlayerController::HandleKeyboardActivity(const FInputActionValue& Value)
{
	bUsingGamepad = false;
}

void AAscendPlayerController::HandleEnergyAbsorbInput(const FInputActionValue& Value, bool bPressed)
{
	if (bPressed) { bUsingGamepad = true; }
	AAscendCharacterBase* Avatar = Cast<AAscendCharacterBase>(GetPawn());
	if (!Avatar || Avatar->IsDead())
	{
		// Losing the pawn (or dying) with the trigger held must not leave the pull running.
		if (Avatar && Avatar->Energy) { Avatar->Energy->SetAbsorbing(false); }
		return;
	}
	if (Avatar->Energy) { Avatar->Energy->SetAbsorbing(bPressed); }
}

void AAscendPlayerController::HandleGamepadStick(const FInputActionValue& Value, bool bMove)
{
	FVector2D& StoredValue = bMove ? GamepadMoveValue : GamepadSwitchValue;
	StoredValue = Value.Get<FVector2D>();
	if (bMove && !StoredValue.IsNearlyZero()) { LastMoveDirection = GamepadDirectionToWorld(StoredValue).GetSafeNormal2D(); }
	if (!StoredValue.IsNearlyZero()) { bUsingGamepad = true; }
}

void AAscendPlayerController::HandleMappedButton(const FInputActionValue& Value, int32 Command, bool bGamepad, bool bPressed)
{
	if (bPressed) { bUsingGamepad = bGamepad; }
	if (Command >= 3)
	{
		const FGameplayTag Slots[] = { AscendGameplayTags::InputTag_Ability_Slot1, AscendGameplayTags::InputTag_Ability_Slot2, AscendGameplayTags::InputTag_Ability_Slot3 };
		if (bPressed) { Input_AbilityInputTagPressed(Slots[Command - 3]); }
		else { Input_AbilityInputTagReleased(Slots[Command - 3]); }
		return;
	}
	if (!bPressed) { return; }
	const AAscendCharacterBase* Avatar = Cast<AAscendCharacterBase>(GetPawn());
	if (!GetPawn() || (Avatar && Avatar->IsDead())) { return; }
	if (Command == 0) { FireLightAttack(); }
	else if (Command == 1) { FireHeavyAttack(); }
	else if (Command == 2) { PerformGamepadDodge(); }
}

void AAscendPlayerController::RefreshLockTarget(const FVector2D& SwitchDirection)
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn) { LockedTarget.Reset(); return; }
	const FVector Origin = ControlledPawn->GetActorLocation();
	auto IsCandidate = [&](AAscendEnemyCharacter* Enemy)
	{
		if (!IsValid(Enemy) || Enemy->IsDead() || Enemy->IsActorBeingDestroyed() ||
			FVector::DistSquared(Origin, Enemy->GetActorLocation()) > FMath::Square(LockRange)) { return false; }
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AscendLockTarget), false, ControlledPawn);
		// Only static geometry occludes lock-on; our projectiles must not break it.
		const bool Blocked = GetWorld()->LineTraceSingleByObjectType(Hit, Origin, Enemy->GetActorLocation(),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		return !Blocked;
	};
	if (!IsCandidate(LockedTarget.Get())) { LockedTarget.Reset(); }
	if (LockedTarget.IsValid() && SwitchDirection.IsNearlyZero())
	{
		AAscendEnemyCharacter* Closest = LockedTarget.Get();
		float ClosestDistance = FVector::Dist2D(Origin, Closest->GetActorLocation());
		for (TActorIterator<AAscendEnemyCharacter> It(GetWorld()); It; ++It)
		{
			AAscendEnemyCharacter* Candidate = *It;
			if (Candidate == Closest || !IsCandidate(Candidate)) { continue; }
			const float CandidateDistance = FVector::Dist2D(Origin, Candidate->GetActorLocation());
			if (CandidateDistance + AutoSwitchTargetHysteresis < ClosestDistance)
			{
				Closest = Candidate;
				ClosestDistance = CandidateDistance;
			}
		}
		LockedTarget = Closest;
		return;
	}
	const FVector Reference = LockedTarget.IsValid() ? LockedTarget->GetActorLocation() : Origin;
	const FVector Desired = GamepadDirectionToWorld(SwitchDirection).GetSafeNormal2D();
	AAscendEnemyCharacter* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<AAscendEnemyCharacter> It(GetWorld()); It; ++It)
	{
		AAscendEnemyCharacter* Enemy = *It;
		if (Enemy == LockedTarget.Get() || !IsCandidate(Enemy)) { continue; }
		float Score = FVector::DistSquared(Origin, Enemy->GetActorLocation());
		if (!SwitchDirection.IsNearlyZero() && LockedTarget.IsValid())
		{
			const FVector Offset = Enemy->GetActorLocation() - Reference;
			const float Alignment = FVector::DotProduct(Offset.GetSafeNormal2D(), Desired);
			if (Alignment < 0.25f) { continue; }
			Score = (1.0f - Alignment) * LockRange + Offset.Size2D() * 0.1f;
		}
		if (Score < BestScore) { Best = Enemy; BestScore = Score; }
	}
	if (Best) { LockedTarget = Best; }
}

AAscendEnemyCharacter* AAscendPlayerController::FindMagnetTarget(float Range, float HalfAngleDegrees) const
{
	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || Range <= 0.f) { return nullptr; }
	const FVector Origin = ControlledPawn->GetActorLocation();
	const FVector Forward = ControlledPawn->GetActorForwardVector().GetSafeNormal2D();
	const float CosLimit = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(HalfAngleDegrees, 1.f, 180.f)));
	AAscendEnemyCharacter* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AAscendEnemyCharacter> It(GetWorld()); It; ++It)
	{
		AAscendEnemyCharacter* Enemy = *It;
		if (!IsValid(Enemy) || Enemy->IsDead() || Enemy->IsActorBeingDestroyed()) { continue; }
		const FVector Offset = Enemy->GetActorLocation() - Origin;
		const float Distance = Offset.Size2D();
		// Only the nearest enemy inside the cone counts, so a swing never turns to a far target.
		if (Distance > Range || Distance <= KINDA_SMALL_NUMBER || Distance >= BestDistance) { continue; }
		if (FVector::DotProduct(Offset.GetSafeNormal2D(), Forward) < CosLimit) { continue; }
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AscendMeleeMagnet), false, ControlledPawn);
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Origin, Enemy->GetActorLocation(),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params)) { continue; }
		Best = Enemy;
		BestDistance = Distance;
	}
	return Best;
}

bool AAscendPlayerController::IsMagnetCandidate(const AAscendEnemyCharacter* Enemy, float Range) const
{
	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || Range <= 0.f || !IsValid(Enemy) || Enemy->IsDead() || Enemy->IsActorBeingDestroyed()) { return false; }
	const FVector Origin = ControlledPawn->GetActorLocation();
	if (FVector::DistSquared2D(Origin, Enemy->GetActorLocation()) > FMath::Square(Range)) { return false; }
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AscendMeleeMagnet), false, ControlledPawn);
	Params.AddIgnoredActor(Enemy);
	return !GetWorld()->LineTraceSingleByObjectType(Hit, Origin, Enemy->GetActorLocation(),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

void AAscendPlayerController::DashInFrontOfTarget(APawn* Avatar, const AAscendEnemyCharacter* Target, float StopDistance, float DashDuration)
{
	ACharacter* DashCharacter = Cast<ACharacter>(Avatar);
	UCharacterMovementComponent* Movement = DashCharacter ? DashCharacter->GetCharacterMovement() : nullptr;
	if (!DashCharacter || !Movement || !Target) { return; }
	const FVector TargetLocation = Target->GetActorLocation();
	// Approach points from the target back toward the attacker, so adding the standoff along it
	// stops the dash short of the target instead of overshooting past it.
	FVector Approach = (DashCharacter->GetActorLocation() - TargetLocation).GetSafeNormal2D();
	if (Approach.IsNearlyZero()) { Approach = Target->GetActorForwardVector().GetSafeNormal2D(); }
	FVector Destination = TargetLocation + Approach * FMath::Max(StopDistance, 0.f);
	Destination.Z = DashCharacter->GetActorLocation().Z;
	const FVector Travel = (Destination - DashCharacter->GetActorLocation()).GetSafeNormal2D() *
		FVector::Dist2D(Destination, DashCharacter->GetActorLocation());
	// Turn first: the dash is a root motion source, so facing cannot be corrected mid-flight.
	const FVector Facing = (TargetLocation - DashCharacter->GetActorLocation()).GetSafeNormal2D();
	if (!Facing.IsNearlyZero()) { DashCharacter->SetActorRotation(Facing.Rotation()); }
	if (Travel.SizeSquared() <= 1.f) { return; }
	// A constant force over a fixed window: short dashes stay responsive instead of scaling speed
	// with distance. Collision still stops it at a wall, because this is movement, not a teleport.
	const float Duration = FMath::Max(DashDuration, 0.02f);
	Movement->RemoveRootMotionSource(TEXT("MeleeMagnet"));
	// The attack montage carries baked root motion, and CharacterMovement ignores every root motion
	// source while animation root motion is being applied, so the dash would move for a frame or two
	// and then be swallowed. Stand animation root motion down for the dash window and restore it:
	// the montage keeps playing (poses, notifies and damage windows are untouched), it just stops
	// adding its own forward step while the dash covers that distance.
	if (UAnimInstance* Anim = DashCharacter->GetMesh() ? DashCharacter->GetMesh()->GetAnimInstance() : nullptr)
	{
		Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
		TWeakObjectPtr<UAnimInstance> WeakAnim = Anim;
		FTimerHandle RestoreRootMotion;
		GetWorldTimerManager().SetTimer(RestoreRootMotion, [WeakAnim]()
		{
			if (WeakAnim.IsValid()) { WeakAnim->SetRootMotionMode(ERootMotionMode::RootMotionFromMontagesOnly); }
		}, Duration, false);
	}
	TSharedPtr<FRootMotionSource_ConstantForce> Dash = MakeShared<FRootMotionSource_ConstantForce>();
	Dash->InstanceName = TEXT("MeleeMagnet");
	Dash->Priority = 600; // Above the dodge, so a swing that starts during one still closes in.
	Dash->AccumulateMode = ERootMotionAccumulateMode::Override;
	Dash->Force = Travel / Duration;
	Dash->Duration = Duration;
	Dash->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Dash->FinishVelocityParams.ClampVelocity = Movement->MaxWalkSpeed;
	Movement->ApplyRootMotionSource(Dash);
	// Numbers behind the ascend.Combat.Debug visualization: how far the dash has to cover and how
	// hard it pushes. Tuning the duration without this is guesswork.
	if (const IConsoleVariable* Debug = IConsoleManager::Get().FindConsoleVariable(TEXT("ascend.Combat.Debug")); Debug && Debug->GetInt() != 0)
	{
		UE_LOG(LogTemp, Display, TEXT("[AscendMagnet] target=%s gap=%.0f travel=%.0f speed=%.0f duration=%.3f stop=%.0f"),
			*GetNameSafe(Target), FVector::Dist2D(DashCharacter->GetActorLocation(), TargetLocation), Travel.Size(),
			Dash->Force.Size(), Duration, FMath::Max(StopDistance, 0.f));
	}
}

FVector AAscendPlayerController::ResolveDodgeDirection() const
{
	if (bUsingGamepad && !GamepadMoveValue.IsNearlyZero()) { return GamepadDirectionToWorld(GamepadMoveValue).GetSafeNormal2D(); }
	if (const APawn* Avatar = GetPawn())
	{
		const FVector PendingDirection = Avatar->GetPendingMovementInputVector().GetSafeNormal2D();
		if (!PendingDirection.IsNearlyZero()) { return PendingDirection; }
		if (!LastMoveDirection.IsNearlyZero()) { return LastMoveDirection; }
		return Avatar->GetLastMovementInputVector().GetSafeNormal2D();
	}
	return FVector::ZeroVector;
}

void AAscendPlayerController::PerformGamepadDodge()
{
	ACharacter* ControlledCharacter = Cast<ACharacter>(GetPawn());
	if (!ControlledCharacter || GetWorld()->GetTimeSeconds() < NextDodgeTime) { return; }
	// Capture input before cancelling the attack clears buffered movement.
	const FVector DodgeDirection = ResolveDodgeDirection();
	if (DodgeDirection.IsNearlyZero()) { return; }
	bQueuedRangedLight = false;
	GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
	LastMoveDirection = DodgeDirection;
	UCharacterMovementComponent* Movement = ControlledCharacter->GetCharacterMovement();
	if (AAscendCharacterBase* Avatar = Cast<AAscendCharacterBase>(ControlledCharacter); Avatar && !Avatar->TryInterruptNormalAttack()) { return; }
	if (!Movement->IsMovingOnGround()) { return; }
	// A profile that authors dodge clips also owns how far and how long that dodge travels, so
	// the displacement can match the animation instead of ending long before it does.
	float Speed = DodgeSpeed, Duration = DodgeDuration;
	if (AAscendCharacterBase* AscendAvatar = Cast<AAscendCharacterBase>(ControlledCharacter))
	{
		AscendAvatar->PlayDodgeAnimation(DodgeDirection);
		if (const UAscendMeleeProfile* CombatProfile = AscendAvatar->MeleeCombat ? AscendAvatar->MeleeCombat->Profile.Get() : nullptr)
		{
			if (CombatProfile->Dodge.Speed > 0.f) { Speed = CombatProfile->Dodge.Speed; }
			if (CombatProfile->Dodge.Duration > 0.f) { Duration = CombatProfile->Dodge.Duration; }
		}
	}
	TSharedPtr<FRootMotionSource_ConstantForce> Dodge = MakeShared<FRootMotionSource_ConstantForce>();
	Dodge->InstanceName = TEXT("GamepadDodge");
	Dodge->Priority = 500;
	Dodge->AccumulateMode = ERootMotionAccumulateMode::Override;
	Dodge->Force = DodgeDirection * FMath::Max(Speed, 0.0f);
	Dodge->Duration = FMath::Max(Duration, 0.01f);
	Dodge->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Dodge->FinishVelocityParams.ClampVelocity = Movement->MaxWalkSpeed;
	Movement->ApplyRootMotionSource(Dodge);
	NextDodgeTime = GetWorld()->GetTimeSeconds() + FMath::Max(DodgeCooldown, Dodge->Duration);
}
