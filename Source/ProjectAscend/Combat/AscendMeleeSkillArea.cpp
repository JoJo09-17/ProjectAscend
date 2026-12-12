#include "Environment/AscendEnvironmentSubsystem.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Engine/OverlapResult.h"

void UAscendMeleeCombatComponent::TraceSkillArea()
{
    if (!GetOwner()->HasAuthority() || !Character.IsValid() || !ActiveFighterSkill ||
        !ActiveFighterSkill->bEnableAreaHitboxes || !IsDamageWindowOpen()) { return; }
    const bool Single=ActiveFighterSkill->Execution==EAscendMeleeSkillExecution::SingleAttack;
    if (!Single && FighterSkillStage!=2 && FighterSkillStage!=3) { return; }
    const bool Loop=FighterSkillStage==2;
    const FVector Extent=(Single ? ActiveFighterSkill->SingleHitboxHalfExtent :
        Loop ? ActiveFighterSkill->SpinHitboxHalfExtent : ActiveFighterSkill->FinisherHitboxHalfExtent).GetAbs();
    if (Extent.GetMin()<=0.f) { return; }
    const FQuat Rotation=Single ? Character->GetActorQuat() : FQuat::Identity;
    const FVector Center=Character->GetActorLocation()+(Single ? Rotation.RotateVector(ActiveFighterSkill->SingleHitboxOffset) :
        Loop ? ActiveFighterSkill->SpinHitboxOffset : FVector::ZeroVector);
    const auto* SceneBuild = GetOwner()->FindComponentByClass<UAscendBuildComponent>();
    if (auto* Elements=GetOwner()->FindComponentByClass<UAscendElementComponent>(); Elements && (!SceneBuild || SceneBuild->CanApplySceneElementToEnvironment()))
        if (auto* Environment=GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>())
            Environment->ApplyElementBoxSweep(FTransform(Rotation,Center),FTransform(Rotation,Center),Extent,
                Elements->GetElement(),FMath::Min(GetWorld()->GetDeltaSeconds(),.1f));
    TArray<FHitResult> Hits;
    GetWorld()->SweepMultiByObjectType(Hits,Center,Center,Rotation,FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeBox(Extent),FCollisionQueryParams(SCENE_QUERY_STAT(AscendSkillArea),false,GetOwner()));
    ApplyMeleeHits(Hits,Character->GetActorLocation());
    const auto* Debug=IConsoleManager::Get().FindConsoleVariable(TEXT("ascend.Combat.Debug"));
    const auto* MeleeDebug=IConsoleManager::Get().FindConsoleVariable(TEXT("ascend.Melee.Debug"));
    if (bDrawHitBoxes || (Debug && Debug->GetInt()) || (MeleeDebug && MeleeDebug->GetInt()))
    { DrawDebugBox(GetWorld(),Center,Extent,Rotation,Loop ? FColor::Purple : FColor::Orange,false,.08f); }
}

void UAscendMeleeCombatComponent::StopSkillAreaWind()
{
    if (SkillWindMotor) { SkillWindMotor->bEnabled=false; }
    SkillPullVelocities.Reset();
}

void UAscendMeleeCombatComponent::UpdateSkillAreaWind(float Dt)
{
    if (!Character.IsValid() || Character->IsDead() || Character->IsStaggered() || !ActiveFighterSkill)
    { StopSkillAreaWind();return; }
    const bool Pull=FighterSkillStage==2 && !bRushExitRequested;
    const bool Push=FighterSkillStage==3 && IsDamageWindowOpen();
    UAscendWindMotorProfile* Wind=Pull ? ActiveFighterSkill->SpinWind.Get() : Push ? ActiveFighterSkill->FinisherWind.Get() : nullptr;
    if (Wind && GetWorld()->GetNetMode()!=NM_DedicatedServer)
    {
        if (!SkillWindMotor)
        {
            SkillWindMotor=NewObject<UAscendWindMotorComponent>(GetOwner(),NAME_None,RF_Transient);
            SkillWindMotor->bEnabled=false;
            GetOwner()->AddInstanceComponent(SkillWindMotor);
            SkillWindMotor->RegisterComponent();
        }
        SkillWindMotor->Profile=Wind;
        SkillWindMotor->SetWorldLocation(Character->GetActorLocation());
        SkillWindMotor->bEnabled=true;
        if (auto* Registry=GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
        { if (auto* Field=Registry->GetActiveField();Field && Field->Field) { Field->Field->AddTickPrerequisiteComponent(this); } }
    }
    else if (SkillWindMotor) { SkillWindMotor->bEnabled=false; }
    if (!Pull) { SkillPullVelocities.Reset(); }
    if (!Pull || !GetOwner()->HasAuthority() || Dt<=SMALL_NUMBER || ActiveFighterSkill->PullRadius<=0.f) { return; }
    const FVector Origin=Character->GetActorLocation();
    const float Radius=ActiveFighterSkill->PullRadius;
    TArray<FOverlapResult> Overlaps;
    GetWorld()->OverlapMultiByObjectType(Overlaps,Origin,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeBox(FVector(Radius,Radius,FMath::Max(1.f,ActiveFighterSkill->PullVerticalReach))),
        FCollisionQueryParams(SCENE_QUERY_STAT(AscendSkillPull),false,GetOwner()));
    TSet<AActor*> Visited;
    TMap<TWeakObjectPtr<AAscendCharacterBase>,FVector> NextVelocities;
    for (const auto& Overlap:Overlaps)
    {
        auto* Target=Cast<AAscendCharacterBase>(Overlap.GetActor());
        if (!AreHostile(GetOwner(),Target) || Visited.Contains(Target)) { continue; }
        Visited.Add(Target);
        FVector Delta=Origin-Target->GetActorLocation();Delta.Z=0;
        const float Distance=Delta.Size();
        if (Distance>Radius || Distance<=ActiveFighterSkill->PullStopRadius) { continue; }
        FCollisionObjectQueryParams Objects;Objects.AddObjectTypesToQuery(ECC_WorldStatic);Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendSkillPullCover),false,GetOwner());Query.AddIgnoredActor(Target);
        if (FAscendCombatOcclusion::IsBlocked(GetWorld(),Origin,Target->GetActorLocation(),Objects,Query)) { continue; }
        auto* Move=Target->GetCharacterMovement();
        if (!Move || Move->MovementMode==MOVE_None) { continue; }
        // Hit-reaction root motion replaces movement velocity and discards impulses.
        // Integrate this external pull independently through swept CharacterMovement,
        // preserving its gravity, pose, attack lock and collision instead of teleporting.
        const float Speed=FMath::Min(ActiveFighterSkill->PullSpeed,(Distance-ActiveFighterSkill->PullStopRadius)/Dt);
        const FVector Desired=Delta.GetSafeNormal()*Speed;
        const FVector Previous=SkillPullVelocities.FindRef(Target);
        const FVector Velocity=(Previous+(Desired-Previous).GetClampedToMaxSize(ActiveFighterSkill->PullAcceleration*Dt)).GetClampedToMaxSize(Speed);
        FHitResult Hit;
        Move->SafeMoveUpdatedComponent(Velocity*Dt,Target->GetActorQuat(),true,Hit);
        NextVelocities.Add(Target,Velocity);
    }
    SkillPullVelocities=MoveTemp(NextVelocities);
}

void UAscendMeleeCombatComponent::ApplySkillFinisherPush(AAscendCharacterBase* Target)
{
    if (!ActiveFighterSkill || FighterSkillStage!=3 || ActiveFighterSkill->FinisherPushSpeed<=0.f ||
        !AreHostile(GetOwner(),Target) || !Target->CrowdControl) { return; }
    FVector Direction=Target->GetActorLocation()-GetOwner()->GetActorLocation();Direction.Z=0;
    Direction=Direction.GetSafeNormal(SMALL_NUMBER,GetOwner()->GetActorForwardVector());
    Target->CrowdControl->ApplyStagger(ActiveFighterSkill->FinisherStaggerTime,
        Direction*ActiveFighterSkill->FinisherPushSpeed+FVector(0,0,ActiveFighterSkill->FinisherLiftSpeed));
}
