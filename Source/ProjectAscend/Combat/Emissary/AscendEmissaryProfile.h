#pragma once
#include "Combat/AscendMeleeProfile.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendEmissaryProfile.generated.h"

UENUM(BlueprintType)
enum class EAscendEmissaryState : uint8 { Idle, Alert, Chase, Reposition, MeleeAttack, SpellWindup, SpellCast, Recover, HitReact, ReturnHome, Dead };

USTRUCT(BlueprintType)
struct FAscendEmissaryAttack
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimMontage> Montage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bSpell = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float PlayRate = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float MinRange = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float MaxRange = 230.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Cooldown = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Recovery = .6f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Weight = 1.f;
	/** Stop aiming before the first hit or release; montage seconds, follows attack speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float AimLockTime = .45f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float MeleeDamage = 16.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName HitBone = TEXT("Hand_R");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float HitRadius = 48.f;
	/** Damage, speed, radius and future VFX are the existing combat/projectile DA schema. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FAscendRangedAttack Shot;
	/** One fan per release Notify; repeat release indices author a timed burst. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1",ClampMax="8")) int32 FanCount = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0",ClampMax="120")) float FanAngle = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName CastBone = TEXT("Hand_R");
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector CastOffset = FVector::ZeroVector;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendEmissaryProfile : public UAscendMeleeProfile
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Element") EAscendElement Element = EAscendElement::Earth;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Actions") TArray<FAscendEmissaryAttack> Attacks;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Actions") TObjectPtr<UAnimMontage> AlertMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Actions") TObjectPtr<UAnimMontage> IdleMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Actions") TObjectPtr<UAnimMontage> DeathMontage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float SightRange = 1900.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float CloseAwareness = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float SightHalfAngle = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float LoseSightSeconds = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perception") float LeashRadius = 2600.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float WalkSpeed = 160.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RunSpeed = 320.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RunDistance = 950.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float PreferredRange = 650.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float MeleeRange = 235.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float TurnRate = 140.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float AttackTurnRate = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RepathInterval = .3f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RepositionDistance = 180.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement") float RepositionChance = .55f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pacing") float InterruptedRecovery = .45f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pacing") FVector2D IdleInterval = FVector2D(5,9);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pacing") float CorpseSeconds = 10.f;
};
