#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayEffectTypes.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "AscendMagicScrollComponent.generated.h"

class UAscendMagicScrollCatalog;
class UAscendMagicScrollDefinition;
class UAscendSpellbookSubsystem;
class UAscendSpellbookWidget;
class AAscendCharacterBase;
class AAscendMagicProjectile;
class UAscendJourneyDefinition;
class UAscendJourneySubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAscendScrollElementChanged);

UCLASS(meta=(DisplayName="Release Charged Spell Field"))
class PROJECTASCEND_API UAscendReleaseSpellFieldNotify : public UAnimNotify
{
    GENERATED_BODY()
public:
    virtual void Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& Reference) override;
};

/** Pawn-facing casting and safe-point configuration for the permanent local spellbook. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendMagicScrollComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UAscendMagicScrollComponent();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Magic") TObjectPtr<UAscendMagicScrollCatalog> Catalog;
    /** Persistent identity for standalone maps without a journey director; never moves the player. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Magic|Progression") TSoftObjectPtr<UAscendJourneyDefinition> ProgressionJourneyDefinition;
    /** Explicit development override; normal journeys configure only at camps or scroll libraries. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Magic") bool bAllowConfigurationAnywhere = false;
    UFUNCTION(BlueprintPure, Category="Magic") UAscendSpellbookSubsystem* GetSpellbook() const;
    UFUNCTION(BlueprintPure, Category="Magic") bool IsEnabled() const;
    UFUNCTION(BlueprintPure, Category="Magic") EAscendElement GetCurrentElement() const;
    UFUNCTION(BlueprintPure, Category="Magic") EAscendScrollProfession GetCurrentProfession() const;
    UFUNCTION(BlueprintPure, Category="Magic") bool CanEquipElement(const UAscendMagicScrollDefinition* Scroll, FText& OutReason) const;
    UPROPERTY(BlueprintAssignable, Category="Magic") FAscendScrollElementChanged OnElementChanged;
    UFUNCTION(BlueprintPure, Category="Magic") UAscendMagicScrollDefinition* GetEquippedSpell(int32 Slot) const;
    UFUNCTION(BlueprintCallable, Category="Magic") bool RequestCastSlot(int32 Slot);
    UFUNCTION(BlueprintPure, Category="Magic") bool CanCastSlot(int32 Slot, FText& OutReason) const;
    UFUNCTION(BlueprintPure, Category="Magic") bool CanConfigure(FText& OutReason) const;
    UFUNCTION(BlueprintCallable, Category="Magic") bool EquipScroll(int32 Slot, FName SpellId);
    UFUNCTION(BlueprintCallable, Category="Magic") bool EquipPassiveScroll(int32 Slot, FName SpellId);
    UFUNCTION(BlueprintPure, Category="Magic") FAscendScrollPassiveBonuses GetPassiveBonuses() const { return AppliedBonuses; }
    UFUNCTION(BlueprintPure, Category="Magic") float GetEffectiveEnergyCost(const UAscendMagicScrollDefinition* Spell) const;
    UFUNCTION(BlueprintPure, Category="Magic") float GetEffectiveCooldown(const UAscendMagicScrollDefinition* Spell) const;
    UFUNCTION(BlueprintPure, Category="Magic") float GetEffectivePulseForwardOffset(const UAscendMagicScrollDefinition* Spell) const;
    UFUNCTION(BlueprintCallable, Category="Magic") void RefreshPassiveBonuses();
    class AAscendWaterArrowField* GetActiveCurtain() const;
    void ResolveBlastStep(AAscendMagicProjectile* Arrow, UAscendMagicScrollDefinition* Spell, FVector Ground, FVector Direction, int32 Rank);
    void CancelFireActions();
    void ResolveThread(AAscendMagicProjectile* Arrow, UAscendMagicScrollDefinition* Spell, FVector Ground);
    void CancelBlastStep();
    bool CanVolley(const UAscendMagicScrollDefinition* Spell) const;
    UFUNCTION(BlueprintPure, Category="Magic") bool HasBlastCharge() const { return bBlastCharge; }
    void ConsumeBlastCharge() { bBlastCharge = false; }
    bool IsCurtainPushReady(const UAscendMagicScrollDefinition* Spell) const;
    void RegisterCurtain(class AAscendWaterArrowField* Field);
    void SuspendPassiveBonuses();
    void ResumePassiveBonuses();
    UFUNCTION(BlueprintCallable, Category="Magic") bool LearnScroll(FName SpellId);
    UFUNCTION(BlueprintPure, Category="Magic") FText GetLastCastFailure() const { return LastCastFailure; }
    UFUNCTION(BlueprintCallable, Category="Magic") void ToggleSpellbook();
    UFUNCTION(BlueprintCallable, Category="Magic") void CloseSpellbook();
    /** Retry durable character rewards and synchronize explicit new-journey resets. */
    UFUNCTION(BlueprintCallable, Category="Magic|Progression") void RefreshCharacterProgression();
    static int32 GetInputSlot(FGameplayTag InputTag);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    friend class FAscendCharacterExperienceHUDTest;
    friend class FAscendCharacterRewardIntegrationTest;
    friend class FAscendMagicCastingTest;
    friend class FAscendMagicPassiveRuntimeTest;
    friend struct FAscendMagicCastingFixture;
    friend struct FAscendProgressionInitializationFixture;
    void RefreshCharacterProgressionForJourney(UAscendJourneySubsystem* Journey);
    bool CanUseCharacter(FText& OutReason, bool bAllowLightAttack, bool bAllowAir = false) const;
    UFUNCTION() void OnBlastLanded(const FHitResult& Hit);
    TWeakObjectPtr<AAscendMagicProjectile> PendingThread;
    TWeakObjectPtr<class AAscendFireArrowField> Thread;
    TWeakObjectPtr<AAscendMagicProjectile> PendingBlast;
    TWeakObjectPtr<class UNiagaraComponent> RetreatTrail;
    void StopRetreatTrail();
    UPROPERTY(Transient) TObjectPtr<UAscendMagicScrollDefinition> AirSpell;
    int32 AirRank = 0;
    float LaunchHeight = 0.f;
    bool bVolleyUsed = false;
    bool bBlastCharge = false;
    UFUNCTION() void RefreshDiscoveryRewards();
    UFUNCTION() void OnPassiveOwnerDied(AAscendCharacterBase* Victim);
    UFUNCTION() void OnOwnerElementChanged(EAscendElement PreviousElement, EAscendElement NewElement);
    void ClearPassiveBonuses();
    UAscendMagicScrollDefinition* MakeSpellSnapshot(const UAscendMagicScrollDefinition* Definition) const;
    UPROPERTY(Transient) TObjectPtr<UAscendSpellbookSubsystem> Book;
    UPROPERTY(Transient) TObjectPtr<UAscendSpellbookWidget> SpellbookWidget;
    FText LastCastFailure;
    friend class UAscendReleaseSpellFieldNotify;
    void FinishFieldCharge(bool bRelease);
    UPROPERTY(Transient) TObjectPtr<class AAscendMagicField> ChargingField;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> ChargingMontage;
    UPROPERTY(Transient) TWeakObjectPtr<class AAscendWaterArrowField> ActiveCurtain;
    bool bCommittingCast = false;
    bool bRefreshingPassives = false;
    bool bHandlingElementChange = false;
    bool bPassivesSuspended = false;
    bool bRefreshingCharacterProgression = false;
    FAscendScrollPassiveBonuses AppliedBonuses;
    FActiveGameplayEffectHandle PassiveEffect;
    TWeakObjectPtr<class UAbilitySystemComponent> PassiveASC;
    FTimerHandle ProgressionRetryTimer;
};
