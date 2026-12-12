#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayTagContainer.h"
#include "AscendMeleeProfile.h"
#include "Roguelike/AscendBuildTypes.h"
#include "AscendMeleeCombatComponent.generated.h"

class AAscendCharacterBase;
class UAscendMeleeAbility;
class UBoxComponent;
class UProceduralMeshComponent;
class UAnimNotifyState;
class UAnimSequenceBase;
class UFluidNinjaCppComponent;

USTRUCT(BlueprintType)
struct FAscendComboHUDRoute
{
    GENERATED_BODY()
    /** Full valid route: 0 = X, 1 = Y. Accepted prefix is highlighted. */
    UPROPERTY(BlueprintReadOnly) TArray<uint8> Inputs;
    UPROPERTY(BlueprintReadOnly) int32 AcceptedCount = 0;
};

USTRUCT(BlueprintType)
struct FAscendComboHUDState
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) TArray<FAscendComboHUDRoute> Routes;
    UPROPERTY(BlueprintReadOnly) bool bCombatActive = false;
};

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendMeleeCombatComponent : public UActorComponent
{
	friend class UAscendCombatHUDData; // Read-only HUD eligibility follows the actual skill validation.
	friend class AAscendElementalDragon;
	friend class AAscendElementalEmissary;
	GENERATED_BODY()
public:
	UAscendMeleeCombatComponent();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Melee") TObjectPtr<UAscendMeleeProfile> Profile;
	USceneComponent* GetWeaponVisual() const { return WeaponVisual.Get(); }
	bool CanCutFoliage() const;
	UFUNCTION(BlueprintPure, Category="Weapon|Ninja") int32 GetWeaponNinjaSampleCount() const { return WeaponNinjaPoints.Num(); }
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Melee") bool bDrawHitBoxes = false;
	UFUNCTION(BlueprintCallable, Category="Melee") bool RequestAttack(bool bHeavy = false);
	UFUNCTION(BlueprintPure, Category="Melee|Combo") FAscendComboHUDState GetComboHUDState() const;
	UFUNCTION(BlueprintCallable, Category="Fighter|Skill") bool RequestFighterSkill();
	UFUNCTION(BlueprintCallable, Category="Combat|Skill") bool RequestPrimaryMeleeSkill();
	/** Skill number within the combat style: 1 primary, 2 secondary, 3 ultimate. */
	UFUNCTION(BlueprintCallable, Category="Combat|Skill") bool RequestMeleeSkill(int32 SkillSlot);
	UFUNCTION(BlueprintPure, Category="Combat|Skill") UAscendFighterSkillProfile* GetMeleeSkillProfile(int32 SkillSlot) const;
	UFUNCTION(BlueprintPure, Category="Combat|Skill") int32 GetMeleeSkillSlotForInputTag(FGameplayTag InputTag) const;
#if !UE_BUILD_SHIPPING
    void GMClearSkillCooldowns() { SkillReadyTimes.Reset(); }
#endif
	UFUNCTION(BlueprintPure, Category="Combat|Skill") float GetMeleeSkillCooldownRemaining(int32 SkillSlot) const;
	/** Reduces the remaining cooldown only; never changes authored DA cooldowns. */
	void ReduceSkillCooldown(int32 SkillSlot, float Seconds);
	UFUNCTION(BlueprintPure, Category="Combat|Skill") int32 GetActiveMeleeSkillSlot() const { return ActiveMeleeSkillSlot; }
	UFUNCTION(BlueprintPure, Category="Combat|Skill") UAscendFighterSkillProfile* GetPrimaryMeleeSkillProfile() const;
	UFUNCTION(BlueprintPure, Category="Combat|Skill") bool IsPrimaryMeleeSkillActive() const { return ActiveFighterSkill != nullptr; }
	UFUNCTION(BlueprintPure, Category="Combat|Skill") int32 GetPrimaryMeleeSkillStage() const { return FighterSkillStage; }
	UFUNCTION(BlueprintPure, Category="Fighter|Skill") bool IsFighterSkillActive() const { return ActiveFighterSkill != nullptr; }
	/** Zero-based stage, -1 outside the skill. */
	UFUNCTION(BlueprintPure, Category="Fighter|Skill") int32 GetFighterSkillStage() const { return FighterSkillStage; }
	UFUNCTION(BlueprintPure, Category="Fighter|Skill") AAscendCharacterBase* GetFighterRushTarget() const;
	/** Called by CharacterMovement before pose/root-motion extraction, never by the damage tick. */
	void UpdateFighterRushTargeting(float DeltaTime);
	FVector SteerFighterRushRootMotion(const FVector& AuthoredDelta, float DeltaTime) const;
	bool CanInterruptForDodge() const;
	bool CanStartWeaponScroll(const class UAscendMagicScrollDefinition* Scroll) const;
	bool RequestWeaponScroll(class UAscendMagicScrollDefinition* Scroll);
	/** Called with this frame's actual input before CharacterMovement constrains it. */
	bool TryRecoverFromMovement(const FVector& Input);
	bool AcceptsMeleeMontageInstance(const UAnimSequenceBase* Animation, int32 InstanceID) const;
	void AdvancePrimarySkillFromNotify(const UAnimSequenceBase* Animation, int32 InstanceID);
	UFUNCTION(BlueprintPure, Category="Melee") bool IsAttacking() const { return ActiveAbility.IsValid(); }
	bool IsAttackMovementLocked() const { return bAttackMovementLocked; }
	bool IsHeavyAttacking() const { return IsAttacking() && bHeavyRequested; }
	UFUNCTION(BlueprintPure, Category="Melee") bool IsDamageWindowOpen() const { return WindowToken.IsValid(); }
	UFUNCTION(BlueprintPure, Category="Melee") int32 GetHitCount() const { return HitActors.Num(); }
	UFUNCTION(BlueprintPure, Category="Melee|Flying Blade") bool IsBladeInFlight() const { return bBladeInFlight; }
	UFUNCTION(BlueprintPure, Category="Melee|Flying Blade") FVector GetFlyingBladeLocation() const;
	UFUNCTION(BlueprintPure, Category="Melee|Flying Blade") int32 GetFlyingBladeDamageTickCount() const { return FlyingBladeDamageTickCount; }
	UFUNCTION(BlueprintCallable, Category="Melee") void CancelAttack();
	/** Pausing a modal must not cancel a pose, but must not release an old queued attack afterward. */
	void ClearBufferedAttackInput();
	/** Drops buffered input and combo progress when an external montage replaced the swing. */
	void HandleAttackInterrupted();
	bool StartAttack(UAscendMeleeAbility* Ability, FAscendMeleeAttack& OutAttack);
	void FinishAttack(UAscendMeleeAbility* Ability, bool bCancelled);
	void BeginDamageWindow(const UAnimNotifyState* Token);
	void EndDamageWindow(const UAnimNotifyState* Token);
	/** Called by the montage notify; succeeds only for the configured active heavy finisher. */
	bool BlinkBehindLockedTarget(const UAnimSequenceBase* Animation);
	bool AcceptsDamageNotify(const UAnimSequenceBase* Animation) const;
	static bool AreHostile(const AActor* Source, const AActor* Target);
	// Same geometry routine is used by runtime and collision regression tests.
	static void SweepBlade(UWorld* World, const FTransform& From, const FTransform& To,
		const FVector& HalfExtent, AActor* Source, TArray<FHitResult>& OutHits);
private:
	friend class FAscendCharacterRewardIntegrationTest;
	FAscendBuildHit MakeBuildHit(AActor* Target, const FVector& Point, float HealthBefore) const;
	void PublishBuildHit(FAscendBuildHit Hit, float HealthAfter);
	uint64 BuildAttackSerial = 0;
	uint64 BuildWindowSerial = 0;
	friend class AAscendCharacterBase;
	friend class AAscendEnemyCharacter;
	friend class AAscendSlimeCharacter;
	friend class FAscendSlimeHitRoutingTest;
	friend class FAscendMeleeSweepTest;
	friend class FAscendCombatFeedbackTest;
	friend class FAscendFighterProfileTest;
	friend class FAscendFighter3CTest;
	friend class FAscendSaberMixedComboTest;
	friend class FAscendMeleeRecoveryTest;
	friend class FAscendFlyingBladeTest;
	friend class FAscendFighterRushTest;
	friend class FAscendSaberSpinTest;
	friend class FAscendSaberSkillSlotsTest;
	friend class FAscendSaberWeaponNinjaTest;
	friend class FAscendSaberAreaWindTest;
	friend class FAscendFighterRushTrackingTest;
	friend class FAscendElementFoundationTest;
	friend class FAscendFoliageCutTest;
	friend class FAscendFoliageCutIsolationTest;
	UFUNCTION(Server, Reliable) void ServerRequestFighterSkill();
	UFUNCTION(Server, Reliable) void ServerRequestPrimaryMeleeSkill();
	UFUNCTION(Server, Reliable) void ServerRequestMeleeSkill(int32 SkillSlot);
	bool CanAffordMeleeSkill(const UAscendFighterSkillProfile* Skill) const;
	AAscendCharacterBase* FindMeleeSkillTarget(const UAscendFighterSkillProfile* Skill) const;
	bool GetSkillBlinkDestination(const UAscendFighterSkillProfile* Skill, const AAscendCharacterBase* Target,
		FVector& OutLocation, FRotator& OutRotation) const;
	bool BlinkToMeleeSkillTarget();
	bool ActivateMeleeAbility();
	bool StartFighterSkill(UAscendMeleeAbility* Ability, FAscendMeleeAttack& OutAttack);
	void AdvanceFighterSkill(int32 Stage);
	void UpdateFighterSkill();
	bool CanAffordFighterRushPunch() const;
	bool TryPayFighterRushPunch();
	void RecordFighterRushPress();
	void ClearFighterSkill();
	void ReleaseSkillFlight();
	void TraceSkillArea();
	void ApplyMeleeHits(const TArray<FHitResult>& Hits, const FVector& TraceOrigin);
	void UpdateFlyingBlade();
	void UpdateFlyingBladePush(float DeltaTime);
	void ResetFlyingBlade();
	bool ApplyFlyingBladeHits(const TArray<FHitResult>& Hits, const FVector& TraceOrigin, float SampleTime);
	bool bBladeInFlight = false;
	float LastFlyingBladeTime = -1.f;
	FTransform PreviousFlyingBladeHand = FTransform::Identity;
	TMap<TWeakObjectPtr<AActor>, float> FlyingBladeNextDamageAt;
	TSet<TWeakObjectPtr<AActor>> FlyingBladeDamagedTargets;
	struct FFlyingBladePush { FVector Direction=FVector::ZeroVector; float Remaining=0.f; };
	TMap<TWeakObjectPtr<AActor>, FFlyingBladePush> FlyingBladePushes;
	int32 FlyingBladeDamageTickCount = 0;
	void UpdateSkillAreaWind(float DeltaTime);
	void StopSkillAreaWind();
	void ApplySkillFinisherPush(AAscendCharacterBase* Target);
	UPROPERTY(Transient) TObjectPtr<class UAscendWindMotorComponent> SkillWindMotor;
	TMap<TWeakObjectPtr<AAscendCharacterBase>, FVector> SkillPullVelocities;
	bool IsFighterRushTargetValid(const AAscendCharacterBase* Target) const;
	AAscendCharacterBase* FindFighterRushTarget() const;
	float GetFighterRushTrackingRate() const;
	TWeakObjectPtr<AAscendCharacterBase> FighterRushTarget;
	UPROPERTY(Transient) TObjectPtr<UAscendFighterSkillProfile> ActiveFighterSkill;
	UPROPERTY(Transient) TObjectPtr<class UAscendMagicScrollDefinition> ActiveWeaponScroll;
	int32 ScrollContactPulse = 0;
	float NextScrollContactPosition = 0.f;
	UPROPERTY(Transient) TObjectPtr<UAscendFighterSkillProfile> RequestedMeleeSkill;
	TWeakObjectPtr<AAscendCharacterBase> RequestedSkillTarget;
	TWeakObjectPtr<AAscendCharacterBase> SkillBlinkTarget;
	TMap<TWeakObjectPtr<UAscendFighterSkillProfile>, double> SkillReadyTimes;
	int32 RequestedMeleeSkillSlot = 0;
	int32 ActiveMeleeSkillSlot = 0;
	bool bSkillBlinkSucceeded = false;
	bool bFighterSkillRequested = false;
	int32 FighterSkillStage = -1;
	int32 RushPressCount = 0;
	double LastRushPress = -100.0;
	double RushEnteredAt = -100.0;
	bool bRushExitRequested = false;
	bool bSkillOwnsFlight = false;
	void LockAttackMovement();
	void UnlockAttackMovement();
	void RestoreAttackRootMotion();
	bool bAttackMovementLocked = false;
	uint8 MovementModeBeforeAttack = 0;
	uint8 CustomMovementModeBeforeAttack = 0;
	UFUNCTION(Server, Reliable) void ServerRequestAttack(bool bHeavy);
	void CreateWeapon();
	/** Damage boxes of one frame: the weapon/lead hand always, the off hand when the profile has one. */
	using FAscendDamageBoxTransforms = TArray<FTransform, TInlineAllocator<2>>;
	void GetDamageBoxTransforms(FAscendDamageBoxTransforms& OutTransforms) const;
	/** Box centre for one bone, or identity when the bone is missing from the mesh. */
	FTransform GetDamageBoxTransformForBone(FName Bone) const;
	bool HasOffhandBox() const;
	/** Primary box: the weapon visual for Saber, the lead hand for unarmed styles. */
	FTransform GetBladeTransform() const;
	void TraceBlade(const FTransform& From, const FTransform& To);
	/** Sweeps every box that existed last frame against where it is now. */
	void TraceDamageBoxes(const FAscendDamageBoxTransforms& From, const FAscendDamageBoxTransforms& To);
	void UpdateTrail(float DeltaTime);
	void TryAdvanceCombo();
	/** Stage list for the running chain: heavy stages when heavy, light stages otherwise. */
	int32 GetComboStageCount(bool bHeavy) const;
	const FAscendMeleeAttack& GetComboStage(bool bHeavy, int32 Stage) const;
	int32 GetNextComboStageIndex(bool bHeavy) const;
	const FAscendMeleeAttack& GetNextComboAttack(bool bHeavy, int32 Stage) const;
	void AdvanceComboIndex(bool bHeavy, int32 Stage);
	bool UsesLightFourthHeavyBranch(bool bHeavy) const;
	float GetComboTransitionTime() const;
	/** World seconds at which the current stage's combo window opens; now when unknown. */
	double GetComboWindowOpenTime() const;
	/** Confirmed-hit feedback. Only the finisher stage plays its own impulse, once per window. */
	void PlayHitLandedFeedback(const FVector& ImpactPoint, float TargetScale = 1.f);
	/** Draws the hit box, reach and magnet range when ascend.Combat.Debug is on. */
	void DrawCombatDebug();
	/** Throttles the debug heartbeat log to one line a second. */
	double DebugHeartbeatTime = -100.0;
	uint64 DebugHeartbeatFrame = 0;
	TWeakObjectPtr<AAscendCharacterBase> Character;
	TWeakObjectPtr<UAscendMeleeAbility> ActiveAbility;
	/** Attacks that actually started in the current chain; drives the local combo prompt. */
	TArray<uint8> ComboHUDPlayedInputs;
	TWeakObjectPtr<const UAnimNotifyState> WindowToken;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	FGameplayAbilitySpecHandle AbilityHandle;
	FAscendMeleeAttack CurrentAttack;
	/** Where every damage box was last frame, so a swing sweeps instead of teleporting. */
	FAscendDamageBoxTransforms PreviousDamageBoxes;
	bool bHeavyRequested = false;
	/** One buffered follow-up; later presses replace its kind without skipping a stage. */
	bool bQueuedFollowUp = false;
	bool bQueuedHeavy = false;
	/** Kind of the last played stage; profiles with separate chains reset when it changes. */
	bool bLastAttackWasHeavy = false;
	/** True while the active stage is the selected chain's final one. */
	bool bCurrentAttackIsFinisher = false;
	/** Set once the finisher impulse played for the current damage window. */
	bool bFinisherFeedbackPlayed = false;
	bool bAttackRootMotionSuppressed = false;
	double QueuedFollowUpExpiresAt = -100.0;
	int32 ComboIndex = 0;
	/** Index of the next authored follow-up within the third light ordinal. */
	int32 LightThirdFollowUpIndex = 0;
	/** Next heavy branch stage; INDEX_NONE until light ordinal four is played. */
	int32 LightFourthHeavyFollowUpIndex = INDEX_NONE;
	double LastAttackEnd = -100.0;
	FTimerHandle QueuedAttackTimer;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Sword;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> WeaponVisual;
	void BindWeaponNinjaCanvas();
	void GatherWeaponNinjaInputs(float DeltaTime);
	TWeakObjectPtr<UFluidNinjaCppComponent> WeaponNinjaCanvas;
	TArray<FVector> WeaponNinjaPoints;
	TArray<FName> WeaponNinjaPreviousSockets;
	TWeakObjectPtr<USceneComponent> WeaponNinjaPreviousWeapon;
	TSet<FName> WeaponNinjaMissingSockets;
	FVector WeaponNinjaPreviousOwnerLocation = FVector::ZeroVector;
	double WeaponNinjaLastSampleTime = -1.;
	int32 WeaponNinjaGeneration = 0;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Trail;
	UPROPERTY(Transient) TObjectPtr<UBoxComponent> HitBox;
	struct FTrailSample { FVector Base, Tip; float Age; };
	TArray<FTrailSample> TrailSamples;
};
