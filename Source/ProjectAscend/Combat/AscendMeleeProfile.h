#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendMeleeProfile.generated.h"

class UAnimMontage;
class UAscendImpactFXProfile;
class UAscendMaterialController;
class UAscendProjectileProfile;
class UMaterialInterface;
class UStaticMesh;
class USkeletalMesh;
class UAnimInstance;
class UAnimSequence;

/** Direction order: back, back-left, left, front-left, front, front-right, right, back-right, back. */
USTRUCT(BlueprintType)
struct FAscendSaberMovementClips
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<TObjectPtr<UAnimSequence>> WalkStart;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<TObjectPtr<UAnimSequence>> WalkStop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<TObjectPtr<UAnimSequence>> RunStart;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<TObjectPtr<UAnimSequence>> RunStop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAnimSequence> JumpStart;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAnimSequence> JumpLoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAnimSequence> JumpEnd;
};

USTRUCT(BlueprintType)
struct FAscendWeaponAttachment
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UStaticMesh> StaticMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<USkeletalMesh> SkeletalMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Bone = TEXT("hand_r");
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FTransform Offset = FTransform::Identity;
};

UENUM(BlueprintType)
enum class EAscendCombatProfileStyle : uint8
{
	Saber,
	Archer,
	/** Unarmed melee: shares the melee component and combo chains, without a weapon mesh. */
	Fighter
};

/** Dodge clips, ordered like FAscendSaberMovementClips: back, back-left, left, front-left,
 *  front, front-right, right, back-right, (back). The optional ninth entry repeats back. */
USTRUCT(BlueprintType)
struct FAscendDodgeClips
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<TObjectPtr<UAnimMontage>> Directional;
	/** Played when the dodge flows straight into a run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAnimMontage> ToRun;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1")) float PlayRate = 1.f;
	/** Montage blend-in; a short blend keeps the dodge responsive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float BlendInTime = .05f;
	/** Displacement speed override. Above zero it replaces the controller default so a character
	 *  with a dodge animation can match that animation's authored pacing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float Speed = 0.f;
	/** Displacement duration override; zero keeps the controller default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float Duration = 0.f;
};

USTRUCT(BlueprintType)
struct FAscendRangedAttack
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAscendProjectileProfile> ProjectileProfile;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float Damage = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float ProjectileSpeed = 2600.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float ProjectileRadius = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bPierceEnemies = false;
};

USTRUCT(BlueprintType)
struct FAscendMeleeAttack
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAnimMontage> Montage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float Damage = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float DamageMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1")) float PlayRate = 1.f;
	/** Original montage seconds; -1 opens immediately after the final melee damage notify. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo", meta=(ClampMin="-1")) float ComboTransitionTime = -1.f;
	/** Scales this stage's camera shake and gamepad rumble; finishers usually read better above 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback", meta=(ClampMin="0")) float HitFeedbackScale = 1.f;
};

/** Authored per skeleton. Hit timing lives on montage notify states. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendMeleeProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	/** True for styles that fight through the shared melee component instead of projectiles. */
	UFUNCTION(BlueprintPure, Category="Combat")
	static bool IsMeleeStyle(EAscendCombatProfileStyle Style)
	{
		return Style == EAscendCombatProfileStyle::Saber || Style == EAscendCombatProfileStyle::Fighter;
	}
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion") TSubclassOf<UAnimInstance> LocomotionAnimClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") FAscendSaberMovementClips RelaxedMovement;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") FAscendSaberMovementClips CombatMovement;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") TObjectPtr<UAnimSequence> IdleToCombat;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") TObjectPtr<UAnimSequence> CombatToIdle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") TObjectPtr<UAnimSequence> WalkToCombat;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") TObjectPtr<UAnimSequence> CombatToWalk;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") TObjectPtr<UAnimSequence> RunToCombat;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") TObjectPtr<UAnimSequence> CombatToRun;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States") bool bAlwaysCombatPose = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States", meta=(ClampMin="0")) float CombatPoseDuration = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States", meta=(ClampMin="0.01")) float LocomotionTransitionBlendTime = .12f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States", meta=(ClampMin="1")) float WalkRunThreshold = 350.f;
	/** Directional dodge montages; empty keeps a dodge that is movement only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|Dodge") FAscendDodgeClips Dodge;
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="HitReaction") TObjectPtr<UAscendImpactFXProfile> HitFXProfile;
	/**
	 * MaterialController played on this character while a hit reaction runs. It is reapplied on
	 * every reaction, so one DA per profile is enough; the hit montage's own length decides how
	 * long the visual lasts, and `Duration` on the DA is its own timeline. Leave empty for a
	 * character that only reacts in animation and FX.
	 */
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="HitReaction") TObjectPtr<class UAscendMaterialController> HitReactionMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HitReaction") TObjectPtr<UAnimMontage> HitFrontMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HitReaction") TObjectPtr<UAnimMontage> HitBackMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HitReaction") TObjectPtr<UAnimMontage> HitLeftMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HitReaction") TObjectPtr<UAnimMontage> HitRightMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HitReaction", meta=(ClampMin="0")) float HitReactionMinInterval = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HitReaction", meta=(ClampMin="0.1")) float HitReactionPlayRate = 1.f;
	/** Multiplies the character's GAS AttackSpeed. 1 = original speed, 2 = twice as fast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat", meta=(ClampMin="0.1", UIMin="0.1", UIMax="5.0")) float AttackSpeedMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer") TArray<TObjectPtr<UAnimMontage>> RangedLightMontages;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer") TObjectPtr<UAnimMontage> RangedHeavyMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(ClampMin="0.05")) float RangedInputBufferDuration = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(ClampMin="0")) float RangedComboResetDelay = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") EAscendCombatProfileStyle CombatStyle = EAscendCombatProfileStyle::Saber;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(EditCondition="CombatStyle == EAscendCombatProfileStyle::Archer", EditConditionHides)) FAscendRangedAttack RangedLightAttack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(EditCondition="CombatStyle == EAscendCombatProfileStyle::Archer", EditConditionHides)) FAscendRangedAttack RangedHeavyAttack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(EditCondition="CombatStyle == EAscendCombatProfileStyle::Archer", EditConditionHides)) FAscendRangedAttack EnemyRangedAttack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FAscendMeleeAttack> LightAttacks;
	/** Melee magnetism: a fresh swing dashes the character to a standoff in front of the target
	 *  when it is inside this range, so a short-reach attack still connects. 0 disables it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat", meta=(ClampMin="0", UIMax="800")) float MeleeMagnetRange = 0.f;
	/** Half-angle of the magnet cone used when no target is locked, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat", meta=(ClampMin="1", ClampMax="180")) float MeleeMagnetHalfAngle = 60.f;
	/** How far in front of the target the dash stops, in cm. Keep it inside the attack's reach. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat", meta=(ClampMin="0")) float MeleeMagnetStopDistance = 110.f;
	/** Dash length in seconds. Shorter than the dodge so the swing lands as the dash arrives. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat", meta=(ClampMin="0.02", UIMax="0.5")) float MeleeMagnetDashDuration = .12f;
	/** Melee attack input buffer: how long a buffered press stays valid once its window is open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo", meta=(ClampMin="0.05")) float MeleeInputBufferDuration = 0.65f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo", meta=(ClampMin="0")) float MeleeComboResetDelay = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FAscendMeleeAttack HeavyAttack;
	/** When set, the heavy attack becomes a combo chain that shares the light attack's
	 *  buffering and window logic. The final stage is the finisher. Empty keeps HeavyAttack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FAscendMeleeAttack> HeavyAttacks;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName WeaponBone = TEXT("hand_r");
	/**
	 * Second damage volume for unarmed styles that punch with both fists: the same box is swept on
	 * this bone as well (hand_l for the Fighter). NAME_None keeps the profile single-handed, which is
	 * what weapon styles want.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") FName OffhandBone = NAME_None;
	/** First attachment is the blade source for Saber; remaining entries are accessories. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon") TArray<FAscendWeaponAttachment> WeaponAttachments;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon") FVector BladeBaseOffset = FVector(10,0,0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon") FRotator BladeRotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FTransform WeaponOffset = FTransform(FRotator(0, 0, 90), FVector(0, 0, 0));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="10")) float BladeLength = 95.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float HitHalfWidth = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UMaterialInterface> SwordMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UMaterialInterface> TrailMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor TrailColor = FLinearColor(0.15f, 0.65f, 1.f, 1.f);
};
