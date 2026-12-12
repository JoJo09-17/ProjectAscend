#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "Combat/AscendMeleeProfile.h"
#include "AscendCharacterBase.generated.h"

class UAscendAbilitySet;
class UAscendMeleeCombatComponent;
class UAscendCombatFeedbackComponent;
class UAscendMaterialControllerComponent;
class UAscendEnergyComponent;
class UAscendElementComponent;
class UAscendCharacterWindComponent;

/** Broadcast when a character dies. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCharacterDied, AAscendCharacterBase*, Victim);
DECLARE_MULTICAST_DELEGATE_OneParam(FAscendRangedAttackFinished, bool);
DECLARE_MULTICAST_DELEGATE(FAscendRangedComboReady);

/**
 * Base character for all actors that use the Gameplay Ability System.
 * Owns an ASC, grants startup content from an AbilitySet, and optionally applies a legacy default-attributes effect.
 */
UCLASS()
class PROJECTASCEND_API AAscendCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
    float ExpeditionDamageScale = 1.f;
    float ExpeditionSpeedScale = 1.f;
	AAscendCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Resolves the ASC from PlayerState if available, otherwise falls back to the local component. */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	virtual void BeginPlay() override;
	virtual void PreInitializeComponents() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	/** Serialized legacy reference only; author PlayerProfile or EnemyProfile on concrete actors. */
	UPROPERTY()
	TObjectPtr<class UAscendCharacterProfile> CharacterProfile;
	/** Editor preview / pre-spawn only; refuses to reset an active combatant. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category="Character Setup")
	virtual bool ApplyCharacterProfile();
	/** Runtime resolution is role-specific; unrelated asset types cannot override the actor. */
	UFUNCTION(BlueprintPure, Category="Configuration")
	virtual UAscendCharacterProfile* GetResolvedCharacterProfile() const;
	/** Plays a configured stage; continuation requires its release and combo window. */
	bool PlayRangedAttackAnimation(bool bHeavy = false, float ChargeAlpha = 0.f, bool bContinueCombo = false, bool bBeginDraw = false);
    const TArray<uint8>& GetBowComboInputs() const { return BowComboInputs; }
    bool HasRecentBowCombo() const;
    TWeakObjectPtr<class AAscendRangedProjectile> FreedomArrow;
    void SetSkillBowCharge(bool bActive);
    bool IsPlayingBowSkill() const;
    bool IsChargingBowSkill() const { return bSkillBowCharge; }
    float GetBowSkillReleaseKick() const;
    void PlayBowSkillReleaseFeedback();
    void BeginBowChargeFire(class UAscendBowChargeFireNotify* Config, UAnimSequenceBase* Montage);
    bool IsDrawingBow() const { return bDrawingBow; }
	bool CanAdvanceRangedCombo() const { return IsRangedAttacking() && bRangedShotReleased && bRangedComboWindowOpen; }
	/** World seconds until the current montage reaches its authored combo-open notify. */
	float GetRangedComboWaitSeconds() const;
	/** Plays the profile's dodge clip for a world direction. False when no dodge is authored. */
	UFUNCTION(BlueprintCallable, Category="Combat") bool PlayDodgeAnimation(const FVector& WorldDirection);
	/** Index into FAscendDodgeClips::Directional for a world direction: 0 = back, 4 = front. */
	UFUNCTION(BlueprintPure, Category="Combat") int32 ResolveDodgeClipIndex(const FVector& WorldDirection) const;
	void ReleaseRangedShot(class UAnimSequenceBase* Animation, int32 ShotIndex = 0);
	void SetRangedComboWindow(class UAnimSequenceBase* Animation, bool bOpen);
	bool IsActiveRangedMontageInstance(int32 InstanceID) const { return IsRangedAttacking() && InstanceID == ActiveRangedMontageInstanceID; }
	UFUNCTION(BlueprintPure, Category="Combat") float GetCombatAttackSpeed() const;
	/** Dodge may additionally cancel the player's bow recovery after the release notify. */
	bool TryInterruptNormalAttack(bool bForDodge = false);
	virtual void InterruptCombatForStagger();
	UFUNCTION(BlueprintPure, Category="Combat") bool IsStaggered() const;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat") TObjectPtr<class UAscendCrowdControlComponent> CrowdControl;
	UFUNCTION(BlueprintPure, Category="Combat")
	bool IsRangedAttacking() const { return ActiveRangedMontage.IsValid(); }
	bool IsRangedHeavyAttacking() const { return IsRangedAttacking() && bRangedHeavyAttack; }
	FAscendRangedAttackFinished OnRangedAttackFinished;
	FAscendRangedComboReady OnRangedComboReady;
	virtual void PossessedBy(AController* NewController) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat")
	TObjectPtr<UAscendMeleeCombatComponent> MeleeCombat;

	/** Animation driven wind output, configured by a character DA and optional per-notify motor DA. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat|Wind")
	TObjectPtr<UAscendCharacterWindComponent> WindOutput;

	/** Camera shake and gamepad rumble for this character when it is locally controlled. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat")
	TObjectPtr<UAscendCombatFeedbackComponent> CombatFeedback;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Materials")
	TObjectPtr<UAscendMaterialControllerComponent> MaterialController;

	/** Elemental energy: enemies drop orbs on death, players pull them in while absorbing. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Energy", meta=(DeprecatedProperty, DeprecationMessage="Use Elements: it now owns energy too."))
	TObjectPtr<UAscendEnergyComponent> Energy;

	/** Shared affinity and stat bonuses for every character and monster. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Elements")
	TObjectPtr<UAscendElementComponent> Elements;

	/** Broadcasts when this character dies. Use for quest systems, AI awareness, and UI updates. */
	UPROPERTY(BlueprintAssignable, Category = "Combat")
	FOnCharacterDied OnCharacterDied;

	/** Kill this character. Triggers death handling and broadcasts OnCharacterDied. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	virtual void Die();

	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsDead() const { return bIsDead; }

	/** Called by the attribute set when the character's health reaches zero. */
	virtual void HandleOutOfHealth(const struct FAscendAttributeSetExecutionData& ExecutionData);

	/** Completes death when no dedicated death ability is configured or once it finishes. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	virtual void FinishDeath();

protected:
	/** Initializes the ASC actor info and grants startup content. */
	virtual void InitializeGAS();
	virtual void HandleDeathStarted();
	virtual void HandleDeathFinished();

	/** Set of abilities granted to this character on spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability System|AbilitySet")
	TObjectPtr<UAscendAbilitySet> AbilitySet;

	/** Legacy fallback Gameplay Effect applied when the ability set does not provide direct attribute initialization. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attributes")
	TSubclassOf<class UGameplayEffect> DefaultAttributes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities")
	TObjectPtr<class UAscendAbilitySystemComponent> AbilitySystemComponent;

	/** Optional semantic tag used to locate a granted death ability before falling back to FinishDeath. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	FGameplayTag DeathAbilityTag;

private:
	TWeakObjectPtr<class AAscendBowChargeFire> BowChargeFire;
    TWeakObjectPtr<class AAscendBowChargeWater> BowChargeWater;
    void SetBowFrontEffect(bool bDrawing);
    TWeakObjectPtr<class UAnimMontage> BowSkillMontage;
    bool bSkillBowCharge = false;
    double LastBowSkillRelease = -1000.;
	friend class FAscendMeleeSweepTest;
	friend class FAscendArcherMixedComboTest;
    friend class AAscendEnemyCharacter;
	void OnRangedAttackEnded(class UAnimMontage* Montage, bool bInterrupted);
	TArray<uint8> BowComboInputs;
    int32 RangedComboIndex = 0;
	bool bRangedHeavyAttack = false;
	bool bLastRangedAttackWasHeavy = false;
	bool bDrawingBow = false;
    bool bRangedShotReleased = false;
	TSet<int32> ExpectedRangedShots;
	TSet<int32> ReleasedRangedShots;
	bool bRangedComboWindowOpen = false;
	FAscendRangedAttack PendingRangedAttack;
    FAscendBowVolley PendingBowVolley;
    FGuid PendingVolleyGroup;
	FVector RangedShotDirection = FVector::ForwardVector;
	void SpawnRangedProjectile(const FAscendRangedAttack& Attack, const FVector& Direction, const FAscendBowVolley& Volley, int32 ShotIndex, FGuid VolleyGroup);
	double LastRangedAttackTime = -100.0;
	TWeakObjectPtr<class UAnimMontage> ActiveRangedMontage;
	int32 ActiveRangedMontageInstanceID = INDEX_NONE;
	bool bStartupAbilitiesGranted = false;
	bool bDefaultAttributesApplied = false;
	bool bIsDead = false;
	bool bDeathFinished = false;
};
