#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendMeleeWindow.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "KismetProceduralMeshLibrary.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Player/AscendPlayerController.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarMeleeDebug(TEXT("ascend.Melee.Debug"), 0, TEXT("Draw authoritative melee swept boxes and hits."));
/** One switch for combat tuning: hit box, attack reach, magnet range and the magnet target. */
static TAutoConsoleVariable<int32> CVarCombatDebug(TEXT("ascend.Combat.Debug"), 0, TEXT("Draw the melee hit box, attack reach, magnet range and cone for locally controlled characters."));
static TAutoConsoleVariable<int32> CVarMeleeComboDebug(TEXT("ascend.Melee.ComboDebug"), 0, TEXT("Log melee combo buffering, window and transition decisions for feel tuning."));

static bool ShouldLogMeleeCombo() { return CVarMeleeComboDebug.GetValueOnGameThread() != 0; }

UAscendMeleeCombatComponent::UAscendMeleeCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetIsReplicatedByDefault(true);
}

void UAscendMeleeCombatComponent::BeginPlay()
{
	Super::BeginPlay();
	Character = Cast<AAscendCharacterBase>(GetOwner());
	if (Character.IsValid() && Profile)
	{
		USkeletalMeshComponent* Mesh = Character->GetMesh();
		if (Profile->LocomotionAnimClass && Mesh->GetAnimClass() != Profile->LocomotionAnimClass)
		{
			Mesh->SetAnimInstanceClass(Profile->LocomotionAnimClass);
		}
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Mesh->bEnableUpdateRateOptimizations = false;
		AddTickPrerequisiteComponent(Mesh);
		CreateWeapon();
	}
}

void UAscendMeleeCombatComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	CancelAttack();
	if (Character.IsValid() && Character->HasAuthority())
		if (UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent()) { ASC->ClearAbility(AbilityHandle); }
	Super::EndPlay(Reason);
}

bool UAscendMeleeCombatComponent::RequestAttack(bool bHeavy)
{
	if (const auto* Enemy = Cast<AAscendEnemyCharacter>(GetOwner()); Enemy && Enemy->IsHitReacting()) { return false; }
	if (!Character.IsValid() || Character->IsDead() || !Profile || !UAscendMeleeProfile::IsMeleeStyle(Profile->CombatStyle)) { return false; }
	if (!GetOwner()->HasAuthority()) { ServerRequestAttack(bHeavy); return true; }
	if (IsAttacking())
	{
		// Accept early presses and refresh one pending input; consume it after the
		// strike, rather than waiting through the montage's entire recovery. A chain only
		// buffers presses of its own kind, so light and heavy strings stay separate.
		if (bHeavy == bHeavyRequested)
		{
			bQueuedFollowUp = true;
			// A press made before this stage's window is held until that window opens,
			// so a long wind-up (slow attack speed, dilated swing) cannot drop it.
			const double WindowOpen = GetComboWindowOpenTime();
			QueuedFollowUpExpiresAt = FMath::Max(GetWorld()->GetTimeSeconds(), WindowOpen) + Profile->MeleeInputBufferDuration;
			if (ShouldLogMeleeCombo())
			{
				UE_LOG(LogTemp, Display, TEXT("[AscendMelee.Combo] %s buffered %s at %.3f (window opens %.3f, expires %.3f)."),
					*GetOwner()->GetName(), bHeavy ? TEXT("heavy") : TEXT("light"), GetWorld()->GetTimeSeconds(), WindowOpen, QueuedFollowUpExpiresAt);
			}
			return true;
		}
		// Silence here reads as "my attack stopped working", so say which chain ate the press.
		if (ShouldLogMeleeCombo())
		{
			UE_LOG(LogTemp, Display, TEXT("[AscendMelee.Combo] %s refused a %s press: the running %s chain only buffers its own kind."),
				*GetOwner()->GetName(), bHeavy ? TEXT("heavy") : TEXT("light"), bHeavyRequested ? TEXT("heavy") : TEXT("light"));
		}
		return false;
	}
	UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent();
	if (!ASC || !ASC->AbilityActorInfo.IsValid() || !ASC->AbilityActorInfo->AvatarActor.IsValid()) { return false; }
	if (!ASC->FindAbilitySpecFromHandle(AbilityHandle))
	{
		AbilityHandle = ASC->GiveAbility(FGameplayAbilitySpec(UAscendMeleeAbility::StaticClass(), 1, INDEX_NONE, this));
	}
	bHeavyRequested = bHeavy;
	GetWorld()->GetTimerManager().ClearTimer(QueuedAttackTimer);
	const bool bActivated = ASC->TryActivateAbility(AbilityHandle);
	if (!bActivated && ShouldLogMeleeCombo())
	{
		UE_LOG(LogTemp, Display, TEXT("[AscendMelee.Combo] %s could not activate the melee ability for a %s press (movement mode, tags or a running ability)."),
			*GetOwner()->GetName(), bHeavy ? TEXT("heavy") : TEXT("light"));
	}
	return bActivated;
}

void UAscendMeleeCombatComponent::ServerRequestAttack_Implementation(bool bHeavy) { RequestAttack(bHeavy); }

bool UAscendMeleeCombatComponent::StartAttack(UAscendMeleeAbility* Ability, FAscendMeleeAttack& OutAttack)
{
	if (const auto* Enemy = Cast<AAscendEnemyCharacter>(GetOwner()); Enemy && Enemy->IsHitReacting()) { return false; }
	if (!Character.IsValid() || Character->IsDead() || !Profile || IsAttacking()) { return false; }
	const int32 StageCount = GetComboStageCount(bHeavyRequested);
	if (StageCount <= 0)
	{
		if (ShouldLogMeleeCombo()) { UE_LOG(LogTemp, Display, TEXT("[AscendMelee.Combo] %s has no authored %s stages."), *GetOwner()->GetName(), bHeavyRequested ? TEXT("heavy") : TEXT("light")); }
		return false;
	}
	// A reset timeout or a switch between the light and heavy chains restarts the string.
	if (GetWorld()->GetTimeSeconds() - LastAttackEnd > Profile->MeleeComboResetDelay || bHeavyRequested != bLastAttackWasHeavy) { ComboIndex = 0; }
	const int32 Stage = ComboIndex % StageCount;
	CurrentAttack = GetComboStage(bHeavyRequested, Stage);
	// The final stage of the running chain is its finisher: it owns a stronger,
	// confirmed-hit-only impulse.
	bCurrentAttackIsFinisher = Stage == StageCount - 1;
	bLastAttackWasHeavy = bHeavyRequested;
	ComboIndex = (ComboIndex + 1) % StageCount;
	if (!CurrentAttack.Montage || !Character->GetMesh()->GetAnimInstance() ||
		CurrentAttack.Montage->GetSkeleton() != Character->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton())
	{
		if (ShouldLogMeleeCombo()) { UE_LOG(LogTemp, Display, TEXT("[AscendMelee.Combo] %s refused a stage whose montage is missing or on another skeleton."), *GetOwner()->GetName()); }
		return false;
	}
	ActiveAbility = Ability;
	bQueuedFollowUp = false;
	bFinisherFeedbackPlayed = false;
	OutAttack = CurrentAttack;
	LockAttackMovement();
	UE_LOG(LogTemp, Display, TEXT("[AscendMelee] %s started %s."),
		*GetOwner()->GetName(), *CurrentAttack.Montage->GetName());
	return true;
}

void UAscendMeleeCombatComponent::FinishAttack(UAscendMeleeAbility* Ability, bool bCancelled)
{
	if (ActiveAbility.Get() != Ability) { return; }
	WindowToken.Reset();
	ActiveAbility.Reset();
	UnlockAttackMovement();
	LastAttackEnd = GetWorld()->GetTimeSeconds();
	if (bCancelled)
	{
		ComboIndex = 0;
		bQueuedFollowUp = false;
		TrailSamples.Reset();
		if (Trail) { Trail->ClearAllMeshSections(); }
	}
	if (bQueuedFollowUp && GetWorld()->GetTimeSeconds() <= QueuedFollowUpExpiresAt && Character.IsValid() && !Character->IsDead())
	{
		bQueuedFollowUp = false;
		// Continue the chain that just finished: light presses replay light stages, heavy
		// presses replay heavy stages.
		const bool bHeavyChain = bHeavyRequested;
		QueuedAttackTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, bHeavyChain]() { RequestAttack(bHeavyChain); }));
	}
	bQueuedFollowUp = false;
}

void UAscendMeleeCombatComponent::HandleAttackInterrupted()
{
	// An external montage (death, skill, another swing) replaced ours. The ability
	// task reports that as an interrupt rather than a cancel, so drop the buffered
	// press and the combo progress here before it ends the ability.
	GetWorld()->GetTimerManager().ClearTimer(QueuedAttackTimer);
	ComboIndex = 0;
	bQueuedFollowUp = false;
	WindowToken.Reset();
	TrailSamples.Reset();
	if (Trail) { Trail->ClearAllMeshSections(); }
	if (ShouldLogMeleeCombo()) { UE_LOG(LogTemp, Display, TEXT("[AscendMelee.Combo] %s interruption cleared buffer, combo and damage window."), *GetOwner()->GetName()); }
}

float UAscendMeleeCombatComponent::GetComboTransitionTime() const
{
	if (!CurrentAttack.Montage) { return MAX_flt; }
	const float MontageLength = CurrentAttack.Montage->GetPlayLength();
	float LastHitEnd = -1.f;
	for (const FAnimNotifyEvent& Notify : CurrentAttack.Montage->Notifies)
	{
		if (Cast<UAscendMeleeWindow>(Notify.NotifyStateClass))
		{
			LastHitEnd = FMath::Max(LastHitEnd, Notify.GetTime() + Notify.GetDuration());
		}
	}
	// An explicit early time never skips a future damage window, and a window beyond
	// the montage length would never open, so both ends are clamped.
	return CurrentAttack.ComboTransitionTime >= 0.f
		? FMath::Clamp(FMath::Max(CurrentAttack.ComboTransitionTime, LastHitEnd), 0.f, MontageLength)
		: (LastHitEnd >= 0.f ? FMath::Min(LastHitEnd, MontageLength) : MontageLength);
}

double UAscendMeleeCombatComponent::GetComboWindowOpenTime() const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!Character.IsValid() || !CurrentAttack.Montage) { return Now; }
	const UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !Anim->Montage_IsPlaying(CurrentAttack.Montage)) { return Now; }
	const float Remaining = GetComboTransitionTime() - Anim->Montage_GetPosition(CurrentAttack.Montage);
	if (Remaining <= 0.f) { return Now; }
	// Montage position advances at the montage's own rate, so the real-time wait has
	// to divide by it: attack speed and time-dilation notifies both change it.
	const float Rate = FMath::Max(Anim->Montage_GetPlayRate(CurrentAttack.Montage), 0.01f);
	return Now + Remaining / Rate;
}

int32 UAscendMeleeCombatComponent::GetComboStageCount(bool bHeavy) const
{
	if (!Profile) { return 0; }
	// A profile without authored heavy stages keeps the legacy single heavy attack, which
	// then behaves as a one-stage chain.
	return bHeavy ? (Profile->HeavyAttacks.IsEmpty() ? 1 : Profile->HeavyAttacks.Num()) : Profile->LightAttacks.Num();
}

const FAscendMeleeAttack& UAscendMeleeCombatComponent::GetComboStage(bool bHeavy, int32 Stage) const
{
	if (bHeavy && Profile->HeavyAttacks.IsEmpty()) { return Profile->HeavyAttack; }
	const TArray<FAscendMeleeAttack>& Stages = bHeavy ? Profile->HeavyAttacks : Profile->LightAttacks;
	// Callers gate on GetComboStageCount, but never index an unauthored chain.
	static const FAscendMeleeAttack UnauthorizedStage;
	if (Stages.IsEmpty()) { return UnauthorizedStage; }
	return Stages[FMath::Clamp(Stage, 0, Stages.Num() - 1)];
}

void UAscendMeleeCombatComponent::TryAdvanceCombo()
{
	if (!bQueuedFollowUp || !IsAttacking() || !GetOwner()->HasAuthority()) { return; }
	const int32 StageCount = GetComboStageCount(bHeavyRequested);
	UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance();
	if (!Anim || !CurrentAttack.Montage || IsDamageWindowOpen() || StageCount <= 0 ||
		!Anim->Montage_IsPlaying(CurrentAttack.Montage)) { return; }
	const float TransitionTime = GetComboTransitionTime();
	if (Anim->Montage_GetPosition(CurrentAttack.Montage) + KINDA_SMALL_NUMBER < TransitionTime)
	{
		// Front-loaded press: hold it until this stage's window opens. Re-arm the
		// deadline every tick so a swing that slows down after the press (attack
		// speed, time dilation) still delivers its window before the input expires.
		QueuedFollowUpExpiresAt = FMath::Max(QueuedFollowUpExpiresAt, GetComboWindowOpenTime() + Profile->MeleeInputBufferDuration);
		return;
	}
	if (GetWorld()->GetTimeSeconds() > QueuedFollowUpExpiresAt)
	{
		if (ShouldLogMeleeCombo()) { UE_LOG(LogTemp, Display, TEXT("[AscendMelee.Combo] %s dropped an expired buffered input at %.3f."), *GetOwner()->GetName(), GetWorld()->GetTimeSeconds()); }
		bQueuedFollowUp = false;
		return;
	}
	const FAscendMeleeAttack NextAttack = GetComboStage(bHeavyRequested, ComboIndex % StageCount);
	if (!NextAttack.Montage || NextAttack.Montage->GetSkeleton() != CurrentAttack.Montage->GetSkeleton())
	{
		bQueuedFollowUp = false;
		return;
	}
	bQueuedFollowUp = false;
	if (auto* Controller = Cast<AAscendPlayerController>(Character->GetController())) { Controller->PrepareAttackFacing(true); }
	const int32 NextStage = (ComboIndex + 1) % StageCount;
	if (ShouldLogMeleeCombo())
	{
		UE_LOG(LogTemp, Display, TEXT("[AscendMelee.Combo] %s advanced %s stage %d -> %d at %.3f (window %.3f) and kept the ability and movement lock."),
			*GetOwner()->GetName(), bHeavyRequested ? TEXT("heavy") : TEXT("light"), ComboIndex, NextStage,
			Anim->Montage_GetPosition(CurrentAttack.Montage), TransitionTime);
	}
	CurrentAttack = NextAttack;
	bCurrentAttackIsFinisher = ComboIndex % StageCount == StageCount - 1;
	bFinisherFeedbackPlayed = false;
	ComboIndex = NextStage;
	HitActors.Reset();
	TrailSamples.Reset();
	if (Trail) { Trail->ClearAllMeshSections(); }
	ActiveAbility->ContinueAttack(NextAttack);
}

void UAscendMeleeCombatComponent::CancelAttack()
{
	GetWorld()->GetTimerManager().ClearTimer(QueuedAttackTimer);
	bQueuedFollowUp = false;
	if (ActiveAbility.IsValid())
	{
		if (UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent()) { ASC->CancelAbilityHandle(AbilityHandle); }
	}
	WindowToken.Reset();
	ActiveAbility.Reset();
	UnlockAttackMovement();
	TrailSamples.Reset();
	if (Trail) { Trail->ClearAllMeshSections(); }
}

void UAscendMeleeCombatComponent::LockAttackMovement()
{
	if (bAttackMovementLocked || !Character.IsValid()) { return; }
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	MovementModeBeforeAttack = Movement->MovementMode;
	CustomMovementModeBeforeAttack = Movement->CustomMovementMode;
	bAttackMovementLocked = true;
	if (AController* Controller = Character->GetController()) { Controller->StopMovement(); }
	Character->ConsumeMovementInputVector();
	Movement->StopMovementImmediately();
	Movement->ClearAccumulatedForces();
	// Keep floor/gravity/collision simulation running. The movement component
	// blocks input and path velocity while allowing authored montage root motion.
	if (UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance())
	{
		Anim->SetRootMotionMode(ERootMotionMode::RootMotionFromMontagesOnly);
	}
}

void UAscendMeleeCombatComponent::UnlockAttackMovement()
{
	if (!bAttackMovementLocked) { return; }
	bAttackMovementLocked = false;
	if (!Character.IsValid()) { return; }
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	Character->ConsumeMovementInputVector();
	Movement->StopMovementImmediately();
	Movement->ClearAccumulatedForces();
	if (!Character->IsDead() && Movement->MovementMode == MOVE_None)
	{
		Movement->SetMovementMode(static_cast<EMovementMode>(MovementModeBeforeAttack), CustomMovementModeBeforeAttack);
	}
}

void UAscendMeleeCombatComponent::BeginDamageWindow(const UAnimNotifyState* Token)
{
	if (!Profile || !Character.IsValid() || Character->IsDead() || (!IsAttacking() && GetOwner()->HasAuthority())) { return; }
	WindowToken = Token;
	HitActors.Reset();
	// Every damage window is a new strike, so the finisher impulse can play again.
	bFinisherFeedbackPlayed = false;
	TrailSamples.Reset();
	GetDamageBoxTransforms(PreviousDamageBoxes);
	UE_LOG(LogTemp, Verbose, TEXT("[AscendMelee] %s opened its damage window with %d box(es) at %s."),
		*GetOwner()->GetName(), PreviousDamageBoxes.Num(),
		PreviousDamageBoxes.Num() > 0 ? *PreviousDamageBoxes[0].GetLocation().ToCompactString() : TEXT("none"));
}

void UAscendMeleeCombatComponent::EndDamageWindow(const UAnimNotifyState* Token)
{
	if (WindowToken.Get() == Token)
	{
		// Capture the last portion of the swing before closing its damage gate.
		if (Character.IsValid() && !Character->IsDead() && GetOwner()->HasAuthority() && IsAttacking())
		{
			FAscendDamageBoxTransforms Current;
			GetDamageBoxTransforms(Current);
			TraceDamageBoxes(PreviousDamageBoxes, Current);
		}
		WindowToken.Reset();
	}
}

void UAscendMeleeCombatComponent::TraceDamageBoxes(const FAscendDamageBoxTransforms& From, const FAscendDamageBoxTransforms& To)
{
	// Both fists (or blade and fist) hit with the same code path, so a two-handed style needs no
	// special casing anywhere else. A stale layout (bone removed mid-window) just sweeps nothing.
	for (int32 Index = 0; Index < From.Num() && Index < To.Num(); ++Index) { TraceBlade(From[Index], To[Index]); }
}

bool UAscendMeleeCombatComponent::AreHostile(const AActor* Source, const AActor* Target)
{
	const AAscendCharacterBase* Attacker = Cast<AAscendCharacterBase>(Source);
	const AAscendCharacterBase* Victim = Cast<AAscendCharacterBase>(Target);
	return IsValid(Attacker) && IsValid(Victim) && Source != Target && !Attacker->IsDead() && !Victim->IsDead()
		&& !Victim->IsActorBeingDestroyed() && (Attacker->IsA<AAscendEnemyCharacter>() != Victim->IsA<AAscendEnemyCharacter>());
}

void UAscendMeleeCombatComponent::SweepBlade(UWorld* World, const FTransform& From, const FTransform& To,
	const FVector& Extent, AActor* Source, TArray<FHitResult>& OutHits)
{
	if (!World || FVector::DistSquared(From.GetLocation(), To.GetLocation()) > FMath::Square(500.f)) { return; }
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AscendMeleeBlade), false, Source);
	const float Angle = From.GetRotation().AngularDistance(To.GetRotation());
	const float Travel = FVector::Distance(From.GetLocation(), To.GetLocation()) + Angle * Extent.X;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Travel / FMath::Max(Extent.Y, 1.f)), 1, 128);
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const float A = float(Step) / Steps, B = float(Step + 1) / Steps;
		const FQuat Rotation = FQuat::Slerp(From.GetRotation(), To.GetRotation(), (A + B) * 0.5f);
		TArray<FHitResult> Hits;
		// The small padding covers the angular arc between adjacent orientation samples.
		const float Padding = Extent.X * FMath::Sin(Angle / (2.f * Steps));
		World->SweepMultiByObjectType(Hits, FMath::Lerp(From.GetLocation(), To.GetLocation(), A),
			FMath::Lerp(From.GetLocation(), To.GetLocation(), B), Rotation, Objects,
			FCollisionShape::MakeBox(Extent + FVector(0, Padding, Padding)), Params);
		OutHits.Append(Hits);
	}
}

FTransform UAscendMeleeCombatComponent::GetDamageBoxTransformForBone(FName Bone) const
{
	if (!Character.IsValid() || !Profile || Bone.IsNone()) { return FTransform::Identity; }
	USkeletalMeshComponent* Mesh = Character->GetMesh();
	if (!Mesh || !Mesh->DoesSocketExist(Bone)) { return FTransform::Identity; }
	const FTransform Socket = Profile->WeaponOffset * Mesh->GetSocketTransform(Bone);
	const FQuat BladeOrientation = Profile->BladeRotation.Quaternion();
	const FVector Center = Socket.TransformPosition(Profile->BladeBaseOffset + BladeOrientation.RotateVector(FVector(Profile->BladeLength * .5f,0,0)));
	return FTransform(Socket.GetRotation() * BladeOrientation, Center, FVector::OneVector);
}

bool UAscendMeleeCombatComponent::HasOffhandBox() const
{
	return Profile && !Profile->OffhandBone.IsNone() && Character.IsValid() && Character->GetMesh()
		&& Character->GetMesh()->DoesSocketExist(Profile->OffhandBone);
}

void UAscendMeleeCombatComponent::GetDamageBoxTransforms(FAscendDamageBoxTransforms& OutTransforms) const
{
	OutTransforms.Reset();
	if (!Profile) { return; }
	// The lead hand only drives the box when no weapon visual owns it: a sword's own transform is
	// longer and moves with the blade, so it must not be replaced by the hand.
	if (!WeaponVisual) { OutTransforms.Add(GetDamageBoxTransformForBone(Profile->WeaponBone)); }
	else { OutTransforms.Add(GetBladeTransform()); }
	if (HasOffhandBox()) { OutTransforms.Add(GetDamageBoxTransformForBone(Profile->OffhandBone)); }
}

FTransform UAscendMeleeCombatComponent::GetBladeTransform() const
{
	if (!Character.IsValid() || !Profile) { return FTransform::Identity; }
	if (!WeaponVisual) { return GetDamageBoxTransformForBone(Profile->WeaponBone); }
	const FTransform Weapon = WeaponVisual->GetComponentTransform();
	const FQuat BladeOrientation = Profile->BladeRotation.Quaternion();
	const FVector Center = Weapon.TransformPosition(Profile->BladeBaseOffset + BladeOrientation.RotateVector(FVector(Profile->BladeLength * .5f,0,0)));
	return FTransform(Weapon.GetRotation() * BladeOrientation, Center, FVector::OneVector);
}

void UAscendMeleeCombatComponent::TraceBlade(const FTransform& From, const FTransform& To)
{
	if (!GetOwner()->HasAuthority() || !Profile || !Character.IsValid()) { return; }
	const FVector Extent(Profile->BladeLength * 0.5f, Profile->HitHalfWidth, Profile->HitHalfWidth);
	TArray<FHitResult> Hits;
	SweepBlade(GetWorld(), From, To, Extent, GetOwner(), Hits);
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!AreHostile(GetOwner(), Target) || HitActors.Contains(Target)) { continue; }
		FCollisionObjectQueryParams Obstacles;
		Obstacles.AddObjectTypesToQuery(ECC_WorldStatic);
		Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AscendMeleeOcclusion), false, GetOwner());
		Params.AddIgnoredActor(Target);
		FHitResult Wall;
		// Check the blade segment and attacker-to-target path, including closed dynamic doors.
		const FVector Impact = Hit.bStartPenetrating ? Target->GetActorLocation() : FVector(Hit.ImpactPoint);
		const FVector BladeBase = To.TransformPosition(FVector(-Extent.X, 0, 0));
		if (GetWorld()->LineTraceSingleByObjectType(Wall, GetOwner()->GetActorLocation(), Impact, Obstacles, Params) ||
			GetWorld()->LineTraceSingleByObjectType(Wall, BladeBase, Impact, Obstacles, Params)) { continue; }
		UAbilitySystemComponent* SourceASC = Character->GetAbilitySystemComponent();
		UAbilitySystemComponent* TargetASC = CastChecked<AAscendCharacterBase>(Target)->GetAbilitySystemComponent();
		if (!SourceASC || !TargetASC) { continue; }
		FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
		Context.AddInstigator(GetOwner(), GetOwner());
		Context.AddHitResult(Hit);
		FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, Context);
		if (!Spec.IsValid()) { continue; }
		HitActors.Add(Target); // Before applying: death/cancellation callbacks may be re-entrant.
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, FMath::Max(0.f, CurrentAttack.Damage));
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier, FMath::Max(0.f, CurrentAttack.DamageMultiplier));
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
		// Feedback follows a confirmed hit, never a swing: this branch is only reached
		// for a hostile target that took damage through the blade sweep.
		PlayHitLandedFeedback(Impact);
		UE_LOG(LogTemp, Display, TEXT("[AscendMelee] %s hit %s; health=%.1f"), *GetOwner()->GetName(), *Target->GetName(), TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()));
		if (bDrawHitBoxes || CVarMeleeDebug.GetValueOnGameThread() || CVarCombatDebug.GetValueOnGameThread()) { DrawDebugSphere(GetWorld(), Impact, 9.f, 8, FColor::Red, false, 0.3f); }
		if (!IsAttacking() || Character->IsDead()) { break; }
	}
	if (bDrawHitBoxes || CVarMeleeDebug.GetValueOnGameThread() || CVarCombatDebug.GetValueOnGameThread())
	{
		DrawDebugBox(GetWorld(), To.GetLocation(), Extent, To.GetRotation(), FColor::Cyan, false, 0.12f);
		DrawDebugLine(GetWorld(), From.GetLocation(), To.GetLocation(), FColor::Yellow, false, 0.12f);
	}
}

void UAscendMeleeCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	if (!Character.IsValid() || !Profile) { return; }
	if (Character->IsDead()) { if (IsAttacking() || WindowToken.IsValid()) { CancelAttack(); } return; }
	if (WindowToken.IsValid())
	{
		FAscendDamageBoxTransforms Current;
		GetDamageBoxTransforms(Current);
		if (IsAttacking() && GetOwner()->HasAuthority()) { TraceDamageBoxes(PreviousDamageBoxes, Current); }
		if (HitBox) { HitBox->SetWorldTransform(GetBladeTransform()); }
		PreviousDamageBoxes = MoveTemp(Current);
	}
	UpdateTrail(DeltaTime);
	// Mesh has completed its notifies and final blade sweep before replacement.
	TryAdvanceCombo();
	DrawCombatDebug();
}

void UAscendMeleeCombatComponent::DrawCombatDebug()
{
	if (CVarCombatDebug.GetValueOnGameThread() == 0 || !Character.IsValid() || !Profile || !GetWorld()) { return; }
	if (!UAscendMeleeProfile::IsMeleeStyle(Profile->CombatStyle) || !Character->IsLocallyControlled()) { return; }
	FAscendDamageBoxTransforms Boxes;
	GetDamageBoxTransforms(Boxes);
	// A once-a-second heartbeat so it is obvious whether the mode is actually live in PIE.
	if (GFrameCounter != DebugHeartbeatFrame && GetWorld()->GetTimeSeconds() - DebugHeartbeatTime > 1.0)
	{
		DebugHeartbeatFrame = GFrameCounter;
		DebugHeartbeatTime = GetWorld()->GetTimeSeconds();
		UE_LOG(LogTemp, Display, TEXT("[AscendCombatDebug] %s has %d box(es), lead at %s (blade %.0f x %.0f, magnet %.0f, window %s)"),
			*GetNameSafe(GetOwner()), Boxes.Num(),
			Boxes.Num() > 0 ? *Boxes[0].GetLocation().ToCompactString() : TEXT("none"),
			Profile->BladeLength, Profile->HitHalfWidth, Profile->MeleeMagnetRange,
			WindowToken.IsValid() ? TEXT("open") : TEXT("closed"));
	}
	const FVector Extent(Profile->BladeLength * .5f, Profile->HitHalfWidth, Profile->HitHalfWidth);
	// Every damage volume, coloured by whether it is live right now.
	const FColor BoxColor = WindowToken.IsValid() ? FColor::Red : FColor::Cyan;
	for (const FTransform& Box : Boxes)
	{
		DrawDebugBox(GetWorld(), Box.GetLocation(), Extent, Box.GetRotation(), BoxColor, false, 0.f, 0, 1.5f);
	}
	const FVector Feet = GetOwner()->GetActorLocation();
	// Reach from the body: how far in front of the capsule the box actually swings.
	DrawDebugCircle(GetWorld(), Feet + FVector(0, 0, 4), Profile->BladeLength, 48, FColor::Cyan, false, 0.f, 0, 1.f,
		FVector(1, 0, 0), FVector(0, 1, 0), false);
	if (Profile->MeleeMagnetRange <= 0.f) { return; }
	const FVector Origin = Feet + FVector(0, 0, 6);
	DrawDebugCircle(GetWorld(), Origin, Profile->MeleeMagnetRange, 64, FColor::Green, false, 0.f, 0, 1.5f,
		FVector(1, 0, 0), FVector(0, 1, 0), false);
	const FVector Forward = GetOwner()->GetActorForwardVector().GetSafeNormal2D();
	for (const float Sign : {-1.f, 1.f})
	{
		DrawDebugLine(GetWorld(), Origin,
			Origin + Forward.RotateAngleAxis(Sign * Profile->MeleeMagnetHalfAngle, FVector::UpVector) * Profile->MeleeMagnetRange,
			FColor::Green, false, 0.f, 0, 1.5f);
	}
	// Which enemy the next swing would reach for, and where the dash would stop.
	AAscendEnemyCharacter* Nearest = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AAscendEnemyCharacter> It(GetWorld()); It; ++It)
	{
		AAscendEnemyCharacter* Enemy = *It;
		if (!IsValid(Enemy) || Enemy->IsDead() || Enemy->IsActorBeingDestroyed()) { continue; }
		const float Distance = FVector::Dist2D(Origin, Enemy->GetActorLocation());
		const float Alignment = FVector::DotProduct((Enemy->GetActorLocation() - Origin).GetSafeNormal2D(), Forward);
		if (Distance > Profile->MeleeMagnetRange || Distance >= BestDistance ||
			Alignment < FMath::Cos(FMath::DegreesToRadians(Profile->MeleeMagnetHalfAngle))) { continue; }
		Nearest = Enemy;
		BestDistance = Distance;
	}
	if (!Nearest) { return; }
	DrawDebugLine(GetWorld(), Origin, Nearest->GetActorLocation(), FColor::Yellow, false, 0.f, 0, 2.f);
	DrawDebugCircle(GetWorld(), Nearest->GetActorLocation() + FVector(0, 0, 6), Profile->MeleeMagnetStopDistance, 48,
		FColor::Yellow, false, 0.f, 0, 1.5f, FVector(1, 0, 0), FVector(0, 1, 0), false);
}

bool UAscendMeleeCombatComponent::AcceptsDamageNotify(const UAnimSequenceBase* Animation) const
{
	return !GetOwner()->HasAuthority() || (IsAttacking() && CurrentAttack.Montage == Animation);
}

void UAscendMeleeCombatComponent::PlayHitLandedFeedback(const FVector& ImpactPoint)
{
	if (!Character.IsValid() || !Character->CombatFeedback) { return; }
	const FVector Direction = ImpactPoint - GetOwner()->GetActorLocation();
	// Double check for the finisher: this runs only from a confirmed damaging hit on a
	// hostile target, and only once per damage window, so a whiffed or multi-target
	// finisher cannot replay the heavy rumble.
	if (bCurrentAttackIsFinisher && !bFinisherFeedbackPlayed)
	{
		bFinisherFeedbackPlayed = true;
		Character->CombatFeedback->PlayFinisherHitLanded(Direction, CurrentAttack.HitFeedbackScale);
		return;
	}
	Character->CombatFeedback->PlayHitLanded(Direction, CurrentAttack.HitFeedbackScale);
}

void UAscendMeleeCombatComponent::CreateWeapon()
{
	for (int32 Index = 0; Index < Profile->WeaponAttachments.Num(); ++Index)
	{
		const auto& Attachment = Profile->WeaponAttachments[Index];
		if (!Character->GetMesh()->DoesSocketExist(Attachment.Bone)) { continue; }
		USceneComponent* Visual = nullptr;
		if (Attachment.SkeletalMesh)
		{
			auto* Mesh = NewObject<USkeletalMeshComponent>(GetOwner());
			Mesh->SetSkeletalMesh(Attachment.SkeletalMesh);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Visual = Mesh;
		}
		else if (Attachment.StaticMesh)
		{
			auto* Mesh = NewObject<UStaticMeshComponent>(GetOwner());
			Mesh->SetStaticMesh(Attachment.StaticMesh);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Visual = Mesh;
		}
		if (!Visual) { continue; }
		Visual->SetupAttachment(Character->GetMesh(), Attachment.Bone);
		Visual->SetRelativeTransform(Attachment.Offset);
		Visual->SetCanEverAffectNavigation(false);
		GetOwner()->AddInstanceComponent(Visual);
		Visual->RegisterComponent();
		if (Index == 0) { WeaponVisual = Visual; }
	}
	if (Profile->CombatStyle != EAscendCombatProfileStyle::Saber) { return; }
	if (!Character->GetMesh()->DoesSocketExist(Profile->WeaponBone)) { return; }
	if (!WeaponVisual)
	{
	Sword = NewObject<UProceduralMeshComponent>(GetOwner(), TEXT("MeleeSword"));
	Sword->SetupAttachment(Character->GetMesh(), Profile->WeaponBone);
	Sword->SetRelativeTransform(Profile->WeaponOffset);
	Sword->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sword->SetCanEverAffectNavigation(false);
	Sword->RegisterComponent();
	// A steel blade, guard and handle, in centimeters. Authoring an external sword is optional.
	TArray<FVector> V;
	TArray<int32> I;
	auto AddBox = [&](FVector C, FVector E)
	{
		const int32 N = V.Num();
		for (int Z : {-1, 1}) for (int Y : {-1, 1}) for (int X : {-1, 1}) { V.Add(C + E * FVector(X,Y,Z)); }
		const int32 Faces[] = {0,2,3,0,3,1,4,5,7,4,7,6,0,1,5,0,5,4,2,6,7,2,7,3,0,4,6,0,6,2,1,3,7,1,7,5};
		for (int32 Index : Faces) { I.Add(N + Index); }
	};
	AddBox(FVector(2,0,0), FVector(8,1.8f,1.8f));
	AddBox(FVector(10,0,0), FVector(2,12,2));
	const int32 N = V.Num();
	V.Append({FVector(12,-4,0),FVector(12,0,-1.2f),FVector(12,4,0),FVector(12,0,1.2f),FVector(10+Profile->BladeLength,0,0)});
	const int32 BladeFaces[] = {0,1,4,1,2,4,2,3,4,3,0,4,0,3,2,0,2,1};
	for (int32 Index : BladeFaces) { I.Add(N+Index); }
	TArray<FVector2D> UV; UV.Init(FVector2D::ZeroVector, V.Num());
	TArray<FVector> Normals; TArray<FProcMeshTangent> Tangents;
	UKismetProceduralMeshLibrary::CalculateTangentsForMesh(V, I, UV, Normals, Tangents);
	Sword->CreateMeshSection_LinearColor(0, V, I, Normals, UV, TArray<FLinearColor>(), Tangents, false);
	Sword->SetMaterial(0, Profile->SwordMaterial);
	WeaponVisual = Sword;
	}
	Trail = NewObject<UProceduralMeshComponent>(GetOwner(), TEXT("MeleeBladeTrail"));
	Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trail->SetCastShadow(false);
	Trail->SetCanEverAffectNavigation(false);
	Trail->RegisterComponent(); // World-space vertices; do not attach to the moving hand.
	Trail->SetMaterial(0, Profile->TrailMaterial);
	HitBox = NewObject<UBoxComponent>(GetOwner(), TEXT("MeleeBladeHitBox"));
	HitBox->SetBoxExtent(FVector(Profile->BladeLength * 0.5f, Profile->HitHalfWidth, Profile->HitHalfWidth));
	HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Queried explicitly as a continuous sweep, not overlap events.
	HitBox->SetCanEverAffectNavigation(false);
	HitBox->RegisterComponent();
}

void UAscendMeleeCombatComponent::UpdateTrail(float DeltaTime)
{
	if (!Trail) { return; }
	for (FTrailSample& Sample : TrailSamples) { Sample.Age += DeltaTime; }
	TrailSamples.RemoveAll([](const FTrailSample& Sample) { return Sample.Age > 0.14f; });
	if (WindowToken.IsValid())
	{
		const FTransform Pose = GetBladeTransform();
		TrailSamples.Add({Pose.TransformPosition(FVector(-Profile->BladeLength * 0.35f,0,0)), Pose.TransformPosition(FVector(Profile->BladeLength * 0.5f,0,0)), 0.f});
	}
	if (TrailSamples.Num() < 2) { Trail->ClearAllMeshSections(); return; }
	TArray<FVector> V, Normals;
	TArray<FVector2D> UV;
	TArray<int32> I;
	TArray<FLinearColor> Colors;
	for (int32 Index = 0; Index < TrailSamples.Num(); ++Index)
	{
		const FTrailSample& Sample = TrailSamples[Index];
		V.Append({Sample.Base, Sample.Tip});
		UV.Append({FVector2D(0, float(Index)/TrailSamples.Num()), FVector2D(1,float(Index)/TrailSamples.Num())});
		FLinearColor Color = Profile->TrailColor;
		Color.A *= 1.f - Sample.Age / 0.14f;
		Colors.Append({Color, Color});
		Normals.Append({FVector::UpVector, FVector::UpVector});
		if (Index > 0) { const int32 P = Index*2; I.Append({P-2,P-1,P,P-1,P+1,P}); }
	}
	Trail->CreateMeshSection_LinearColor(0, V, I, Normals, UV, Colors, TArray<FProcMeshTangent>(), false);
}
