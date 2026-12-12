#pragma once

#include "CoreMinimal.h"
#include "Roguelike/AscendBuildDefinition.h"
#include "Roguelike/AscendBuildTypes.h"
#include "AscendEmberBuild.generated.h"

class UMaterialInterface;
class UTextRenderComponent;
class UPrimitiveComponent;

/** Rules belong to a build asset, not to the Fire element or the Saber profession. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendEmberBuildDefinition : public UAscendBuildDefinition
{
    GENERATED_BODY()
public:
    UAscendEmberBuildDefinition();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="1", ClampMax="30")) int32 MaxStacks = 5;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="1", ClampMax="30")) int32 DetonationStacks = 3;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="0.1")) float MarkDuration = 6.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="0")) float DamagePerStack = 8.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="1")) float BlastRadius = 180.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="0")) float BlastPushSpeed = 350.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="0.05")) float DodgeFollowupDuration = 2.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="0")) float SkillCooldownRefund = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="0.05")) float EchoDelay = .4f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ember", meta=(ClampMin="0", ClampMax="1")) float EchoDamageScale = .5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TObjectPtr<UMaterialInterface> BurstMaterial;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendEmberBuildRuntime : public UAscendBuildRuntime
{
    GENERATED_BODY()
public:
    virtual void Initialize(UAscendBuildComponent* InBuildComponent) override;
    virtual bool SupportsDefinition(const UAscendBuildDefinition* Definition) const override;
    virtual void Shutdown() override;
    virtual void Tick(float DeltaTime) override;
    virtual void OnDirectHit(const FAscendBuildHit& Hit) override;
    virtual void OnDodge() override;
    virtual void OnSkillCommitted(int32 SkillSlot) override;
    virtual FText GetSummaryText() const override;
    UFUNCTION(BlueprintPure, Category="Ember") int32 GetEmberStacks(AAscendCharacterBase* Target) const;
    UFUNCTION(BlueprintPure, Category="Ember") int32 GetMaxStacks() const;
    UFUNCTION(BlueprintPure, Category="Ember") int32 GetDetonationCount() const { return DetonationCount; }
    UFUNCTION(BlueprintPure, Category="Ember") float GetExplosionDamage() const { return ExplosionDamage; }

private:
    struct FMark
    {
        int32 Stacks = 0;
        int32 DisplayedStacks = -1;
        int32 DisplayedMax = -1;
        double Expires = 0.;
        FVector Point = FVector::ZeroVector;
        TWeakObjectPtr<UPrimitiveComponent> Anchor;
        TWeakObjectPtr<UTextRenderComponent> Label;
    };
    struct FEcho { double At; FVector Point; float Damage; float Radius; };
    const UAscendEmberBuildDefinition* Rules() const;
    AAscendCharacterBase* OwnerCharacter() const;
    float Value(FName Parameter) const;
    void AddEmbers(AAscendCharacterBase* Target, int32 Count, const FVector& Point);
    void RemoveMark(AAscendCharacterBase* Target);
    void TransferOnKill(AAscendCharacterBase* Target, int32 Stacks, const FVector& Point);
    TArray<TPair<AAscendCharacterBase*, FVector>> FindTargets(const FVector& Point, float Radius) const;
    void Detonate(const FAscendBuildHit& Hit, int32 Stacks);
    void Blast(const FVector& Point, float Damage, float Radius, bool bSeedEmbers, bool bAllowKillTransfer = true);
    void UpdateMarker(AAscendCharacterBase* Target, FMark& Mark);
    TMap<TWeakObjectPtr<AAscendCharacterBase>, FMark> Marks;
    TMap<TWeakObjectPtr<AAscendCharacterBase>, uint64> LastMarkWindow;
    TMap<TWeakObjectPtr<AAscendCharacterBase>, uint64> LastDetonationAttack;
    TArray<FEcho> Echoes;
    uint64 SpreadWindow = MAX_uint64;
    uint64 RefundAttack = MAX_uint64;
    uint64 ResourceWindow = MAX_uint64;
    bool bResourceWindowPaid = false;
    double DodgeUntil = -1.;
    int32 SkillFollowupStacks = 0;
    int32 DetonationCount = 0;
    float ExplosionDamage = 0.f;
    bool bInSecondary = false;
};
