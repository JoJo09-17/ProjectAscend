#include "AscendPlayerController.h"
#include "World/Expedition/AscendExpedition.h"
#include "Kismet/GameplayStatics.h"
#include "Player/AscendDodgeFacing.h"
#include "Combat/Magic/AscendDroppedScroll.h"
#include "AscendGameplayTags.h"
#include "Combat/AscendPlayer3CComponent.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Elements/AscendElementComponent.h"

#include "AbilitySystemInterface.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/AscendRangedComboRules.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Input/AscendInputComponent.h"
#include "Player/AscendAbilitySlotComponent.h"
#include "InputCoreTypes.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "TimerManager.h"
#include "World/SkyCity/AscendSkyCityPortal.h"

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
	if (InputComponent) { InputComponent->BindKey(EKeys::K, IE_Pressed, this, &ThisClass::ToggleSpellbook).bExecuteWhenPaused = true; }
}

void AAscendPlayerController::OnPossess(APawn* aPawn)
{
	Super::OnPossess(aPawn);
	if (auto* Magic = aPawn ? aPawn->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr) { Magic->ResumePassiveBonuses(); }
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
    CancelBowInput();
	ClearMeleeMagnet();
	if (auto* Magic = GetPawn() ? GetPawn()->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr) { Magic->CloseSpellbook(); Magic->SuspendPassiveBonuses(); }
	bCrystalInteractionHeld = false;
	PortalInteractionHeldKeys.Reset();
	ResetSprintInput();
	if (auto* Combat=GetPawn() ? GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr; Combat && Combat->IsFighterSkillActive()) { Combat->CancelAttack(); }
	if (auto* Avatar = Cast<AAscendCharacterBase>(GetPawn()))
	{
		if (Avatar->Elements) { Avatar->Elements->SetAbsorbing(false); }
		Avatar->OnRangedAttackFinished.RemoveAll(this);
		Avatar->OnRangedComboReady.RemoveAll(this);
	}
	GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
	bQueuedRangedAttack = false;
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
	const auto* Hero = Cast<AAscendCharacterBase>(GetPawn());
	if ((Hero && Hero->IsChargingBowSkill()) || BowRumbleHandle || (bBowGamepad && BowPressedAt >= 0.)) UpdateBowRumble();
	UpdateMouseFacing();
}

void AAscendPlayerController::UpdateMouseFacing(bool bContinueCombo)
{
	APawn* ControlledPawn = GetPawn();
	if (const auto* Hero = Cast<AAscendCharacterBase>(ControlledPawn); Hero && (Hero->IsStaggered() || Hero->IsPlayingBowSkill() || IsArcherInDodgeTravel(Hero))) { return; }
	if (const auto* Avatar = Cast<AAscendCharacterBase>(ControlledPawn); Avatar && Avatar->IsRangedAttacking() && !Avatar->IsDrawingBow() && !bContinueCombo) { return; }
	if (ControlledPawn)
		if (const auto* Melee = ControlledPawn->FindComponentByClass<UAscendMeleeCombatComponent>(); Melee && Melee->IsAttacking() && !bContinueCombo) { return; }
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
		const auto* Hero = Cast<AAscendCharacterBase>(ControlledPawn);
		const FRotator Desired(0.0f, Facing.Rotation().Yaw, 0.0f);
		ControlledPawn->SetActorRotation(Hero && Hero->IsDrawingBow()
			? ArcherTurnStep(*Hero, Desired, GetWorld()->GetDeltaSeconds()) : Desired);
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
		ExecuteQueuedRangedAttack();
	}
	else { ResetSprintInput(); }
	// Let the ASC consume buffered input after the Enhanced Input stack has finished.
	if (UAscendAbilitySystemComponent* ASC = GetASC())
	{
		ASC->ProcessAbilityInput(DeltaTime, bGamePaused);
	}
	Super::PostProcessInput(DeltaTime, bGamePaused);
}

void AAscendPlayerController::Input_AbilityInputTagPressed(FGameplayTag InputTag)
{
	if (InputTag == AscendGameplayTags::InputTag_Ability_Jump)
	{
		if (bCrystalInteractionHeld || IsPaused()) { return; }
		if (IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) &&
			(PortalInteractionHeldKeys.Contains(EKeys::Gamepad_FaceButton_Bottom.GetFName()) || AAscendDroppedScroll::FindFocused(this)) &&
			TryHandleWorldInteractionInput(EKeys::Gamepad_FaceButton_Bottom)) { bUsingGamepad = true; return; }
		if (TryInteractWithElementCrystal()) { bCrystalInteractionHeld = true; return; }
		if (IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom))
		{
			bUsingGamepad = true;
			if (auto* Station = Cast<AAscendExpedition>(UGameplayStatics::GetActorOfClass(this,AAscendExpedition::StaticClass())))
            {
                if (Station->HandleStationConfirm()) { bCrystalInteractionHeld = true; return; }
            }
            if (TryHandleWorldInteractionInput(EKeys::Gamepad_FaceButton_Bottom)) { return; }
		}
	}
	if (const auto* Hero = Cast<AAscendCharacterBase>(GetPawn()); Hero && Hero->IsStaggered()) { return; }
	// E shares the second skill action with LB. Only the physical keyboard key
	// is an interaction; LB must keep its skill semantics even beside a platform.
	if (!bProcessingGamepadAbilityInput && InputTag == AscendGameplayTags::InputTag_Ability_Slot2 && IsInputKeyDown(EKeys::E)
		&& TryHandleWorldInteractionInput(EKeys::E)) { return; }
	if (auto* Magic = GetPawn() ? GetPawn()->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr; Magic && Magic->IsEnabled())
	{
		if (const int32 Slot = UAscendMagicScrollComponent::GetInputSlot(InputTag); Slot > 0) { Magic->RequestCastSlot(Slot); return; }
	}
	if (auto* Combat=GetPawn() ? GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr)
	{
		if (const int32 SkillSlot=Combat->GetMeleeSkillSlotForInputTag(InputTag); SkillSlot>0)
		{
			Combat->RequestMeleeSkill(SkillSlot);
			return;
		}
	}
	if (UAscendAbilitySystemComponent* ASC = GetASC())
	{
		ASC->AbilityInputTagPressed(InputTag);
	}
}

void AAscendPlayerController::Input_AbilityInputTagReleased(FGameplayTag InputTag)
{
	if (InputTag == AscendGameplayTags::InputTag_Ability_Jump &&
		PortalInteractionHeldKeys.Remove(EKeys::Gamepad_FaceButton_Bottom.GetFName()) > 0) { return; }
	if (InputTag == AscendGameplayTags::InputTag_Ability_Slot2 && !IsInputKeyDown(EKeys::E))
	{
		if (PortalInteractionHeldKeys.Remove(EKeys::E.GetFName()) > 0) { return; }
	}
	if (InputTag == AscendGameplayTags::InputTag_Ability_Jump && bCrystalInteractionHeld)
	{
		bCrystalInteractionHeld = false;
		return;
	}
	if (const auto* Magic = GetPawn() ? GetPawn()->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr;
		Magic && Magic->IsEnabled() && UAscendMagicScrollComponent::GetInputSlot(InputTag) > 0) { return; }
	if (const auto* Combat=GetPawn() ? GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
		Combat && Combat->GetMeleeSkillSlotForInputTag(InputTag)>0) { return; }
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

void AAscendPlayerController::ClearCombatInputForStagger()
{
    CancelBowInput();
    ClearMeleeMagnet();
    bQueuedRangedAttack = false;
    GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
    PendingMagnetTarget.Reset();
    ResetSprintInput();
}

void AAscendPlayerController::FireLightAttack()
{
    RequestCombatAttack(false);
}

void AAscendPlayerController::FireHeavyAttack(float ChargeAlpha)
{
    RequestCombatAttack(true, ChargeAlpha);
}

void AAscendPlayerController::RequestCombatAttack(bool bHeavy, float ChargeAlpha)
{
    auto* Avatar = Cast<AAscendCharacterBase>(GetPawn());
    auto* Combat = GetPawn() ? GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
    const auto* Profile = Combat ? Combat->Profile.Get() : nullptr;
    const float Charge = FMath::Clamp(ChargeAlpha, 0.f, 1.f);
    if (Avatar && (Avatar->IsDead() || Avatar->IsStaggered() || Avatar->IsPlayingBowSkill())) { return; }
    if (bHeavy && Profile && Profile->CombatStyle == EAscendCombatProfileStyle::Archer &&
        (Avatar->IsRangedHeavyAttacking() || (BowPressedAt < 0. && Charge <= 0.f))) { return; }
    if (Avatar && Avatar->IsRangedAttacking())
    {
        if (Profile && (bHeavy == Avatar->IsRangedHeavyAttacking() || AscendRangedCombo::AllowsKindChange(*Avatar, *Profile, bHeavy, BowPressedAt >= 0. || Charge > 0.f)))
        {
            bQueuedRangedAttack = true;
            bQueuedRangedHeavy = bHeavy;
            QueuedRangedChargeAlpha = Charge;
            QueuedRangedExpiresAt = GetWorld()->GetTimeSeconds() + Avatar->GetRangedComboWaitSeconds() + Profile->RangedInputBufferDuration;
            ExecuteQueuedRangedAttack();
        }
        return;
    }
    GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
    bQueuedRangedAttack = false;
    PrepareAttackFacing();
    if (Profile && UAscendMeleeProfile::IsMeleeStyle(Profile->CombatStyle))
    {
        // Start first, then apply the fresh-swing magnet after movement/root-motion locking.
        if (Combat->RequestAttack(bHeavy)) { ApplyPendingMagnetDash(); }
        return;
    }
    if (Profile && Avatar) { Avatar->PlayRangedAttackAnimation(bHeavy, Charge); return; }
    FireRangedProjectile(bHeavy ? HeavyAttackDamage * FMath::Lerp(1.f, 2.f, Charge) : LightAttackDamage,
        bHeavy ? HeavyProjectileSpeed : LightProjectileSpeed,
        bHeavy ? HeavyProjectileRadius * FMath::Lerp(1.f, 1.5f, Charge) : LightProjectileRadius);
}

void AAscendPlayerController::HandleRangedAttackFinished(bool bInterrupted)
{
    if (bInterrupted)
    {
        BowPressedAt = -1.;
        bQueuedRangedAttack = false;
        GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
        return;
    }
    if (bQueuedRangedAttack)
    {
        QueuedRangedAttackTimer = GetWorldTimerManager().SetTimerForNextTick(
            FTimerDelegate::CreateUObject(this, &AAscendPlayerController::ExecuteQueuedRangedAttack));
    }
}

void AAscendPlayerController::ExecuteQueuedRangedAttack()
{
    if (!bQueuedRangedAttack) { return; }
    auto* Avatar = Cast<AAscendCharacterBase>(GetPawn());
    const auto* Profile = Avatar && Avatar->MeleeCombat ? Avatar->MeleeCombat->Profile.Get() : nullptr;
    if (!Avatar || Avatar->IsDead() || Avatar->IsStaggered() || !Profile) { bQueuedRangedAttack = false; return; }
    const double Now = GetWorld()->GetTimeSeconds();
    // Preserve an early press through a slow windup, using the live montage rate.
    const float Wait = Avatar->GetRangedComboWaitSeconds();
    if (Wait > 0.f) { QueuedRangedExpiresAt = FMath::Max(QueuedRangedExpiresAt, Now + Wait + Profile->RangedInputBufferDuration); }
    if (Now > QueuedRangedExpiresAt) { bQueuedRangedAttack = false; return; }
    if (Avatar->IsRangedAttacking())
    {
        if (!Avatar->CanAdvanceRangedCombo()) { return; }
        PrepareAttackFacing(true);
        const bool bBeginDraw = bQueuedRangedHeavy && BowPressedAt >= 0.;
        if (Avatar->PlayRangedAttackAnimation(bQueuedRangedHeavy, QueuedRangedChargeAlpha, true, bBeginDraw))
        {
            bQueuedRangedAttack = false;
            GetWorldTimerManager().ClearTimer(QueuedRangedAttackTimer);
        }
        return;
    }
    if (bQueuedRangedHeavy && BowPressedAt >= 0.)
    {
        bQueuedRangedAttack = false;
        PrepareAttackFacing();
        Avatar->PlayRangedAttackAnimation(true, 0.f, false, true);
    }
    else { RequestCombatAttack(bQueuedRangedHeavy, QueuedRangedChargeAlpha); }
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

FVector AAscendPlayerController::GetAbilityAimDirection() const
{
    const APawn* Avatar = GetPawn();
    if (!Avatar) { return FVector::ZeroVector; }
    const auto* Hero = Cast<AAscendCharacterBase>(Avatar);
    const bool bFreeAim = Hero && Hero->IsDrawingBow();
    if (bFreeAim && bUsingGamepad)
    {
        return GamepadMoveValue.SizeSquared() > .04f ? GamepadDirectionToWorld(GamepadMoveValue).GetSafeNormal2D() : Avatar->GetActorForwardVector().GetSafeNormal2D();
    }
    if (const AAscendCharacterBase* Target = GetCameraCombatTarget(); !bFreeAim && IsValid(Target) && !Target->IsDead())
    {
        const FVector Direction = (Target->GetActorLocation() - Avatar->GetActorLocation()).GetSafeNormal2D();
        if (!Direction.IsNearlyZero()) { return Direction; }
    }
    if (!bUsingGamepad && IsLocalController())
    {
        FVector RayOrigin, RayDirection;
        if (DeprojectMousePositionToWorld(RayOrigin, RayDirection) && !FMath::IsNearlyZero(RayDirection.Z))
        {
            const FVector Location = Avatar->GetActorLocation();
            const float Distance = (Location.Z - RayOrigin.Z) / RayDirection.Z;
            if (Distance > 0.f)
            {
                const FVector Direction = (RayOrigin + Distance * RayDirection - Location).GetSafeNormal2D();
                if (!Direction.IsNearlyZero()) { return Direction; }
            }
        }
    }
    return Avatar->GetActorForwardVector().GetSafeNormal2D();
}

void AAscendPlayerController::ToggleSpellbook()
{
	if (auto* Magic = GetPawn() ? GetPawn()->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr) { Magic->ToggleSpellbook(); }
}

void AAscendPlayerController::ResetSprintInput()
{
 if (auto* Controls = GetPawn() ? GetPawn()->FindComponentByClass<UAscendPlayer3CComponent>() : nullptr) { Controls->ResetSprintInput(); }
}

void AAscendPlayerController::FlushPressedKeys()
{
    CancelBowInput();
	bCrystalInteractionHeld = false;
	PortalInteractionHeldKeys.Reset();
 ResetSprintInput();
 GamepadMoveValue = GamepadSwitchValue = FVector2D::ZeroVector;
 Super::FlushPressedKeys();
}

AAscendCharacterBase* AAscendPlayerController::GetCameraCombatTarget() const
{
 const auto* Combat = GetPawn() ? GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
 if (Combat && Combat->GetFighterRushTarget()) { return Combat->GetFighterRushTarget(); }
 return bUsingGamepad ? LockedTarget.Get() : nullptr;
}
