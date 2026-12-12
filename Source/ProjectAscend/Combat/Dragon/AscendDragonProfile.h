#pragma once
#include "CoreMinimal.h"
#include "Combat/AscendMeleeProfile.h"
#include "Combat/Dragon/AscendDragonSkillProfile.h"
#include "AscendDragonProfile.generated.h"

class UAnimMontage;

UENUM(BlueprintType)
enum class EAscendDragonState : uint8 { Idle, Alert, Chase, Reposition, Attack, Recover, HitReact, ReturnHome, Dead, TakingOff, Flying, AirAttack, Landing, DyingAir };

USTRUCT(BlueprintType)
struct FAscendDragonAttack
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> Montage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float PlayRate = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Damage = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinRange = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxRange = 330.f;
	/** Signed target bearing relative to the character, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinAngle = -65.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxAngle = 65.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Cooldown = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Recovery = .5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Weight = 1.f;
	/** Tracking stops at this fraction of the montage, leaving a readable dodge window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="1")) float AimLockFraction = .22f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bProjectile = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAirOnly = false;
	/** Bone-driven swept sphere, in world cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName HitBone = TEXT("head");
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector HitOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float HitRadius = 55.f;
};

/** All behavior distances, pacing, animation choices and attack geometry live in this DA. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendDragonProfile : public UAscendMeleeProfile
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Element") EAscendElement Element = EAscendElement::Fire;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Element") TObjectPtr<UAscendDragonSkillProfile> TakeOffSkill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roar") FAscendDragonRoar Roar;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight") bool bEnableFlight = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="100")) float FlightHeight = 320.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="100")) float FlightSpeed = 420.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0")) float FlightMinRange = 650.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0")) float FirstFlightDelay = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0")) float FlightCooldown = 14.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="1")) float FlightDuration = 9.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="100")) float FlightAttackDistance = 750.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0")) float FlightOrbitSpeed = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="1")) float FlightTurnRate = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0",ClampMax="0.9")) float LiftOffFraction = .32f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="1")) float LandingSpeed = 180.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="1")) float LandingSearchRadius = 450.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="1")) float FlightObstacleLookAhead = 240.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0.1")) float FlightBlockedTimeout = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="1")) float LandingRetrySeconds = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight|Animation") TObjectPtr<UAnimMontage> TakeOffMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight|Animation") TObjectPtr<UAnimMontage> LandMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight|Animation") TObjectPtr<UAnimMontage> AirHitMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight|Animation") TObjectPtr<UAnimMontage> AirFallMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight|Animation") TObjectPtr<UAnimMontage> AirDeathMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float SightRange = 2300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float PeripheralAngle = 110.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float CloseAwarenessRange = 400.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float LoseSightSeconds = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float PerceptionInterval = .2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float LeashRadius = 3200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float WalkSpeed = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float TrotSpeed = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RunSpeed = 520.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RunDistance = 800.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float BackwardSpeed = 120.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float TurnRate = 110.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float AttackTurnRate = 55.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RepathInterval = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float MeleeDistance = 260.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RepositionDistance = 160.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RepositionSeconds = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RepositionChance = .45f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pacing") float AlertSeconds = .85f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pacing") float InterruptedRecovery = .4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pacing") FVector2D IdleInterval = FVector2D(4.f, 8.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pacing") float CorpseSeconds = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation") TObjectPtr<UAnimMontage> AlertMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation") TArray<TObjectPtr<UAnimMontage>> IdleMontages;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation") TObjectPtr<UAnimMontage> DeathMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attacks") TArray<FAscendDragonAttack> Attacks;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile") FName MouthBone = TEXT("jaw");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile") FVector MouthOffset = FVector::ZeroVector;
};
