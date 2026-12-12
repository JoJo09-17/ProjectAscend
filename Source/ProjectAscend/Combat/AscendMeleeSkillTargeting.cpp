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
#include "ProceduralMeshComponent.h"

bool UAscendMeleeCombatComponent::GetSkillBlinkDestination(const UAscendFighterSkillProfile* Skill,
    const AAscendCharacterBase* Target,FVector& OutLocation,FRotator& OutRotation) const
{
    if (!Skill || !Character.IsValid() || !AreHostile(Character.Get(),Target) || Skill->Stages.Num()!=1 ||
        !Skill->Stages[0].bBlinkBehindLockedTarget || !GetWorld()) { return false; }
    const auto& Attack=Skill->Stages[0];
    if (!FMath::IsFinite(Attack.BlinkMaxTargetRange) || Attack.BlinkMaxTargetRange<=0.f ||
        !FMath::IsFinite(Attack.BlinkBehindDistance) || Attack.BlinkBehindDistance<=0.f) { return false; }
    const FVector Origin=Character->GetActorLocation();
    const FVector TargetLocation=Target->GetActorLocation();
    if (FVector::DistSquared2D(Origin,TargetLocation)>FMath::Square(Attack.BlinkMaxTargetRange) ||
        FMath::Abs(Origin.Z-TargetLocation.Z)>Skill->TargetMaxHeightDifference) { return false; }
    FCollisionObjectQueryParams Obstacles;
    Obstacles.AddObjectTypesToQuery(ECC_WorldStatic); Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendSkillBlink),false,Character.Get());
    Query.AddIgnoredActor(Target);
    if (FAscendCombatOcclusion::IsBlocked(GetWorld(),Origin,TargetLocation,Obstacles,Query)) { return false; }

    const auto* Capsule=Character->GetCapsuleComponent();
    const auto* Movement=Character->GetCharacterMovement();
    const FVector Rear=-Target->GetActorForwardVector().GetSafeNormal2D();
    const float Clearance=Capsule->GetScaledCapsuleRadius()+Target->GetCapsuleComponent()->GetScaledCapsuleRadius()+5.f;
    OutLocation=TargetLocation+Rear*FMath::Max(Attack.BlinkBehindDistance,Clearance);
    OutRotation=FRotator(0.f,(-Rear).Rotation().Yaw,0.f);

    // Locate walkable ground before committing the cast; a blink cannot place the
    // capsule inside geometry or leave it hanging over a ledge behind the target.
    const float HalfHeight=Capsule->GetScaledCapsuleHalfHeight();
    FHitResult Floor;
    if (!GetWorld()->LineTraceSingleByChannel(Floor,OutLocation+FVector(0,0,Movement->MaxStepHeight),
        OutLocation-FVector(0,0,HalfHeight+Movement->MaxStepHeight+Skill->TargetMaxHeightDifference),ECC_Visibility,Query) ||
        Floor.ImpactNormal.Z<Movement->GetWalkableFloorZ()) { return false; }
    OutLocation.Z=Floor.ImpactPoint.Z+HalfHeight+2.f;
    if (FMath::Abs(OutLocation.Z-TargetLocation.Z)>Skill->TargetMaxHeightDifference ||
        !GetWorld()->FindTeleportSpot(Character.Get(),OutLocation,OutRotation) ||
        FVector::DotProduct((OutLocation-TargetLocation).GetSafeNormal2D(),Rear)<.5f) { return false; }

    FHitResult Obstruction;
    FCollisionResponseParams Responses(ECR_Block);
    Responses.CollisionResponse.SetResponse(ECC_Pawn,ECR_Ignore);
    // Ignore pawn bodies during the transit, while honoring the character's actual
    // blocking channel for walls and dynamic doors. The destination still tests pawns.
    return !GetWorld()->SweepSingleByChannel(Obstruction,Origin,OutLocation,OutRotation.Quaternion(),
        Capsule->GetCollisionObjectType(),FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),HalfHeight),Query,Responses);
}

AAscendCharacterBase* UAscendMeleeCombatComponent::FindMeleeSkillTarget(const UAscendFighterSkillProfile* Skill) const
{
    if (!Character.IsValid() || !Skill || !Skill->bRequireTarget) { return nullptr; }
    FVector Destination; FRotator Rotation;
    if (const auto* Controller=Cast<AAscendPlayerController>(Character->GetController()))
    {
        auto* Locked=Controller->LockedTarget.Get();
        // Keep an explicit lock authoritative: an obstructed lock cannot silently
        // spend energy to jump behind a different enemy.
        if (AreHostile(Character.Get(),Locked))
        { return GetSkillBlinkDestination(Skill,Locked,Destination,Rotation) ? Locked : nullptr; }
    }
    const FVector Origin=Character->GetActorLocation(),Forward=Character->GetActorForwardVector();
    const float CosLimit=FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Skill->TargetHalfAngle,0.f,180.f)));
    double BestDistance=TNumericLimits<double>::Max();
    AAscendCharacterBase* Best=nullptr;
    for (TActorIterator<AAscendCharacterBase> It(GetWorld());It;++It)
    {
        const FVector Offset=It->GetActorLocation()-Origin;
        const double Distance=Offset.SizeSquared2D();
        if (Distance>=BestDistance || FVector::DotProduct(Forward,Offset.GetSafeNormal2D())<CosLimit ||
            !GetSkillBlinkDestination(Skill,*It,Destination,Rotation)) { continue; }
        Best=*It; BestDistance=Distance;
    }
    return Best;
}

bool UAscendMeleeCombatComponent::BlinkToMeleeSkillTarget()
{
    if (!GetOwner()->HasAuthority() || !ActiveFighterSkill ||
        ActiveFighterSkill->Execution!=EAscendMeleeSkillExecution::SingleAttack) { return false; }
    if (bSkillBlinkSucceeded) { return false; }
    FVector Destination; FRotator Rotation;
    if (!GetSkillBlinkDestination(ActiveFighterSkill,SkillBlinkTarget.Get(),Destination,Rotation) ||
        !Character->TeleportTo(Destination,Rotation,false,false))
    {
        // The target may die or move behind a wall during the windup. Retire the
        // attack so a later hit notify cannot damage at the old position.
        CancelAttack();
        return false;
    }
    auto* Movement=Character->GetCharacterMovement();
    Movement->StopMovementImmediately(); Movement->ClearAccumulatedForces();
    if (auto* Anim=Character->GetMesh()->GetAnimInstance())
    {
        Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
        bAttackRootMotionSuppressed=true;
    }
    bSkillBlinkSucceeded=true;
    WindowToken.Reset(); HitActors.Reset(); TrailSamples.Reset();
    if (Trail) { Trail->ClearAllMeshSections(); }
    GetDamageBoxTransforms(PreviousDamageBoxes);
    return true;
}
