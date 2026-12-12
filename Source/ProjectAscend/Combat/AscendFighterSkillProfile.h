#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Combat/AscendMeleeProfile.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "AscendFighterSkillProfile.generated.h"

class UAscendWindMotorProfile;

UENUM(BlueprintType)
enum class EAscendMeleeSkillExecution : uint8
{
    FourStageLoop,
    SingleAttack
};

/** Shared melee skill: a single attack, or two entries, a maintained loop and a finisher.
 * Existing class name is retained for Fighter asset compatibility; Saber owns its own DA. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendFighterSkillProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UAscendFighterSkillProfile();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animation") EAscendMeleeSkillExecution Execution = EAscendMeleeSkillExecution::FourStageLoop;
    /** Uses the existing input slot mapping: Slot3 is RT / keyboard R by default. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input", meta=(Categories="InputTag")) FGameplayTag InputTag;
    /** Four stages for a looping skill; exactly one for a single attack. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animation") TArray<FAscendMeleeAttack> Stages;
    /** Paid once when the skill montage successfully starts, including a later whiff/cancel. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cost", meta=(ClampMin="0")) float ActivationEnergyCost = 0.f;
    /** World seconds from a successful activation; cancellation does not reset this timer. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cost", meta=(ClampMin="0", Units="s")) float CooldownSeconds = 0.f;
    /** Single attacks can require a visible hostile target and a safe position behind it. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting") bool bRequireTarget = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0", ClampMax="180", Units="deg")) float TargetHalfAngle = 80.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0", Units="cm")) float TargetMaxHeightDifference = 160.f;
    /** Single-attack area follows actor orientation and shares the blade's hit list. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Single") FVector SingleHitboxHalfExtent = FVector(170,120,110);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Single") FVector SingleHitboxOffset = FVector(100,0,0);
    /** Authored montage section that loops within Seq3, preserving the same montage instance. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animation") FName RushLoopSection = TEXT("RushLoop");
    /** Follow the opener's vertical root motion, hover during the loop, then fall before playing the ground recovery. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") bool bUseAirborneRootMotion = false;
    /** Extra actor-centered hitboxes; share the blade's per-window hit list and energy charge. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area") bool bEnableAreaHitboxes = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Loop") FVector SpinHitboxHalfExtent = FVector(320,320,320);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Loop") FVector SpinHitboxOffset = FVector(0,0,-180);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Finisher") FVector FinisherHitboxHalfExtent = FVector(450,450,160);
    /** Ground-plane pull towards the actor; vertical reach includes ground targets below an aerial skill. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Pull", meta=(ClampMin="0")) float PullRadius = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Pull", meta=(ClampMin="0")) float PullVerticalReach = 650.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Pull", meta=(ClampMin="0")) float PullSpeed = 450.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Pull", meta=(ClampMin="0")) float PullAcceleration = 4000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Pull", meta=(ClampMin="0")) float PullStopRadius = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Finisher", meta=(ClampMin="0")) float FinisherPushSpeed = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Finisher", meta=(ClampMin="0")) float FinisherLiftSpeed = 240.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Area|Finisher", meta=(ClampMin="0.01")) float FinisherStaggerTime = .4f;
    /** Static radial motors, independent of skeletal motion sampling: inward loop and outward hit window. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") TObjectPtr<UAscendWindMotorProfile> SpinWind;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") TObjectPtr<UAscendWindMotorProfile> FinisherWind;
    /** World seconds allowed between separate X presses. Holding X does not count again. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input", meta=(ClampMin="0.05")) float MaxPressGap = .35f;
    /** Time to establish a rhythm on entry to Seq3; one press cannot extend this grace. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input", meta=(ClampMin="0.05")) float EntryGraceTime = .35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input", meta=(ClampMin="2", UIMax="5")) int32 RequiredPresses = 2;
    /** Optional safety/balance cap in world seconds. Zero allows continuous input indefinitely. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input", meta=(ClampMin="0")) float MaxRushDuration = 0.f;
    /** Elemental energy paid on the first confirmed hostile hit of each Seq3 punch; misses are free. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cost", meta=(ClampMin="0")) float RushEnergyCostPerPunch = 5.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cancel") bool bAllowDodgeCancel = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cancel") bool bCanInterruptLightAttack = true;
    /** Seq3 steers its existing animation root motion toward one sticky target. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting") bool bEnableRushTracking = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0", Units="cm")) float RushTargetRange = 650.f;
    /** An explicit lock ignores this cone; automatic replacement targets must be in front. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0", ClampMax="180", Units="deg")) float RushTargetHalfAngle = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0", Units="cm")) float RushMaxHeightDifference = 140.f;
    /** Surface gap, added to both capsule radii, rather than a fixed centre distance. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0", Units="cm")) float RushContactGap = 6.f;
    /** Approach limits scale with the live montage play rate, just like the punches. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0", Units="cm/s")) float RushFollowSpeed = 1200.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0")) float RushFollowSharpness = 22.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(ClampMin="0", Units="deg/s")) float RushTurnRate = 1080.f;
    /** Plays at each Seq3 punch notify, including a whiff; confirmed hits retain their own feedback. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback") FAscendFeedbackImpulse RushFeedback;
};
