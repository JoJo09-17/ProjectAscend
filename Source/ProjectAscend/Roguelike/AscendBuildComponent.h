#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Roguelike/AscendBuildTypes.h"
#include "AscendBuildComponent.generated.h"

class UAscendBuildDefinition;
class UAscendBuildUpgrade;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAscendBuildChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAscendBuildUpgradeChosen, FName, UpgradeId, int32, Rank);

/** Owns only this run's build. Content assets are never edited to apply an upgrade. */
UCLASS(ClassGroup=(Roguelike), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendBuildComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UAscendBuildComponent();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UFUNCTION(BlueprintCallable, Category="Build") bool StartBuild(UAscendBuildDefinition* Definition, int32 Seed);
    UFUNCTION(BlueprintCallable, Category="Build") void ResetBuild();
    UFUNCTION(BlueprintPure, Category="Build") int32 GetRank(FName UpgradeId) const;
    /** Acquired ranks in this branch, excluding capstones themselves. */
    UFUNCTION(BlueprintPure, Category="Build") int32 GetBranchProgress(FName Branch) const;
    UFUNCTION(BlueprintPure, Category="Build") float GetUpgradeValue(FName Parameter) const;
    UFUNCTION(BlueprintPure, Category="Build") UAscendBuildDefinition* GetActiveDefinition() const { return ActiveDefinition; }
    UFUNCTION(BlueprintPure, Category="Build") UAscendBuildRuntime* GetRuntime() const { return Runtime; }
    UFUNCTION(BlueprintPure, Category="Build") int32 GetRunSeed() const { return RunSeed; }
    UFUNCTION(BlueprintCallable, Category="Build") TArray<UAscendBuildUpgrade*> GenerateOffers(bool bElite = false);
    UFUNCTION(BlueprintCallable, Category="Build") bool ChooseUpgrade(FName UpgradeId);
    UFUNCTION(BlueprintPure, Category="Build") TArray<UAscendBuildUpgrade*> GetCurrentOffers() const;
    UFUNCTION(BlueprintPure, Category="Build") TMap<FName, int32> GetOwnedRanks() const { return OwnedRanks; }

    void NotifyDirectHit(const FAscendBuildHit& Hit);
    void NotifyAttackWindow(bool bHeavy, bool bFinisher, int32 SkillSlot, uint64 AttackId, uint64 WindowId);
    UFUNCTION(BlueprintPure, Category="Build") bool UsesSceneElements() const;
    bool CanApplySceneElementToEnvironment() const;
    float AbsorbIncomingDamage(float Damage);
    UFUNCTION(BlueprintCallable, Category="Build") void NotifyDodge();
    UFUNCTION(BlueprintCallable, Category="Build") void NotifySkillCommitted(int32 SkillSlot);

    UPROPERTY(BlueprintAssignable, Category="Build") FAscendBuildChanged OnBuildChanged;
    UPROPERTY(BlueprintAssignable, Category="Build") FAscendBuildChanged OnOffersChanged;
    UPROPERTY(BlueprintAssignable, Category="Build") FAscendBuildUpgradeChosen OnUpgradeChosen;

private:
    bool CanReceiveGameplayEvents() const;
    bool CanChoose(const UAscendBuildUpgrade* Upgrade) const;

    UPROPERTY(Transient, VisibleInstanceOnly, Category="Build") TObjectPtr<UAscendBuildDefinition> ActiveDefinition;
    UPROPERTY(Transient) TObjectPtr<UAscendBuildRuntime> Runtime;
    UPROPERTY(Transient, VisibleInstanceOnly, Category="Build") TMap<FName, int32> OwnedRanks;
    UPROPERTY(Transient) TArray<TObjectPtr<UAscendBuildUpgrade>> CurrentOffers;
    UPROPERTY(Transient, VisibleInstanceOnly, Category="Build") int32 RunSeed = 0;
    FRandomStream OfferRandom;
    bool bResetting = false;
    bool bSceneEnvironmentAuthorized = false;
    uint64 LastDeliveredWindow = MAX_uint64;
};
