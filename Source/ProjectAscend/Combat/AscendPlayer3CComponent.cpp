#include "Combat/AscendPlayer3CComponent.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/AscendPlayer3CProfile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Player/AscendPlayerController.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

UAscendPlayer3CComponent::UAscendPlayer3CComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	Profile = FSoftObjectPath(TEXT("/Game/Combat/Player/DA_Player3C.DA_Player3C"));
}

void UAscendPlayer3CComponent::BeginPlay()
{
	Super::BeginPlay();
	Player = Cast<AAscendPlayerCharacter>(GetOwner());
	LoadedProfile = Profile.LoadSynchronous();
	if (auto* Hero = Player.Get())
	{
		BaseFOV = Hero->GetTopDownCameraComponent()->FieldOfView;
		BaseTargetOffset = Hero->GetCameraBoom()->TargetOffset;
		AddTickPrerequisiteComponent(Hero->GetCharacterMovement());
		Hero->GetCameraBoom()->AddTickPrerequisiteComponent(this);
	}
}

const UAscendPlayer3CProfile& UAscendPlayer3CComponent::GetSettings() const
{
	return Profile.IsValid() ? *Profile.Get() : *GetDefault<UAscendPlayer3CProfile>();
}

bool UAscendPlayer3CComponent::SetDodgeButtonHeld(bool bHeld)
{
	if (!bHeld) { ResetSprintInput(); return false; }
	if (bDodgeHeld) { return false; }
	bDodgeHeld = true;
	DodgePressedAt = GetWorld()->GetTimeSeconds();
	return true;
}

void UAscendPlayer3CComponent::ResetSprintInput()
{
	bDodgeHeld = false;
	MoveInputStrength = 0.f;
}

bool UAscendPlayer3CComponent::IsSprinting() const
{
	const auto* Hero = Player.Get();
	const auto& Settings = GetSettings();
	if (!Hero || !Hero->IsLocallyControlled() || Hero->IsDead() || !Settings.bEnableSprint || !bDodgeHeld ||
		MoveInputStrength < Settings.SprintMinimumStick || GetWorld()->GetTimeSeconds() - DodgePressedAt < Settings.SprintHoldDelay ||
		Hero->IsRangedAttacking() || (Hero->MeleeCombat && Hero->MeleeCombat->IsAttackMovementLocked())) { return false; }
	const auto* Controller = Cast<APlayerController>(Hero->GetController());
	if (!Controller || Controller->IsPaused() || Controller->IsMoveInputIgnored()) { return false; }
	auto* Move = Hero->GetCharacterMovement();
	if (!Move->IsMovingOnGround() || Hero->bIsCrouched) { return false; }
	const auto Dodge = Move->GetRootMotionSource(TEXT("GamepadDodge"));
	return !Dodge.IsValid() || Dodge->Status.HasFlag(ERootMotionSourceStatusFlags::Finished) ||
		Dodge->Status.HasFlag(ERootMotionSourceStatusFlags::MarkedForRemoval);
}

float UAscendPlayer3CComponent::GetSprintSpeedMultiplier() const
{
	return IsSprinting() ? FMath::Max(1.f, GetSettings().SprintSpeedMultiplier) : 1.f;
}

void UAscendPlayer3CComponent::BlendDodgeIntoSprint()
{
	const auto* Hero = Player.Get();
	const auto* Combat = Hero ? Hero->MeleeCombat.Get() : nullptr;
	UAnimInstance* Anim = Hero && Hero->GetMesh() ? Hero->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !Combat || !Combat->Profile) { return; }
	if (!Combat->Profile->Dodge.MoveRecovery.IsEmpty()) { return; }
	// Only trim the dodge recovery. Never stop an attack, hit reaction or another skill.
	for (UAnimMontage* Dodge : Combat->Profile->Dodge.Directional)
	{
		if (Dodge && Anim->Montage_IsPlaying(Dodge)) { Anim->Montage_Stop(GetSettings().DodgeToSprintBlendTime, Dodge); }
	}
}

void UAscendPlayer3CComponent::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(Dt, TickType, ThisTickFunction);
	auto* Hero = Player.Get();
	if (!Hero) { return; }
	if (Hero->IsDead() || !Hero->IsLocallyControlled()) { ResetSprintInput(); }
	const bool bSprint = IsSprinting();
	if (bSprint && !bWasSprinting) { BlendDodgeIntoSprint(); }
	bWasSprinting = bSprint;
	if (!Hero->IsLocallyControlled()) { return; }
	const auto& Settings = GetSettings();
	if (!Hero->IsDead() && !Hero->IsStaggered() && Hero->MeleeCombat && Hero->MeleeCombat->Profile)
	{
		const auto& Dodge = Hero->MeleeCombat->Profile->Dodge;
		auto* Anim = Hero->GetMesh()->GetAnimInstance();
		auto* Move = Hero->GetCharacterMovement();
		auto* Active = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
		if (Active && !Dodge.MoveRecovery.IsEmpty() && Move->IsMovingOnGround() && !Move->GetRootMotionSource(TEXT("GamepadDodge")).IsValid())
		{
			const bool bMoving = !Move->GetCurrentAcceleration().IsNearlyZero();
			const int32 Index = Dodge.Directional.IndexOfByKey(Active);
			if (Dodge.MoveRecovery.IsValidIndex(Index) && Dodge.MoveRecovery[Index])
			{
				if (bMoving)
				{
					auto* Exit = Dodge.MoveRecovery[Index].Get();
					// Skip the takeoff shared by both source clips. Carry only normal movement into the stride.
					const float Position = FMath::Min(Anim->Montage_GetPosition(Active),Dodge.Duration*Dodge.PlayRate);
					FAlphaBlendArgs Blend;
					Blend.BlendTime = Settings.DodgeToSprintBlendTime;
					Blend.BlendOption = EAlphaBlendOption::HermiteCubic;
					Anim->Montage_PlayWithBlendIn(Exit,Blend,Dodge.RecoveryPlayRate,EMontagePlayReturnType::MontageLength,Position,false);
				}
				else
				{
					const float Alpha = 1.f-FMath::Exp(-3.f*Dt/FMath::Max(.01f,Settings.DodgeToSprintBlendTime));
					Anim->Montage_SetPlayRate(Active,FMath::Lerp(Anim->Montage_GetPlayRate(Active),Dodge.RecoveryPlayRate,Alpha));
				}
			}
			else if (!bMoving && Dodge.MoveRecovery.Contains(Active))
			{
				Anim->Montage_Stop(Settings.DodgeToSprintBlendTime,Active);
			}
		}
	}
	auto* Boom = Hero->GetCameraBoom();
	auto* Camera = Hero->GetTopDownCameraComponent();
	const auto* Movement = Hero->GetCharacterMovement();
	const float Speed = Hero->GetVelocity().Size2D();
	auto Alpha = [Dt](float Response) { return 1.f - FMath::Exp(-FMath::Max(.1f, Response) * FMath::Max(0.f, Dt)); };
	if (Settings.bEnableAdaptiveFollow)
	{
		const bool bAction = Hero->IsRangedAttacking() || (Hero->MeleeCombat && Hero->MeleeCombat->IsAttacking()) ||
			Movement->CurrentRootMotion.HasActiveRootMotionSources();
		const float FastAlpha = bAction ? 1.f : FMath::Clamp((Speed - Movement->MaxWalkSpeed) /
			FMath::Max(1.f, Settings.FastActionSpeed - Movement->MaxWalkSpeed), 0.f, 1.f);
		Boom->CameraLagSpeed = FMath::Lerp(Boom->CameraLagSpeed,
			FMath::Lerp(Settings.MovementFollowSpeed, Settings.FastActionFollowSpeed, FastAlpha), Alpha(Settings.FollowResponse));
		// Zero disables UE's lag bound, so keep a positive minimum even for malformed DA values.
		Boom->CameraLagMaxDistance = FMath::Max(1.f, FMath::Lerp(Settings.MovementMaxLag, Settings.FastActionMaxLag, FastAlpha));
	}
	FVector DesiredOffset = FVector::ZeroVector;
	const auto* Controller = Cast<AAscendPlayerController>(Hero->GetController());
	const auto* Target = Controller ? Controller->GetCameraCombatTarget() : nullptr;
	if (Settings.bEnableCombatFraming && !Hero->IsDead() && !bSprint && IsValid(Target) && !Target->IsDead() && !Target->IsActorBeingDestroyed())
	{
		FVector Delta = Target->GetActorLocation() - Hero->GetActorLocation();
		if (Delta.Size2D() <= Settings.FramingTargetRange && FMath::Abs(Delta.Z) <= Settings.FramingHeightTolerance)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AscendCameraFraming), false, Hero);
			Params.AddIgnoredActor(Target);
			FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_WorldStatic); Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
			if (!FAscendCombatOcclusion::IsBlocked(GetWorld(), Hero->GetActorLocation(), Target->GetActorLocation(), Objects, Params))
			{
				Delta.Z = 0.;
				DesiredOffset = (Delta * FMath::Clamp(Settings.TargetWeight, 0.f, .5f)).GetClampedToMaxSize(FMath::Max(0.f, Settings.MaximumTargetOffset));
			}
		}
	}
	CombatOffset = FMath::Lerp(CombatOffset, DesiredOffset, Alpha(Settings.CompositionResponse));
	Boom->TargetOffset = BaseTargetOffset + CombatOffset;
	const float SprintRange = Movement->MaxWalkSpeed * (FMath::Max(1.f, Settings.SprintSpeedMultiplier) - 1.f);
	const float SprintAlpha = bSprint && SprintRange > 1.f ? FMath::Clamp((Speed - Movement->MaxWalkSpeed) / SprintRange, 0.f, 1.f) : 0.f;
	constexpr float BowDrawFOVReduction = 8.f;
	const float DesiredFOV = (Hero->IsDrawingBow() || Hero->IsChargingBowSkill()) && !Hero->IsDead() && !Hero->IsStaggered()
		? BaseFOV - BowDrawFOVReduction
		: BaseFOV + 4.f * Hero->GetBowSkillReleaseKick() + Settings.SprintFOVIncrease * SprintAlpha;
	Camera->SetFieldOfView(FMath::Lerp(Camera->FieldOfView,
		FMath::Clamp(DesiredFOV, 5.f, 170.f), Alpha(Settings.FOVResponse)));
}
