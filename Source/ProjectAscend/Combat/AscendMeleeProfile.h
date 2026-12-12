#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendMeleeProfile.generated.h"

class UAnimMontage;
class UAscendFlyingBladeProfile;
class UAscendFighterSkillProfile;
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
	/** Matching directional dodge-to-run clips; enter at the current dodge pose after capsule travel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<TObjectPtr<UAnimMontage>> MoveRecovery;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1")) float RecoveryPlayRate = 1.5f;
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
	/** Optional authored throw/catch track. This replaces the hand-held damage sweep for this stage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flying Blade") TObjectPtr<UAscendFlyingBladeProfile> FlyingBlade;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float Damage = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float DamageMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1")) float PlayRate = 1.f;
	/** Unarmed Fighter contact bones for this stage; empty keeps the profile's two hand boxes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HitDetection") TArray<FName> DamageBones;
	/** Montage seconds before dodge cancellation is allowed; -1 preserves the style's default policy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cancel", meta=(ClampMin="-1")) float DodgeCancelTime = -1.f;
	/** Original montage seconds; -1 opens immediately after the final melee damage notify. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo", meta=(ClampMin="-1")) float ComboTransitionTime = -1.f;
	/** Montage seconds at which movement may end recovery; -1 disables it. Never skips damage or a buffered attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recovery", meta=(ClampMin="-1")) float MovementRecoveryTime = -1.f;
	/** Real-time blend to locomotion when movement ends recovery. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recovery", meta=(ClampMin="0.02")) float MovementRecoveryBlendTime = .12f;
	/** Minimum live movement input after input modifiers; ignores stick noise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recovery", meta=(ClampMin="0.01", ClampMax="1")) float MovementRecoveryInputThreshold = .15f;
	/** Scales this stage's camera shake and gamepad rumble; finishers usually read better above 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback", meta=(ClampMin="0")) float HitFeedbackScale = 1.f;
	/** At the authored reposition notify, place this stage behind the player's current lock target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Reposition") bool bBlinkBehindLockedTarget = false;
	/** Horizontal distance from the target centre after the blink. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Reposition", meta=(EditCondition="bBlinkBehindLockedTarget", ClampMin="50", UIMax="300")) float BlinkBehindDistance = 110.f;
	/** A stale or distant lock cannot pull the character across the level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Reposition", meta=(EditCondition="bBlinkBehindLockedTarget", ClampMin="100", UIMax="3000")) float BlinkMaxTargetRange = 1200.f;
};

/** A ranged combo stage. Shot defaults stay on the profile unless this stage overrides them. */
USTRUCT(BlueprintType)
struct FAscendBowVolley
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bEnabled = false;
    /** Forward distance to the common endpoint. Arrows continue forward after this point. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1", Units="cm")) float ConvergenceDistance = 1000.f;
    /** Peak lateral distance of each side arrow from the aim line. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", Units="cm")) float SideSpread = 140.f;
    /** Peak height of the middle arrow above the aim line. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", Units="cm")) float CenterLift = 90.f;
};

USTRUCT(BlueprintType)
struct FAscendRangedComboStage
{
	GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FAscendBowVolley BezierVolley;
    /** Optional projectile presentation for this stage, independent of the attack stats. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAscendProjectileProfile> ProjectileProfileOverride;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAnimMontage> Montage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1")) float PlayRate = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float DamageMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bOverrideShot = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(EditCondition="bOverrideShot", EditConditionHides)) FAscendRangedAttack Shot;
};

/** Authored per skeleton. Hit timing lives on montage notify states. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendMeleeProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fighter|Skills") TObjectPtr<UAscendFighterSkillProfile> FighterSkill1;
	/** Saber RT: opener, spin entry, mash-maintained loop, recovery. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Saber|Skills") TObjectPtr<UAscendFighterSkillProfile> SaberSkill1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Saber|Skills") TObjectPtr<UAscendFighterSkillProfile> SaberSkill2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Saber|Skills") TObjectPtr<UAscendFighterSkillProfile> SaberUltimate;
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
	/** Authored start/stop and stance-transition clips only; does not slow movement input. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States", meta=(ClampMin="0.1")) float LocomotionTransitionPlayRate = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Locomotion|States", meta=(ClampMin="0.01")) float CombatPoseBlendTime = .12f;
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
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer|Combo") TArray<FAscendRangedComboStage> RangedLightStages;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer|Combo") TArray<FAscendRangedComboStage> RangedHeavyStages;
    UPROPERTY(EditAnywhere, Category="Archer|Charge") TObjectPtr<UAnimMontage> BowDrawMontage;
    UPROPERTY(EditAnywhere, Category="Archer|Charge") TObjectPtr<UAnimMontage> BowReleaseMontage;
    /** Arrowhead position relative to the animated bow grip, in cm. */
    UPROPERTY(EditAnywhere, Category="Archer|Water Charge") FVector WaterChargeTipOffset = FVector(25,0,0);
    UPROPERTY(EditAnywhere, Category="Archer|Water Charge", meta=(ClampMin="10", Units="cm", DisplayName="Water Stream Spawn Diameter")) float WaterChargeDiameterCm = 170.f;
    UPROPERTY(EditAnywhere, Category="Archer|Water Charge", meta=(ClampMin="3", ClampMax="4")) int32 WaterChargeParticleCount = 4;
    UPROPERTY(EditAnywhere, Category="Archer|Charge", meta=(ClampMin="0.1")) float BowFullDrawSeconds = 1.2f;
    /** Gamepad rumble rises with draw progress and holds this intensity at full draw. Zero disables it. */
    UPROPERTY(EditAnywhere, Category="Archer|Charge", meta=(ClampMin="0", ClampMax="1")) float BowFullDrawRumble = .35f;
    UPROPERTY(EditAnywhere, Category="Archer|Charge", meta=(ClampMin="0.0")) float BowQuickTapSeconds = .18f;
	/** Compatibility fallback, used only when the corresponding stage array is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, AdvancedDisplay, Category="Archer|Legacy") TArray<TObjectPtr<UAnimMontage>> RangedLightMontages;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, AdvancedDisplay, Category="Archer|Legacy") TObjectPtr<UAnimMontage> RangedHeavyMontage;
	UFUNCTION(BlueprintPure, Category="Archer|Combo") int32 GetRangedStageCount(bool bHeavy) const;
	UFUNCTION(BlueprintPure, Category="Archer|Combo") FAscendRangedComboStage GetRangedStage(bool bHeavy, int32 Index) const;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(ClampMin="0.05")) float RangedInputBufferDuration = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(ClampMin="0")) float RangedComboResetDelay = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") EAscendCombatProfileStyle CombatStyle = EAscendCombatProfileStyle::Saber;
	/** Explicit blade opt-in. Fists, arrows and wind volumes never cut foliage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Foliage") bool bCanCutFoliage = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(EditCondition="CombatStyle == EAscendCombatProfileStyle::Archer", EditConditionHides)) FAscendRangedAttack RangedLightAttack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(EditCondition="CombatStyle == EAscendCombatProfileStyle::Archer", EditConditionHides)) FAscendRangedAttack RangedHeavyAttack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archer", meta=(EditCondition="CombatStyle == EAscendCombatProfileStyle::Archer", EditConditionHides)) FAscendRangedAttack EnemyRangedAttack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FAscendMeleeAttack> LightAttacks;
	/** Optional extra button-gated strikes within light ordinal three. Empty keeps its original single stage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo") TArray<FAscendMeleeAttack> LightThirdFollowUps;
	/** Heavy-only, one-press-per-stage branch after light ordinal four. Empty keeps normal wrapping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo") TArray<FAscendMeleeAttack> LightFourthHeavyFollowUps;
	/** Final light is a heavy-branch exit: excess light presses do not wrap or erase buffered heavy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo") bool bPrioritizeLightFourthHeavyFollowUp = true;
	/** Heavy branch remains available this long after fourth-light natural completion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo", meta=(ClampMin="0")) float LightFourthHeavyInputGrace = 1.2f;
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
	/** Share the next stage number between light and heavy attacks. The latest buffered press
	 * chooses its kind, e.g. light 1 -> heavy 2 -> light 3. Disabled keeps separate chains. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo") bool bAllowMixedCombos = false;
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
	/** Feed the equipped blade into the owner's Ninja canvas while Fire is selected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Ninja") bool bFireWeaponNinjaTrace = false;
	/** One Ninja trace point per weapon socket, up to 24 distinct valid names. Empty disables input. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Ninja") TArray<FName> WeaponNinjaSockets;
	/** Legacy serialized count; socket positions now determine the trace points. */
	UPROPERTY() int32 WeaponNinjaSamples = 12;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon") FVector BladeBaseOffset = FVector(10,0,0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon") FRotator BladeRotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FTransform WeaponOffset = FTransform(FRotator(0, 0, 90), FVector(0, 0, 0));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="10")) float BladeLength = 95.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) float HitHalfWidth = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UMaterialInterface> SwordMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UMaterialInterface> TrailMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor TrailColor = FLinearColor(0.15f, 0.65f, 1.f, 1.f);
};
