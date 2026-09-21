#include "AscendPlayerController.h"

#include "AbilitySystemInterface.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Input/AscendInputComponent.h"
#include "Player/AscendAbilitySlotComponent.h"
#include "InputCoreTypes.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "TimerManager.h"

AAscendPlayerController::AAscendPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;

	AbilitySlotComponent = CreateDefaultSubobject<UAscendAbilitySlotComponent>(TEXT("AbilitySlotComponent"));
}

void AAscendPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	BindCombatActions();
}

void AAscendPlayerController::OnPossess(APawn* aPawn)
{
	Super::OnPossess(aPawn);
	if (auto* Avatar = Cast<AAscendCharacterBase>(aPawn))
	{
		Avatar->OnRangedAttackFinished.RemoveAll(this);
		Avatar->OnRangedAttackFinished.AddUObject(this, &AAscendPlayerController::HandleRangedAttackFinished);
		Avatar->OnRangedComboReady.RemoveAll(this);
		Avatar->OnRangedComboReady.AddUObject(this, &AAscendPlayerController::ExecuteQueuedRangedAttack);
	}
	if (!InputConfig.IsEmpty())
	{
		BindingInput(InputConfig);
	}
}

void AAscendPlayerController::OnUnPossess()
{
	if (auto* Avatar = Cast<AAscendCharacterBase>(GetPawn()))
	{
		Avatar->OnRangedAttackFinished.RemoveAll(this);
		Avatar->OnRangedComboReady.RemoveAll(this);
	}
	GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
	bQueuedRangedLight = false;
	LockedTarget.Reset();
	bTargetSwitchLatched = false;
	GamepadMoveValue = FVector2D::ZeroVector;
	LastMoveDirection = FVector::ZeroVector;
	GamepadSwitchValue = FVector2D::ZeroVector;
	NextDodgeTime = 0.0;
	Super::OnUnPossess();
}

void AAscendPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateMouseFacing();
}

void AAscendPlayerController::UpdateMouseFacing(bool bContinueCombo)
{
	APawn* ControlledPawn = GetPawn();
	if (const auto* Avatar = Cast<AAscendCharacterBase>(ControlledPawn); Avatar && Avatar->IsRangedAttacking() && !bContinueCombo) { return; }
	if (ControlledPawn)
		if (const auto* Melee = ControlledPawn->FindComponentByClass<UAscendMeleeCombatComponent>(); Melee && Melee->IsAttacking()) { return; }
	if (bUsingGamepad || !IsLocalController() || !ControlledPawn || IsPaused())
	{
		return;
	}

	FVector RayOrigin, RayDirection;
	if (!DeprojectMousePositionToWorld(RayOrigin, RayDirection) || FMath::IsNearlyZero(RayDirection.Z))
	{
		return;
	}

	// Aim on the character's horizontal plane, so props and projectiles do not
	// make the aim jump when the cursor crosses their visibility collision.
	const FVector PawnLocation = ControlledPawn->GetActorLocation();
	const float Distance = (PawnLocation.Z - RayOrigin.Z) / RayDirection.Z;
	if (Distance <= 0.0f)
	{
		return;
	}
	const FVector Facing = (RayOrigin + Distance * RayDirection - PawnLocation).GetSafeNormal2D();
	if (!Facing.IsNearlyZero())
	{
		ControlledPawn->SetActorRotation(FRotator(0.0f, Facing.Rotation().Yaw, 0.0f));
	}
}

FVector AAscendPlayerController::GetMouseHitLocation()
{
	FHitResult Hit;
	GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit);

	if (Hit.bBlockingHit)
	{
		return Hit.ImpactPoint;
	}

	return FVector::ZeroVector;
}

void AAscendPlayerController::BindingInput(const TMap<FGameplayTag, UInputAction*> InInputConfig)
{
	TArray<uint32> BindHandles;

	const APawn* ControlPawn = GetPawn<APawn>();
	if (!ControlPawn)
	{
		return;
	}

	UAscendInputComponent* AscendIC = ControlPawn->FindComponentByClass<UAscendInputComponent>();
	check(AscendIC);
	AscendIC->BindAbilityActions(InInputConfig, this,
		&ThisClass::Input_AbilityInputTagPressed,
		&ThisClass::Input_AbilityInputTagReleased,
		BindHandles);
}

void AAscendPlayerController::PostProcessInput(const float DeltaTime, const bool bGamePaused)
{
	if (!bGamePaused && IsLocalController())
	{
		ProcessGamepadInput(DeltaTime);
	}
	// Let the ASC consume buffered input after the Enhanced Input stack has finished.
	if (UAscendAbilitySystemComponent* ASC = GetASC())
	{
		ASC->ProcessAbilityInput(DeltaTime, bGamePaused);
	}
	Super::PostProcessInput(DeltaTime, bGamePaused);
}

void AAscendPlayerController::Input_AbilityInputTagPressed(FGameplayTag InputTag)
{
	if (UAscendAbilitySystemComponent* ASC = GetASC())
	{
		ASC->AbilityInputTagPressed(InputTag);
	}
}

void AAscendPlayerController::Input_AbilityInputTagReleased(FGameplayTag InputTag)
{
	if (UAscendAbilitySystemComponent* ASC = GetASC())
	{
		ASC->AbilityInputTagReleased(InputTag);
	}
}

void AAscendPlayerController::PrepareAttackFacing(bool bContinueCombo)
{
	APawn* Avatar = GetPawn();
	if (!Avatar) { return; }
	const auto* Combat = Avatar->FindComponentByClass<UAscendMeleeCombatComponent>();
	const auto* CombatCharacter = Cast<AAscendCharacterBase>(Avatar);
	if (!bContinueCombo && ((Combat && Combat->IsAttacking()) || (CombatCharacter && CombatCharacter->IsRangedAttacking()))) { return; }
	UpdateMouseFacing(bContinueCombo);
	if (bUsingGamepad)
	{
		RefreshLockTarget();
		if (LockedTarget.IsValid())
		{
			const FVector Direction = (LockedTarget->GetActorLocation() - Avatar->GetActorLocation()).GetSafeNormal2D();
			if (!Direction.IsNearlyZero()) { Avatar->SetActorRotation(Direction.Rotation()); }
		}
	}
	// Melee magnetism: a fresh swing snaps the character to a standoff in front of the locked enemy
	// when it is inside the profile's range. A locked target wins over the cone, so a gap closer
	// still works when the target is behind; without a lock the nearest enemy in the cone is used.
	// The dash itself is applied by ApplyPendingMagnetDash() once the attack has started, because
	// starting an attack stops movement and re-arms montage root motion.
	if (Combat && Combat->Profile && Combat->Profile->MeleeMagnetRange > 0.f)
	{
		const float MagnetRange = Combat->Profile->MeleeMagnetRange;
		AAscendEnemyCharacter* MagnetTarget = LockedTarget.Get();
		if (!IsMagnetCandidate(MagnetTarget, MagnetRange)) { MagnetTarget = FindMagnetTarget(MagnetRange, Combat->Profile->MeleeMagnetHalfAngle); }
		if (MagnetTarget)
		{
			// Turn toward the target right away so the swing reads as aimed at it; the dash itself
			// is queued for the attack start.
			const FVector Direction = (MagnetTarget->GetActorLocation() - Avatar->GetActorLocation()).GetSafeNormal2D();
			if (!Direction.IsNearlyZero()) { Avatar->SetActorRotation(Direction.Rotation()); }
			if (!bContinueCombo)
			{
				PendingMagnetTarget = MagnetTarget;
				PendingMagnetRange = MagnetRange;
				PendingMagnetStopDistance = Combat->Profile->MeleeMagnetStopDistance;
				PendingMagnetDashDuration = Combat->Profile->MeleeMagnetDashDuration;
			}
		}
	}
}

void AAscendPlayerController::ApplyPendingMagnetDash()
{
	AAscendEnemyCharacter* Target = PendingMagnetTarget.Get();
	PendingMagnetTarget.Reset();
	if (!Target || !IsMagnetCandidate(Target, PendingMagnetRange)) { return; }
	DashInFrontOfTarget(GetPawn(), Target, PendingMagnetStopDistance, PendingMagnetDashDuration);
}

void AAscendPlayerController::FireLightAttack()
{
	if (const auto* Avatar = Cast<AAscendCharacterBase>(GetPawn()); Avatar && Avatar->IsRangedAttacking())
	{
		if (!Avatar->IsRangedHeavyAttacking())
		{
			bQueuedRangedLight = true;
			QueuedRangedInputTime = GetWorld()->GetTimeSeconds();
			ExecuteQueuedRangedAttack();
		}
		return;
	}
	// A fresh input consumes any already scheduled follow-up instead of doubling it.
	GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
	bQueuedRangedLight = false;
	PrepareAttackFacing();
	if (APawn* Avatar = GetPawn())
		if (auto* Melee = Avatar->FindComponentByClass<UAscendMeleeCombatComponent>(); Melee && Melee->Profile && UAscendMeleeProfile::IsMeleeStyle(Melee->Profile->CombatStyle))
		{
			// Start the attack first: locking attack movement re-arms montage root motion, and the
			// dash has to stand that down afterwards to move the character on its own.
			if (Melee->RequestAttack(false)) { ApplyPendingMagnetDash(); }
			return;
		}
	if (const auto* Combat = GetPawn() ? GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr; Combat && Combat->Profile)
	{
		if (auto* RangedCharacter = Cast<AAscendCharacterBase>(GetPawn())) { RangedCharacter->PlayRangedAttackAnimation(); }
		return;
	}
	FireRangedProjectile(LightAttackDamage, LightProjectileSpeed, LightProjectileRadius);
}

void AAscendPlayerController::HandleRangedAttackFinished(bool bInterrupted)
{
	if (bInterrupted)
	{
		bQueuedRangedLight = false;
		GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
		return;
	}
	if (bQueuedRangedLight)
	{
		QueuedRangedAttackTimer = GetWorldTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &AAscendPlayerController::ExecuteQueuedRangedAttack));
	}
}

void AAscendPlayerController::ExecuteQueuedRangedAttack()
{
	if (!bQueuedRangedLight) { return; }
	auto* Avatar = Cast<AAscendCharacterBase>(GetPawn());
	const auto* Profile = Avatar && Avatar->MeleeCombat ? Avatar->MeleeCombat->Profile.Get() : nullptr;
	if (!Avatar || Avatar->IsDead() || !Profile || GetWorld()->GetTimeSeconds() - QueuedRangedInputTime > Profile->RangedInputBufferDuration)
	{
		bQueuedRangedLight = false;
		return;
	}
	if (Avatar->IsRangedAttacking())
	{
		if (!Avatar->CanAdvanceRangedCombo()) { return; }
		PrepareAttackFacing(true);
		if (Avatar->PlayRangedAttackAnimation(false, 0.f, true))
		{
			bQueuedRangedLight = false;
			GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
		}
		return;
	}
	FireLightAttack();
}

void AAscendPlayerController::FireHeavyAttack(float ChargeAlpha)
{
	if (const auto* Avatar = Cast<AAscendCharacterBase>(GetPawn()); Avatar && Avatar->IsRangedAttacking()) { return; }
	GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
	bQueuedRangedLight = false;
	PrepareAttackFacing();
	if (APawn* Avatar = GetPawn())
		if (auto* Melee = Avatar->FindComponentByClass<UAscendMeleeCombatComponent>(); Melee && Melee->Profile && UAscendMeleeProfile::IsMeleeStyle(Melee->Profile->CombatStyle))
		{
			if (Melee->RequestAttack(true)) { ApplyPendingMagnetDash(); }
			return;
		}
	const float ClampedChargeAlpha = FMath::Clamp(ChargeAlpha, 0.0f, 1.0f);
	if (const auto* Combat = GetPawn() ? GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr; Combat && Combat->Profile)
	{
		if (auto* RangedCharacter = Cast<AAscendCharacterBase>(GetPawn())) { RangedCharacter->PlayRangedAttackAnimation(true, ClampedChargeAlpha); }
		return;
	}
	const float Damage = HeavyAttackDamage * FMath::Lerp(1.0f, 2.0f, ClampedChargeAlpha);
	const float Radius = HeavyProjectileRadius * FMath::Lerp(1.0f, 1.5f, ClampedChargeAlpha);
	FireRangedProjectile(Damage, HeavyProjectileSpeed, Radius);
}

void AAscendPlayerController::FireRangedProjectile(float InDamage, float InSpeed, float InRadius)
{
	APawn* const ControlledPawn = GetPawn();
	UWorld* const World = GetWorld();
	if (!ControlledPawn || !World)
	{
		return;
	}

	const FVector Origin = ControlledPawn->GetActorLocation() + FVector(0.0f, 0.0f, 55.0f);
	// Top-down attacks travel horizontally along the character's current facing.
	FVector Direction = FRotator(0.0f, ControlledPawn->GetActorRotation().Yaw, 0.0f).Vector();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = ControlledPawn;
	SpawnParams.Instigator = ControlledPawn;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AAscendRangedProjectile* Projectile = World->SpawnActor<AAscendRangedProjectile>(
		AAscendRangedProjectile::StaticClass(),
		Origin,
		Direction.Rotation(),
		SpawnParams);
	if (Projectile)
	{
		UE_LOG(LogTemp, Display, TEXT("[AscendCombat] Spawned projectile: damage=%.1f speed=%.0f radius=%.1f"), InDamage, InSpeed, InRadius);
		Projectile->InitializeProjectile(Direction, InDamage, InSpeed, InRadius);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[AscendCombat] Failed to spawn projectile."));
	}
}

UAscendAbilitySystemComponent* AAscendPlayerController::GetASC() const
{
	if (const IAbilitySystemInterface* IAS = Cast<IAbilitySystemInterface>(GetPawn()))
	{
		return Cast<UAscendAbilitySystemComponent>(IAS->GetAbilitySystemComponent());
	}
	return nullptr;
}
