#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Combat/AscendMeleeProfile.h"
#include "AscendMeleeEditorLibrary.generated.h"
class UAnimBlueprint;
class UAnimMontage;
class UNiagaraSystem;
class UAnimSequence;
class UBlendSpace;
class USkeletalMesh;
class UPhysicsAsset;
class UAscendWindMotorProfile;

UCLASS()
class PROJECTASCEND_API UAscendMeleeEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** Tune an existing locomotion graph without rebuilding or replacing its states. */
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ConfigureSmoothLocomotion(UAnimBlueprint* Blueprint, float StateBlendTime = .18f);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ConfigureSmoothMontage(UAnimMontage* Montage, float BlendInTime, float BlendOutTime);
	/** Authors one reusable directional wind window, preserving other notify classes. */
	UFUNCTION(BlueprintCallable, Category="Wind|Editor") static bool SetDirectionalWindWindow(UAnimMontage* Montage, float StartTime, float Duration,
		UAscendWindMotorProfile* MotorProfile, FVector Direction, FVector Offset, bool bWorldSpaceDirection);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool SetSkillTransitionTime(UAnimMontage* Montage, float Time);
	/** Binds locomotion-only play rate on every relaxed/combat blend-space player. */
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ConfigureSprintLocomotion(UAnimBlueprint* Blueprint);
	/** Authors rapid branching hit windows; X=start, Y=duration. Preserves unrelated notifies. */
	UFUNCTION(BlueprintCallable, Category="Fighter|Editor") static bool SetFighterSkillWindows(UAnimMontage* Montage, const TArray<FVector2D>& Windows);
	/** Builds Intro -> RushLoop -> Recovery sections; runtime decides whether to loop. */
	UFUNCTION(BlueprintCallable, Category="Fighter|Editor") static bool SetFighterRushSections(UAnimMontage* Montage, float LoopStart, float LoopEnd);
	/** Densifies fast limb motion before baking IK, keeping duration and root trajectory. */
	UFUNCTION(BlueprintCallable, Category="Fighter|Editor") static bool RefineFighterSkillFootIK(UAnimSequence* Sequence, int32 SampleRate = 120);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ScaleAttackRootTranslation(UAnimSequence* Sequence, FVector Scale);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ReplaceMontageSequence(UAnimMontage* Montage, UAnimSequence* Sequence);
	/** Same-axis retargets: restore source root trajectory without changing the target's component-space pose. */
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool RestoreAuthoredRootMotion(UAnimSequence* Sequence, UAnimSequence* Source);
	/** Removes horizontal authored travel while retaining stride and body sway. */
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool MakeLocomotionInPlace(UAnimSequence* Sequence);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ConfigureCombatLocomotion(UAnimBlueprint* Blueprint, UBlendSpace* Blend, UAnimSequence* Idle, EAscendCombatProfileStyle Style);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ConfigureCombatStateVariants(UAnimBlueprint* Blueprint, UBlendSpace* RelaxedBlend, UAnimSequence* RelaxedIdle, UAscendMeleeProfile* Profile);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool SyncFootIKTracks(UAnimSequence* Sequence);
	/** Bake hand and weapon IK targets from animated FK hands, including their moving parent. */
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool SyncHandIKTracks(UAnimSequence* Sequence);
	/** RibbonFacing represents the blade axis, so use it as the ribbon side vector. */
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static int32 FixBladeRibbonFacing(UNiagaraSystem* System);
	UFUNCTION(BlueprintPure, Category="Combat|Editor") static float GetAuthoredMovementSpeed(UAnimSequence* Sequence);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool BuildSaberBlendSpace(UBlendSpace* Blend, UAnimSequence* Idle, const TArray<UAnimSequence*>& Walk, const TArray<UAnimSequence*>& Run);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ConfigureSaberLocomotion(UAnimBlueprint* Blueprint, UBlendSpace* Blend, UAnimSequence* Idle);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor") static bool ConfigureSaberStateVariants(UAnimBlueprint* Blueprint, UBlendSpace* RelaxedBlend, UAnimSequence* RelaxedIdle, UAscendMeleeProfile* Profile);
	UFUNCTION(BlueprintPure, Category="Combat|Editor") static TArray<FAscendWeaponAttachment> GetPreviewWeaponAttachments(USkeletalMesh* Mesh);
 UFUNCTION(BlueprintCallable,Category="Combat|Editor") static bool EnsureNiagaraDirectionParameter(UNiagaraSystem* System,FName ParameterName = TEXT("User.ProjectileDirection"));
 UFUNCTION(BlueprintPure,Category="Combat|Editor") static TArray<FName> GetNiagaraUserParameterNames(UNiagaraSystem* System);
	UFUNCTION(BlueprintCallable,Category="Combat|Editor")
	static bool SetImpactFXTiming(UAnimMontage* Montage,float VFXTime,float DecalTime);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor")
	static bool SetRangedReleaseTime(UAnimMontage* Montage, float ReleaseTime);
	UFUNCTION(BlueprintCallable, Category="Combat|Editor")
	static bool BakePelvisRootMotion(UAnimSequence* Sequence);
	/** Adds a montage slot between the existing locomotion graph and its output. Editor only. */
	UFUNCTION(BlueprintCallable, Category="Melee|Editor")
	static bool EnsureMontageSlot(UAnimBlueprint* Blueprint, FName SlotName = TEXT("DefaultSlot"));
	/** Creates a tail-only Chaos Physics Asset and routes its rigid-body node after the montage slot. */
	UFUNCTION(BlueprintCallable, Category="Animation|Editor")
	static bool ConfigureChaosTailSimulation(UAnimBlueprint* Blueprint, USkeletalMesh* Mesh, UPhysicsAsset* SourcePhysicsAsset, FName TailRoot = TEXT("DEF-tail"), int32 TailBoneCount = 5);

	/** Replaces the named hit-window notify and validates its range. Editor only. */
	UFUNCTION(BlueprintCallable, Category="Melee|Editor")
	static bool SetMeleeWindow(UAnimMontage* Montage, float StartTime, float Duration);
	/** Trim the third light sequence to one button-driven strike and re-time its hit and wind windows. */
	UFUNCTION(BlueprintCallable, Category="Melee|Editor")
	static bool ConfigureSaberLightStrikeSlice(UAnimMontage* Montage, float SourceStart, float SourceEnd,
		float HitStart, float HitDuration);
	/** Replaces the one target-reposition notify on this montage. */
	UFUNCTION(BlueprintCallable, Category="Melee|Editor")
	static bool SetMeleeBlinkTime(UAnimMontage* Montage, float Time, bool bBranchingPoint = false);
	UFUNCTION(BlueprintPure, Category="Melee|Editor")
	static int32 GetMeleeBlinkNotifyCount(const UAnimMontage* Montage);

	/** Routes every montage track through the dedicated graph slot. */
	UFUNCTION(BlueprintCallable, Category="Archer|Animation")
    static bool ExtendAirborneCastHold(UAnimMontage* Montage, float HoldStart, float HoldEnd, float ExtraTime);

    UFUNCTION(BlueprintCallable, Category="Melee|Editor")
	static bool ConfigureBowDrawLoop(UAnimMontage* Montage, UAnimSequence* Loop);
    UFUNCTION(BlueprintCallable, Category="Melee|Editor")
    static bool SetMontageSlot(UAnimMontage* Montage, FName SlotName);

	UFUNCTION(BlueprintPure, Category="Melee|Editor")
	static FName GetMontageSlot(const UAnimMontage* Montage);

	UFUNCTION(BlueprintPure, Category="Melee|Editor")
	static int32 GetMeleeWindowCount(const UAnimMontage* Montage);
    /** Authored montage seconds: X=start, Y=end. Used by per-profession tuning and audits. */
    UFUNCTION(BlueprintPure, Category="Melee|Editor") static TArray<FVector2D> GetMeleeWindows(const UAnimMontage* Montage);
	/** Authors one release and a combo-open/close pair, preserving unrelated notifies. */
	UFUNCTION(BlueprintCallable, Category="Combat|Editor")
	static bool SetRangedTiming(UAnimMontage* Montage, float ReleaseTime, float ComboOpenTime, float ComboCloseTime, float BlendTime = 0.1f);
	/** Each release gets a distinct shot index, so repeated callbacks cannot duplicate a shot. */
	UFUNCTION(BlueprintCallable, Category="Combat|Editor")
	static bool SetRangedComboTiming(UAnimMontage* Montage, const TArray<float>& ReleaseTimes, float ComboOpenTime, float ComboCloseTime, float BlendTime = 0.1f);
	UFUNCTION(BlueprintPure, Category="Combat|Editor")
	static TArray<float> GetRangedReleaseTimes(const UAnimMontage* Montage);
	UFUNCTION(BlueprintPure, Category="Combat|Editor")
	static FVector GetRangedTiming(const UAnimMontage* Montage);
};
