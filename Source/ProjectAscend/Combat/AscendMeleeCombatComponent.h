#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "AscendMeleeProfile.h"
#include "AscendMeleeCombatComponent.generated.h"

class AAscendCharacterBase;
class UAscendMeleeAbility;
class UBoxComponent;
class UProceduralMeshComponent;
class UAnimNotifyState;
class UAnimSequenceBase;

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendMeleeCombatComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UAscendMeleeCombatComponent();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Melee") TObjectPtr<UAscendMeleeProfile> Profile;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Melee") bool bDrawHitBoxes = false;
	UFUNCTION(BlueprintCallable, Category="Melee") bool RequestAttack(bool bHeavy = false);
	UFUNCTION(BlueprintPure, Category="Melee") bool IsAttacking() const { return ActiveAbility.IsValid(); }
	bool IsAttackMovementLocked() const { return bAttackMovementLocked; }
	bool IsHeavyAttacking() const { return IsAttacking() && bHeavyRequested; }
	UFUNCTION(BlueprintPure, Category="Melee") bool IsDamageWindowOpen() const { return WindowToken.IsValid(); }
	UFUNCTION(BlueprintPure, Category="Melee") int32 GetHitCount() const { return HitActors.Num(); }
	UFUNCTION(BlueprintCallable, Category="Melee") void CancelAttack();
	/** Drops buffered input and combo progress when an external montage replaced the swing. */
	void HandleAttackInterrupted();
	bool StartAttack(UAscendMeleeAbility* Ability, FAscendMeleeAttack& OutAttack);
	void FinishAttack(UAscendMeleeAbility* Ability, bool bCancelled);
	void BeginDamageWindow(const UAnimNotifyState* Token);
	void EndDamageWindow(const UAnimNotifyState* Token);
	bool AcceptsDamageNotify(const UAnimSequenceBase* Animation) const;
	static bool AreHostile(const AActor* Source, const AActor* Target);
	// Same geometry routine is used by runtime and collision regression tests.
	static void SweepBlade(UWorld* World, const FTransform& From, const FTransform& To,
		const FVector& HalfExtent, AActor* Source, TArray<FHitResult>& OutHits);
private:
	friend class AAscendCharacterBase;
	friend class AAscendEnemyCharacter;
	friend class FAscendMeleeSweepTest;
	friend class FAscendCombatFeedbackTest;
	friend class FAscendFighterProfileTest;
	void LockAttackMovement();
	void UnlockAttackMovement();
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
	float GetComboTransitionTime() const;
	/** World seconds at which the current stage's combo window opens; now when unknown. */
	double GetComboWindowOpenTime() const;
	/** Confirmed-hit feedback. Only the finisher stage plays its own impulse, once per window. */
	void PlayHitLandedFeedback(const FVector& ImpactPoint);
	/** Draws the hit box, reach and magnet range when ascend.Combat.Debug is on. */
	void DrawCombatDebug();
	/** Throttles the debug heartbeat log to one line a second. */
	double DebugHeartbeatTime = -100.0;
	uint64 DebugHeartbeatFrame = 0;
	TWeakObjectPtr<AAscendCharacterBase> Character;
	TWeakObjectPtr<UAscendMeleeAbility> ActiveAbility;
	TWeakObjectPtr<const UAnimNotifyState> WindowToken;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	FGameplayAbilitySpecHandle AbilityHandle;
	FAscendMeleeAttack CurrentAttack;
	/** Where every damage box was last frame, so a swing sweeps instead of teleporting. */
	FAscendDamageBoxTransforms PreviousDamageBoxes;
	bool bHeavyRequested = false;
	/** One buffered follow-up press, of the same kind as the running chain. */
	bool bQueuedFollowUp = false;
	/** Kind of the last chain that started, so switching kinds restarts the combo. */
	bool bLastAttackWasHeavy = false;
	/** True while the active light stage is the profile's final one. */
	bool bCurrentAttackIsFinisher = false;
	/** Set once the finisher impulse played for the current damage window. */
	bool bFinisherFeedbackPlayed = false;
	double QueuedFollowUpExpiresAt = -100.0;
	int32 ComboIndex = 0;
	double LastAttackEnd = -100.0;
	FTimerHandle QueuedAttackTimer;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Sword;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> WeaponVisual;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Trail;
	UPROPERTY(Transient) TObjectPtr<UBoxComponent> HitBox;
	struct FTrailSample { FVector Base, Tip; float Age; };
	TArray<FTrailSample> TrailSamples;
};
