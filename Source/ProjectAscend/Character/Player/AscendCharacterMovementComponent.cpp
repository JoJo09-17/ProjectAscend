#include "AscendCharacterMovementComponent.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Character/Base/AscendCharacterBase.h"

#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendPlayer3CComponent.h"
#include "GameFramework/Character.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AscendCharacterMovementComponent)

UAscendCharacterMovementComponent::UAscendCharacterMovementComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UAscendCharacterMovementComponent::BeginPlay()
{
	Super::BeginPlay();
}

FVector UAscendCharacterMovementComponent::ConstrainInputAcceleration(const FVector& InputAcceleration) const
{
 auto* Combat = CharacterOwner ? CharacterOwner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
 if (Combat) { Combat->TryRecoverFromMovement(InputAcceleration); }
 const auto* Avatar = Cast<AAscendCharacterBase>(CharacterOwner);
 return (Avatar && (Avatar->IsStaggered() || Avatar->IsPlayingBowSkill())) || (Combat && Combat->IsAttackMovementLocked()) ? FVector::ZeroVector : Super::ConstrainInputAcceleration(InputAcceleration);
}

void UAscendCharacterMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
 const auto* Combat = CharacterOwner ? CharacterOwner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
 const auto* Hero = Cast<AAscendCharacterBase>(CharacterOwner);
 if ((Hero && Hero->IsPlayingBowSkill()) || (Combat && Combat->IsAttackMovementLocked()))
 {
  Acceleration = FVector::ZeroVector;
  bHasRequestedVelocity = false;
  Velocity.X = Velocity.Y = 0.f;
 }
 if (const auto* Avatar = Cast<AAscendCharacterBase>(CharacterOwner); Avatar && Avatar->IsStaggered()) { Acceleration = FVector::ZeroVector; bHasRequestedVelocity = false; }
 Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
}


void UAscendCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
 Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
 if (auto* Combat = CharacterOwner ? CharacterOwner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr)
 {
  Combat->UpdateFighterRushTargeting(DeltaSeconds);
 }
}

FVector UAscendCharacterMovementComponent::CalcAnimRootMotionVelocity(const FVector& RootMotionDeltaMove, float DeltaSeconds, const FVector& CurrentVelocity) const
{
 const auto* Combat = CharacterOwner ? CharacterOwner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
 const FVector Delta = Combat ? Combat->SteerFighterRushRootMotion(RootMotionDeltaMove, DeltaSeconds) : RootMotionDeltaMove;
 return Super::CalcAnimRootMotionVelocity(Delta, DeltaSeconds, CurrentVelocity);
}

float UAscendCharacterMovementComponent::GetMaxSpeed() const
{
 const auto* Controls = CharacterOwner ? CharacterOwner->FindComponentByClass<UAscendPlayer3CComponent>() : nullptr;
 const auto* Elements = CharacterOwner ? CharacterOwner->FindComponentByClass<UAscendElementComponent>() : nullptr;
 const auto* Hero=Cast<AAscendCharacterBase>(CharacterOwner);
 return (Hero && Hero->CrowdControl ? Hero->CrowdControl->GetMirageSpeedScale() : 1.f) * (Hero ? Hero->ExpeditionSpeedScale : 1.f) * Super::GetMaxSpeed() * (Controls ? Controls->GetSprintSpeedMultiplier() : 1.f)
  * (Elements ? Elements->GetMovementSpeedMultiplier() : 1.f);
}
