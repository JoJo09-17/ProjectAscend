#include "AscendCharacterBase.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Combat/AscendRangedComboRules.h"

#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/AscendGameplayAbility.h"
#include "AbilitySystem/Attributes/AscendAttributeTypes.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystem/Data/AscendAbilitySet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Character/Player/AscendPlayerState.h"
#include "GameplayEffect.h"
#include "AscendGameplayTags.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "Combat/AscendCharacterWindComponent.h"
#include "Energy/AscendEnergyComponent.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/AscendRangedNotify.h"
#include "Effects/AscendBowChargeFire.h"
#include "Effects/AscendBowChargeWater.h"
#include "Player/AscendPlayerController.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendCharacterMovementComponent.h"

float AAscendCharacterBase::GetCombatAttackSpeed() const
{
	float Speed = 1.f;
	if (const UAbilitySystemComponent* ASC = GetAbilitySystemComponent(); ASC && ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetAttackSpeedAttribute()))
	{
		Speed = FMath::Clamp(ASC->GetNumericAttribute(UAscendAttributeSet::GetAttackSpeedAttribute()), 0.1f, 3.f);
	}
	if (MeleeCombat && MeleeCombat->Profile) { Speed *= FMath::Max(MeleeCombat->Profile->AttackSpeedMultiplier, 0.1f); }
	return Speed;
}

bool AAscendCharacterBase::IsStaggered() const { return CrowdControl && CrowdControl->IsStaggered(); }

void AAscendCharacterBase::InterruptCombatForStagger()
{
    if (auto* Magic = FindComponentByClass<UAscendMagicScrollComponent>()) Magic->CancelFireActions();
	if (WindOutput) { WindOutput->StopAllWind(); }
    if (UAnimMontage* Attack = ActiveRangedMontage.Get())
    {
        // Retire identity before stopping the montage so old release notifies are inert.
        OnRangedAttackEnded(Attack, true);
        if (auto* Anim = GetMesh()->GetAnimInstance()) { Anim->Montage_Stop(.1f, Attack); }
    }
    if (MeleeCombat) { MeleeCombat->CancelAttack(); }
}

bool AAscendCharacterBase::TryInterruptNormalAttack(bool bForDodge)
{
	const bool bCancelBowRecovery = bForDodge && IsPlayerControlled() && bRangedShotReleased &&
		MeleeCombat && MeleeCombat->Profile && ActiveRangedMontage.IsValid() &&
		ActiveRangedMontage.Get() == MeleeCombat->Profile->BowReleaseMontage.Get();
	if (IsDead() || IsStaggered() || (IsRangedHeavyAttacking() && !bDrawingBow && !bCancelBowRecovery) || (MeleeCombat && !MeleeCombat->CanInterruptForDodge())) { return false; }
	if (CombatFeedback) { CombatFeedback->StopLocalHitStop(); }
	if (WindOutput) { WindOutput->StopAllWind(); }
	if (IsRangedAttacking())
	{
		UAnimMontage* Montage = ActiveRangedMontage.Get();
		if (bCancelBowRecovery)
		{
			if (auto* Anim = GetMesh()->GetAnimInstance())
				if (auto* Instance = Anim->GetActiveInstanceForMontage(Montage)) { Instance->PushDisableRootMotion(); }
		}
		// Retire gameplay and notify ownership now, but let the outgoing pose blend into the dodge.
		OnRangedAttackEnded(Montage, true);
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
		{
			const float Blend = MeleeCombat && MeleeCombat->Profile ? MeleeCombat->Profile->Dodge.BlendInTime : 0.f;
			Anim->Montage_Stop(FMath::Max(0.f,Blend), Montage);
		}
		RangedComboIndex = 0;
	}
	if (MeleeCombat) { MeleeCombat->CancelAttack(); }
	return true;
}

bool AAscendCharacterBase::HasRecentBowCombo() const
{
    return IsRangedAttacking() || (MeleeCombat && MeleeCombat->Profile && GetWorld()->GetTimeSeconds()-LastRangedAttackTime <= MeleeCombat->Profile->RangedComboResetDelay);
}

void AAscendCharacterBase::SetBowFrontEffect(bool bDrawing)
{
    static const FName EffectName(TEXT("BowFrontChargeEffect"));
    auto* FX = FindObjectFast<UNiagaraComponent>(this, EffectName);
    if (!bDrawing)
    {
        if (auto* Water = BowChargeWater.Get()) Water->Destroy();
        BowChargeWater.Reset();
        if (FX) FX->DeactivateImmediate();
        return;
    }
    if (!IsLocallyControlled() || GetNetMode() == NM_DedicatedServer) return;
    if (Elements && Elements->GetElement() == EAscendElement::Water)
    {
        if (auto* Water = Elements->GetArcherWaterPreset(); Water && !BowChargeWater.IsValid())
            BowChargeWater = AAscendBowChargeWater::Start(*this,*Water);
        return;
    }
    auto* Bow = MeleeCombat ? MeleeCombat->GetWeaponVisual() : nullptr;
    static const FName Grip(TEXT("Weapon_Bow_R"));
    if (!Bow || !Bow->DoesSocketExist(Grip)) return;
    if (!FX)
    {
        auto* System = LoadObject<UNiagaraSystem>(nullptr,
            TEXT("/Game/ArtAsset/VFX/Niagara/NS_Archer_HeavyAttack.NS_Archer_HeavyAttack"));
        if (!System) return;
        FX = NewObject<UNiagaraComponent>(this, EffectName);
        FX->SetAutoActivate(false);
        FX->SetAsset(System);
        AddInstanceComponent(FX);
        FX->RegisterComponent();
    }
    FX->AttachToComponent(Bow, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Grip);
    // In the bow reference pose the string is behind the grip on local -X.
    FX->SetRelativeLocation(FVector(25., 0., 0.));
    FX->Activate(true);
}

void AAscendCharacterBase::SetSkillBowCharge(bool bActive)
{
    bSkillBowCharge = bActive;
    if (bActive)
    {
        if (auto* Anim = GetMesh()->GetAnimInstance()) BowSkillMontage = Anim->GetCurrentActiveMontage();
        GetCharacterMovement()->StopMovementImmediately();
        ConsumeMovementInputVector();
    }
    SetBowFrontEffect(bActive);
}

bool AAscendCharacterBase::IsPlayingBowSkill() const
{
    const auto* Anim = GetMesh()->GetAnimInstance();
    return BowSkillMontage.IsValid() && Anim && Anim->Montage_IsActive(BowSkillMontage.Get());
}

float AAscendCharacterBase::GetBowSkillReleaseKick() const
{
    return FMath::Clamp(1.f - float(GetWorld()->GetTimeSeconds() - LastBowSkillRelease) / .25f, 0.f, 1.f);
}

void AAscendCharacterBase::PlayBowSkillReleaseFeedback()
{
    LastBowSkillRelease = GetWorld()->GetTimeSeconds();
    auto* PC = Cast<APlayerController>(GetController());
    if (PC && PC->IsLocalController() && CombatFeedback)
        PC->PlayDynamicForceFeedback(FMath::Clamp(.55f * CombatFeedback->RumbleScale, 0.f, 1.f),
            .16f, true, true, true, false, EDynamicForceFeedbackAction::Start);
}

bool AAscendCharacterBase::PlayRangedAttackAnimation(bool bHeavy, float ChargeAlpha, bool bContinueCombo, bool bBeginDraw)
{
	if (IsDead() || IsStaggered()) { return false; }
	if (const auto* Enemy = Cast<AAscendEnemyCharacter>(this); Enemy && Enemy->IsHitReacting()) { return false; }
	if (!MeleeCombat || !MeleeCombat->Profile) { return true; }
	const UAscendMeleeProfile* Profile = MeleeCombat->Profile;
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	const bool bCanChangeKind = AscendRangedCombo::AllowsKindChange(*this, *Profile, bHeavy, bBeginDraw || ChargeAlpha > 0.f);
	const bool bFinishDraw = bDrawingBow && bHeavy && !bBeginDraw;
    if (IsRangedAttacking() && !bFinishDraw && (!bContinueCombo || !CanAdvanceRangedCombo() ||
		(!bCanChangeKind && bHeavy != bRangedHeavyAttack))) { return false; }
	if (!IsRangedAttacking() && (GetWorld()->GetTimeSeconds() - LastRangedAttackTime > Profile->RangedComboResetDelay ||
		(!bCanChangeKind && bHeavy != bLastRangedAttackWasHeavy))) { RangedComboIndex = 0; }
	const int32 StageCount = Profile->GetRangedStageCount(bHeavy);
	int32 SelectedStage = StageCount > 0 ? RangedComboIndex % StageCount : 0;
    const bool bPlayerBow = IsPlayerControlled() && Profile->CombatStyle == EAscendCombatProfileStyle::Archer;
    // The fourth light animation belongs to the charged finisher. Another tap starts a fresh light chain.
    if (bPlayerBow && !bHeavy && SelectedStage == 3) { SelectedStage = 0; }
	const bool bPlayerHeavy = bPlayerBow && bHeavy;
    if (bPlayerHeavy && (!Profile->BowDrawMontage || !Profile->BowReleaseMontage || (!bBeginDraw && ChargeAlpha <= 0.f) ||
        (IsRangedHeavyAttacking() && !bFinishDraw))) { return false; }
    const FAscendRangedComboStage Stage = bPlayerHeavy ? FAscendRangedComboStage{} : Profile->GetRangedStage(bHeavy, SelectedStage);
	UAnimMontage* Montage = Stage.Montage;
    const bool bChargedRelease = bPlayerBow && bHeavy && !bBeginDraw && ChargeAlpha > 0.f && Profile->BowReleaseMontage;
    auto* Magic = bChargedRelease ? FindComponentByClass<UAscendMagicScrollComponent>() : nullptr;
    const bool bInstant = Magic && Magic->HasBlastCharge();
    if (bInstant) ChargeAlpha = 1.f;
    if (bBeginDraw) { Montage = Profile->BowDrawMontage; }
    else if (bChargedRelease) { Montage = Profile->BowReleaseMontage; }
	FAscendRangedAttack Shot = Stage.bOverrideShot ? Stage.Shot :
		(bHeavy ? Profile->RangedHeavyAttack : (IsPlayerControlled() ? Profile->RangedLightAttack : Profile->EnemyRangedAttack));
	if (Stage.ProjectileProfileOverride) { Shot.ProjectileProfile = Stage.ProjectileProfileOverride; }
	Shot.Damage *= FMath::Max(Stage.DamageMultiplier, 0.f);
	if (bHeavy)
	{
		const float Charge = FMath::Clamp(ChargeAlpha, 0.f, 1.f);
		Shot.Damage *= FMath::Lerp(1.f, 2.f, Charge);
		Shot.ProjectileRadius *= FMath::Lerp(1.f, 1.5f, Charge);
	}
	const FVector Direction = GetActorForwardVector().GetSafeNormal2D();
	// An unconfigured legacy profile may shoot directly; a missing authored stage
	// must not create a free projectile while the preceding montage is still active.
	if (!Montage)
	{
		if (StageCount > 0 || IsRangedAttacking()) { return false; }
		SpawnRangedProjectile(Shot, Direction, FAscendBowVolley{}, 0, FGuid{}); return true;
	}
	const float AttackSpeed = GetCombatAttackSpeed() * FMath::Max(Stage.PlayRate, 0.1f);
	if (!Anim || Montage->GetSkeleton() != GetMesh()->GetSkeletalMeshAsset()->GetSkeleton()) { return false; }
	UAnimMontage* Previous = ActiveRangedMontage.Get();
	// Ignore the old instance's end callback while blending directly into the next.
	ActiveRangedMontage.Reset();
	if (Anim->Montage_Play(Montage, AttackSpeed) <= 0.f) { ActiveRangedMontage = Previous; return false; }
	if (WindOutput) { WindOutput->StopAllWind(); }
	ActiveRangedMontage = Montage;
    if (bInstant) Magic->ConsumeBlastCharge();
    if (bBeginDraw || bDrawingBow) SetBowFrontEffect(bBeginDraw);
    bDrawingBow = bBeginDraw;
    if (bPlayerBow)
    {
        if (SelectedStage == 0) { BowComboInputs.Reset(); }
        if (!bBeginDraw) { BowComboInputs.Add(bChargedRelease ? 2 : bHeavy ? 1 : 0); }
    }
	const FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage);
	ActiveRangedMontageInstanceID = Instance ? Instance->GetInstanceID() : INDEX_NONE;
	bRangedHeavyAttack = bHeavy;
	bLastRangedAttackWasHeavy = bHeavy;
	bRangedShotReleased = false;
	bRangedComboWindowOpen = false;
	ExpectedRangedShots.Reset();
	ReleasedRangedShots.Reset();
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
        // The full-charge clock starts with the accepted input. An early animation
        // notify can be skipped during blend-in or animation update throttling.
        if (bBeginDraw && bPlayerBow && IsLocallyControlled())
        {
            if (auto* Fire = Cast<UAscendBowChargeFireNotify>(Event.Notify); Fire && Fire->Preset && Fire->FireMaterial)
                BeginBowChargeFire(Fire, Montage);
        }
		if (const auto* Notify = Cast<UAscendRangedNotify>(Event.Notify); Notify && Notify->Event == EAscendRangedEvent::Release)
		{ ExpectedRangedShots.Add(Notify->ShotIndex); }
	}
	if (ExpectedRangedShots.IsEmpty()) { ExpectedRangedShots.Add(0); }
	PendingRangedAttack = Shot;
    PendingBowVolley = Stage.BezierVolley;
    PendingVolleyGroup = PendingBowVolley.bEnabled ? FGuid::NewGuid() : FGuid{};
	RangedShotDirection = Direction;
	MeleeCombat->LockAttackMovement();
	FOnMontageEnded EndDelegate;
	const int32 InstanceID = ActiveRangedMontageInstanceID;
	EndDelegate.BindWeakLambda(this, [this, InstanceID](UAnimMontage* EndingMontage, bool bInterrupted)
	{
		if (ActiveRangedMontageInstanceID == InstanceID) { OnRangedAttackEnded(EndingMontage, bInterrupted); }
	});
	Anim->Montage_SetEndDelegate(EndDelegate, Montage);
	FOnMontageBlendingOutStarted BlendDelegate;
	BlendDelegate.BindWeakLambda(this, [this, InstanceID](UAnimMontage* EndingMontage, bool bInterrupted)
	{
		// An external skill cancels gameplay at blend-out start, not after its tail.
		// Natural recovery keeps its authored window and lock until completion.
		if (bInterrupted && ActiveRangedMontageInstanceID == InstanceID) { OnRangedAttackEnded(EndingMontage, true); }
	});
	Anim->Montage_SetBlendingOutDelegate(BlendDelegate, Montage);
	LastRangedAttackTime = GetWorld()->GetTimeSeconds() + Montage->GetPlayLength() / AttackSpeed;
	if (!bBeginDraw && StageCount > 0) { RangedComboIndex = bPlayerHeavy ? 0 : (SelectedStage + 1) % StageCount; }
	UE_LOG(LogTemp, Display, TEXT("[AscendRanged] %s played %s."), *GetName(), *Montage->GetName());
	return true;
}

void AAscendCharacterBase::BeginBowChargeFire(UAscendBowChargeFireNotify* Config, UAnimSequenceBase* Montage)
{
    auto* PC = Cast<AAscendPlayerController>(GetController());
    if (Elements && Elements->GetElement() == EAscendElement::Water) return;
    if (!PC || Montage != ActiveRangedMontage.Get() || !MeleeCombat || !MeleeCombat->Profile) return;
    if (auto* Old = BowChargeFire.Get())
    {
        if (!Old->HasReleased()) return;
        Old->Destroy();
    }
    const double PressedAt = PC->GetBowPressedAt() >= 0. ? PC->GetBowPressedAt() : GetWorld()->GetTimeSeconds();
    const double Start = PressedAt + FMath::Max(.1f, MeleeCombat->Profile->BowFullDrawSeconds) - Config->LeadBeforeFull;
    auto* Fire = GetWorld()->SpawnActorDeferred<AAscendBowChargeFire>(AAscendBowChargeFire::StaticClass(),
        GetActorTransform(), this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Fire) return;
    Fire->Configure(Config, Start);
    Fire->FinishSpawning(Fire->GetActorTransform());
    BowChargeFire = Fire;
}

void AAscendCharacterBase::SpawnRangedProjectile(const FAscendRangedAttack& Attack, const FVector& Direction, const FAscendBowVolley& Volley, int32 ShotIndex, FGuid VolleyGroup)
{
	if (!HasAuthority() || IsDead() || !GetWorld()) { return; }
	const FVector Origin = GetActorLocation() + FVector(0,0,55);
    const int32 Count = Volley.bEnabled ? 3 : 1;
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
    const int32 Rank = bRangedHeavyAttack ? FMath::Clamp(AAscendRangedProjectile::EquippedArrowRank(this,TEXT("archer-fan")),0,2) : 0;
    const bool bBurst = bRangedHeavyAttack && AAscendRangedProjectile::EquippedArrowRank(this,TEXT("archer-burst")) > 0;
    if (bRangedHeavyAttack && !FreedomArrow.IsValid() && AAscendRangedProjectile::EquippedArrowRank(this,TEXT("archer-freedom")) > 0)
    {
        FreedomArrow = AAscendRangedProjectile::SpawnGuided(this,Origin,Direction,Attack.Damage*.5f,true,nullptr);
    }
    TArray<AAscendRangedProjectile*,TInlineAllocator<5>> Siblings;
    for (int32 Index=-Rank; Index<=Rank; ++Index)
    {
        const FVector ShotDirection = Direction.RotateAngleAxis(Index*13.f,FVector::UpVector);
        const FTransform SpawnTransform(ShotDirection.Rotation(), Origin);
        auto* Projectile = GetWorld()->SpawnActorDeferred<AAscendRangedProjectile>(AAscendRangedProjectile::StaticClass(),
            SpawnTransform, this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Projectile) continue;
        Projectile->SetProjectileProfile(Attack.ProjectileProfile, Elements ? Elements->GetArrowFlightEffect() : nullptr);
        Projectile->InitializeProjectile(ShotDirection, Attack.Damage / Count, Attack.ProjectileSpeed, Attack.ProjectileRadius, Attack.bPierceEnemies && !bBurst);
        if (Volley.bEnabled)
        {
            const FVector Peak = ShotIndex == 1 ? FVector::UpVector * Volley.CenterLift : Right * ((ShotIndex - 1) * Volley.SideSpread);
            Projectile->ConfigureBezier(VolleyGroup, Origin, Direction, Peak, Volley.ConvergenceDistance, Attack.ProjectileSpeed);
        }
        if (bRangedHeavyAttack && Index == 0) Projectile->CaptureHeavyImpactField();
        Projectile->SetArrowPassives(!bRangedHeavyAttack,bBurst);
        auto* Root = CastChecked<UPrimitiveComponent>(Projectile->GetRootComponent());
        for (auto* Other : Siblings)
        {
            Root->IgnoreActorWhenMoving(Other,true);
            CastChecked<UPrimitiveComponent>(Other->GetRootComponent())->IgnoreActorWhenMoving(Projectile,true);
        }
        Siblings.Add(Projectile);
        Projectile->FinishSpawning(SpawnTransform);
    }
    UE_LOG(LogTemp, Display, TEXT("[AscendRanged] %s released shot; montage=%s shot=%d"), *GetName(), *GetNameSafe(ActiveRangedMontage.Get()), ShotIndex);
}

int32 AAscendCharacterBase::ResolveDodgeClipIndex(const FVector& WorldDirection) const
{
	// Authored order: back, back-left, left, front-left, front, front-right, right, back-right,
	// so forward sits at index 4 and both wrap ends land on back.
	float Angle = 0.f;
	if (!WorldDirection.IsNearlyZero())
	{
		const FVector Local = GetActorTransform().InverseTransformVectorNoScale(WorldDirection.GetSafeNormal2D());
		Angle = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	}
	return FMath::RoundToInt(Angle / 45.f) + 4;
}

bool AAscendCharacterBase::PlayDodgeAnimation(const FVector& WorldDirection)
{
	const UAscendMeleeProfile* CombatProfile = MeleeCombat ? MeleeCombat->Profile.Get() : nullptr;
	if (!CombatProfile || CombatProfile->Dodge.Directional.IsEmpty()) { return false; }
	const TArray<TObjectPtr<UAnimMontage>>& Clips = CombatProfile->Dodge.Directional;
	const int32 Index = ResolveDodgeClipIndex(WorldDirection);
	const int32 Wrapped = ((Index % Clips.Num()) + Clips.Num()) % Clips.Num();
	UAnimMontage* Montage = Clips.IsValidIndex(Index) ? Clips[Index].Get() : Clips[Wrapped].Get();
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Montage || !Anim) { return false; }
	// Displacement comes from the controller's root motion source, so the clip only supplies
	// the pose; a short blend keeps the dodge reading as a dodge instead of a slide.
	FAlphaBlendArgs BlendIn;
	BlendIn.BlendTime = FMath::Max(CombatProfile->Dodge.BlendInTime, 0.f);
	BlendIn.BlendOption = EAlphaBlendOption::HermiteCubic;
	Anim->Montage_PlayWithBlendIn(Montage, BlendIn, FMath::Max(CombatProfile->Dodge.PlayRate, 0.1f));
	return true;
}

float AAscendCharacterBase::GetRangedComboWaitSeconds() const
{
	const UAnimMontage* Montage = ActiveRangedMontage.Get();
	const UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Montage || !Anim || bRangedComboWindowOpen) { return 0.f; }
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		if (const auto* Notify = Cast<UAscendRangedNotify>(Event.Notify); Notify && Notify->Event == EAscendRangedEvent::ComboOpen)
		{
			return FMath::Max(0.f, Event.GetTime() - Anim->Montage_GetPosition(Montage)) /
				FMath::Max(Anim->Montage_GetPlayRate(Montage), 0.01f);
		}
	}
	return 0.f;
}

void AAscendCharacterBase::ReleaseRangedShot(UAnimSequenceBase* Animation, int32 ShotIndex)
{
	if (bDrawingBow || !IsRangedAttacking() || Animation != ActiveRangedMontage.Get() || IsDead() ||
		!ExpectedRangedShots.Contains(ShotIndex) || ReleasedRangedShots.Contains(ShotIndex)) { return; }
	ReleasedRangedShots.Add(ShotIndex);
	bRangedShotReleased = ReleasedRangedShots.Num() == ExpectedRangedShots.Num();
	SpawnRangedProjectile(PendingRangedAttack, RangedShotDirection, PendingBowVolley, ShotIndex, PendingVolleyGroup);
	if (auto* Fire = BowChargeFire.Get(); Fire && !Fire->HasReleased()) Fire->ShotReleased();
	if (CanAdvanceRangedCombo()) { OnRangedComboReady.Broadcast(); }
}

void AAscendCharacterBase::SetRangedComboWindow(UAnimSequenceBase* Animation, bool bOpen)
{
	if (!IsRangedAttacking() || Animation != ActiveRangedMontage.Get() || IsDead()) { return; }
	bRangedComboWindowOpen = bOpen;
	if (CanAdvanceRangedCombo()) { OnRangedComboReady.Broadcast(); }
}

void AAscendCharacterBase::OnRangedAttackEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (!Montage || ActiveRangedMontage.Get() != Montage) { return; }
	ActiveRangedMontage.Reset();
	if (auto* Fire = BowChargeFire.Get(); Fire && !Fire->HasReleased()) Fire->Destroy();
	ActiveRangedMontageInstanceID = INDEX_NONE;
	ExpectedRangedShots.Reset();
	ReleasedRangedShots.Reset();
	if (bDrawingBow) SetBowFrontEffect(false);
	bDrawingBow = false;
    bRangedHeavyAttack = false;
	bRangedShotReleased = false;
	bRangedComboWindowOpen = false;
	LastRangedAttackTime = GetWorld()->GetTimeSeconds();
	if (bInterrupted) { RangedComboIndex = 0; BowComboInputs.Reset(); }
	if (MeleeCombat) { MeleeCombat->UnlockAttackMovement(); }
	OnRangedAttackFinished.Broadcast(bInterrupted);
}

AAscendCharacterBase::AAscendCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UAscendCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = false;
	CrowdControl = CreateDefaultSubobject<UAscendCrowdControlComponent>(TEXT("CrowdControl"));
	MeleeCombat = CreateDefaultSubobject<UAscendMeleeCombatComponent>(TEXT("MeleeCombat"));
	WindOutput = CreateDefaultSubobject<UAscendCharacterWindComponent>(TEXT("WindOutput"));
	CombatFeedback = CreateDefaultSubobject<UAscendCombatFeedbackComponent>(TEXT("CombatFeedback"));
	MaterialController = CreateDefaultSubobject<UAscendMaterialControllerComponent>(TEXT("MaterialController"));
	Elements = CreateDefaultSubobject<UAscendElementComponent>(TEXT("Elements"));
	Energy = Elements; // Compatibility alias, never a second component instance.
}

UAbilitySystemComponent* AAscendCharacterBase::GetAbilitySystemComponent() const
{
	if (AAscendPlayerState* PS = GetPlayerState<AAscendPlayerState>())
	{
		return PS->GetAbilitySystemComponent();
	}

	return AbilitySystemComponent;
}

void AAscendCharacterBase::BeginPlay()
{
	ApplyCharacterProfile();
	Super::BeginPlay();
	InitializeGAS();
}

void AAscendCharacterBase::PossessedBy(AController* NewController)
{
	if (!HasActorBegunPlay()) { ApplyCharacterProfile(); }
	Super::PossessedBy(NewController);
	InitializeGAS();
}

void AAscendCharacterBase::InitializeGAS()
{
	UAscendAbilitySystemComponent* ResolvedASC = nullptr;

	if (AAscendPlayerState* PS = GetPlayerState<AAscendPlayerState>())
	{
		ResolvedASC = Cast<UAscendAbilitySystemComponent>(PS->GetAbilitySystemComponent());
		if (ResolvedASC)
		{
			ResolvedASC->InitAbilityActorInfo(PS, this);
		}
	}
	else
	{
		ResolvedASC = AbilitySystemComponent;
		if (ResolvedASC)
		{
			ResolvedASC->InitAbilityActorInfo(this, this);
		}
	}

	AbilitySystemComponent = ResolvedASC;

	if (!AbilitySystemComponent)
	{
		return;
	}

	if (AbilitySet && !bStartupAbilitiesGranted)
	{
		AbilitySet->GiveToAbilitySystem(AbilitySystemComponent, nullptr, this);
		bStartupAbilitiesGranted = true;
	}

	const bool bUseLegacyDefaultAttributes =
		DefaultAttributes &&
		!bDefaultAttributesApplied &&
		(!AbilitySet || !AbilitySet->HasAttributeInitializers());

	if (bUseLegacyDefaultAttributes)
	{
		const UGameplayEffect* DefaultAttributesGE = DefaultAttributes->GetDefaultObject<UGameplayEffect>();
		if (DefaultAttributesGE)
		{
			AbilitySystemComponent->ApplyGameplayEffectToSelf(
				DefaultAttributesGE,
				1.0f,
				AbilitySystemComponent->MakeEffectContext());
			bDefaultAttributesApplied = true;
		}
	}
	if (Elements) { Elements->InitializeAbilitySystem(AbilitySystemComponent); }
}

void AAscendCharacterBase::Die()
{
	FAscendAttributeSetExecutionData ExecutionData;
	HandleOutOfHealth(ExecutionData);
}

void AAscendCharacterBase::HandleOutOfHealth(const FAscendAttributeSetExecutionData& ExecutionData)
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	HandleDeathStarted();

	UAscendAbilitySystemComponent* AscendASC = Cast<UAscendAbilitySystemComponent>(GetAbilitySystemComponent());
	if (AscendASC && !bDeathFinished)
	{
		const FGameplayTag EffectiveDeathTag = DeathAbilityTag.IsValid()
			? DeathAbilityTag
			: AscendGameplayTags::Ability_Type_Death;

		FGameplayAbilitySpecHandle DeathAbilityHandle;
		if (EffectiveDeathTag.IsValid() &&
			AscendASC->FindFirstAbilityHandleByTag(EffectiveDeathTag, DeathAbilityHandle) &&
			DeathAbilityHandle.IsValid())
		{
			FGameplayEventData EventData;
			EventData.Instigator = ExecutionData.SourceActor.Get();
			EventData.Target = this;
			EventData.ContextHandle = ExecutionData.Context;
			EventData.EventMagnitude = FMath::Max(-ExecutionData.DeltaValue, 0.0f);
			UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, AscendGameplayTags::Event_Death, EventData);
			return;
		}
	}

	FinishDeath();
}

void AAscendCharacterBase::FinishDeath()
{
	if (bDeathFinished)
	{
		return;
	}

	bDeathFinished = true;
	HandleDeathFinished();
	OnCharacterDied.Broadcast(this);
}

void AAscendCharacterBase::HandleDeathStarted()
{
	if (WindOutput) { WindOutput->StopAllWind(); }
	if (CrowdControl) { CrowdControl->ClearStagger(); }
	if (UAnimMontage* Attack = ActiveRangedMontage.Get())
	{
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance()) { Anim->Montage_Stop(0.f, Attack); }
		// Do not rely on animation ticking after death to retire the pending shot/input.
		OnRangedAttackEnded(Attack, true);
	}
	if (MeleeCombat) { MeleeCombat->CancelAttack(); }
	// Drops happen at the very start of death so the orbs are already on the floor while the death
	// animation plays; the component owns the profile so a kill drops nothing unless it is enabled.
	if (Energy)
	{
		Energy->SetAbsorbing(false);
		Energy->DropEnergy();
	}
}

void AAscendCharacterBase::HandleDeathFinished()
{
}

