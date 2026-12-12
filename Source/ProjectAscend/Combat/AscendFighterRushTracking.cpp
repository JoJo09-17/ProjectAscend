#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Player/AscendPlayerController.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AAscendCharacterBase* UAscendMeleeCombatComponent::GetFighterRushTarget() const { return FighterRushTarget.Get(); }

bool UAscendMeleeCombatComponent::IsFighterRushTargetValid(const AAscendCharacterBase* Target) const
{
    if (!ActiveFighterSkill || !ActiveFighterSkill->bEnableRushTracking || !Character.IsValid() ||
        !AreHostile(Character.Get(),Target) || ActiveFighterSkill->RushTargetRange<=0.f) { return false; }
    const FVector Origin=Character->GetActorLocation();
    const FVector Offset=Target->GetActorLocation()-Origin;
    if (Offset.SizeSquared2D()>FMath::Square(ActiveFighterSkill->RushTargetRange) ||
        FMath::Abs(Offset.Z)>FMath::Max(ActiveFighterSkill->RushMaxHeightDifference,0.f)) { return false; }
    FCollisionObjectQueryParams Obstacles;
    Obstacles.AddObjectTypesToQuery(ECC_WorldStatic);
    Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendFighterRushTarget),false,Character.Get());
    Query.AddIgnoredActor(Target);
    return !FAscendCombatOcclusion::IsBlocked(GetWorld(),Origin,Target->GetActorLocation(),Obstacles,Query);
}

AAscendCharacterBase* UAscendMeleeCombatComponent::FindFighterRushTarget() const
{
    if (!Character.IsValid() || !ActiveFighterSkill || !ActiveFighterSkill->bEnableRushTracking) { return nullptr; }
    if (const auto* Controller=Cast<AAscendPlayerController>(Character->GetController()))
    {
        auto* Locked=Controller->LockedTarget.Get();
        if (IsFighterRushTargetValid(Locked)) { return Locked; }
    }
    const FVector Origin=Character->GetActorLocation();
    const FVector Forward=Character->GetActorForwardVector();
    const float CosLimit=FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(ActiveFighterSkill->RushTargetHalfAngle,0.f,180.f)));
    AAscendCharacterBase* Best=nullptr;
    double BestDistance=TNumericLimits<double>::Max();
    for (TActorIterator<AAscendCharacterBase> It(GetWorld());It;++It)
    {
        const FVector Offset=It->GetActorLocation()-Origin;
        const double Distance=Offset.SizeSquared2D();
        if (Distance>=BestDistance || FVector::DotProduct(Offset.GetSafeNormal2D(),Forward)<CosLimit ||
            !IsFighterRushTargetValid(*It)) { continue; }
        Best=*It; BestDistance=Distance;
    }
    return Best;
}

float UAscendMeleeCombatComponent::GetFighterRushTrackingRate() const
{
    const auto* Anim=Character.IsValid() ? Character->GetMesh()->GetAnimInstance() : nullptr;
    return Anim && CurrentAttack.Montage ? FMath::Max(Anim->Montage_GetPlayRate(CurrentAttack.Montage),0.f) : 0.f;
}

void UAscendMeleeCombatComponent::UpdateFighterRushTargeting(float DeltaTime)
{
    if (!ActiveFighterSkill || FighterSkillStage!=2 || !Character.IsValid() || Character->IsDead() ||
        !Character->HasAuthority() || !Character->GetCharacterMovement()->IsMovingOnGround()) { return; }
    // Keep the initial target through recoil and controller auto-selection; replace only when invalid.
    if (!IsFighterRushTargetValid(FighterRushTarget.Get())) { FighterRushTarget=FindFighterRushTarget(); }
    if (!FighterRushTarget.IsValid()) { return; }
    const FVector Direction=(FighterRushTarget->GetActorLocation()-Character->GetActorLocation()).GetSafeNormal2D();
    if (Direction.IsNearlyZero()) { return; }
    FRotator Rotation=Character->GetActorRotation();
    Rotation.Yaw=FMath::FixedTurn(Rotation.Yaw,Direction.Rotation().Yaw,
        FMath::Max(ActiveFighterSkill->RushTurnRate,0.f)*FMath::Max(DeltaTime,0.f)*GetFighterRushTrackingRate());
    Character->SetActorRotation(Rotation);
}

FVector UAscendMeleeCombatComponent::SteerFighterRushRootMotion(const FVector& AuthoredDelta,float DeltaTime) const
{
    if (FighterSkillStage!=2 || !Character.IsValid() || Character->IsDead() || !Character->HasAuthority() ||
        !Character->GetCharacterMovement()->IsMovingOnGround() || !IsFighterRushTargetValid(FighterRushTarget.Get())) { return AuthoredDelta; }
    const auto* Target=FighterRushTarget.Get();
    const FVector Offset=Target->GetActorLocation()-Character->GetActorLocation();
    const float StopDistance=Character->GetCapsuleComponent()->GetScaledCapsuleRadius()+
        Target->GetCapsuleComponent()->GetScaledCapsuleRadius()+FMath::Max(ActiveFighterSkill->RushContactGap,0.f);
    const double Error=FMath::Max(Offset.Size2D()-StopDistance,0.);
    const float ScaledTime=FMath::Max(DeltaTime,0.f)*GetFighterRushTrackingRate();
    const double Smoothed=Error*(1.-FMath::Exp(-FMath::Max(ActiveFighterSkill->RushFollowSharpness,0.f)*ScaledTime));
    const double Step=FMath::Min3(Error,Smoothed,double(FMath::Max(ActiveFighterSkill->RushFollowSpeed,0.f)*ScaledTime));
    FVector Delta=Offset.GetSafeNormal2D()*Step;
    Delta.Z=AuthoredDelta.Z;
    // Replace XY rather than adding a dash to the authored entry: no overshoot or doubled travel.
    // CharacterMovement consumes this as animation root motion, preserving sweeps/floors/gravity.
    return Delta;
}
