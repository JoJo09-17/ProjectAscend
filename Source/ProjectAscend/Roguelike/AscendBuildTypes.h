#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "AscendBuildTypes.generated.h"

class AAscendCharacterBase;
class UAscendBuildComponent;
class UAscendBuildDefinition;

/** A confirmed direct attack, after damage has committed. Secondary effects never publish this event. */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendBuildHit
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<AAscendCharacterBase> Target;
    UPROPERTY(BlueprintReadOnly) FVector Point = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) float HealthBefore = 0.f;
    UPROPERTY(BlueprintReadOnly) float HealthAfter = 0.f;
    UPROPERTY(BlueprintReadOnly) bool bHeavy = false;
    UPROPERTY(BlueprintReadOnly) bool bFinisher = false;
    UPROPERTY(BlueprintReadOnly) int32 SkillSlot = 0;
    uint64 AttackId = 0;
    uint64 WindowId = 0;
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendBuildPrerequisite
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName UpgradeId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1", ClampMax="2")) int32 Rank = 1;
};

/** One independent runtime per selected build. Definitions and upgrades remain immutable. */
UCLASS(Abstract, BlueprintType)
class PROJECTASCEND_API UAscendBuildRuntime : public UObject
{
    GENERATED_BODY()

public:
    /** Validates content requirements specific to this runtime, without creating a live run. */
    virtual bool SupportsDefinition(const UAscendBuildDefinition* Definition) const { return true; }
    virtual void Initialize(UAscendBuildComponent* InBuildComponent);
    virtual void Shutdown();
    virtual void Tick(float DeltaTime) {}
    virtual void OnDirectHit(const FAscendBuildHit& Hit) {}
    /** Actual damage-window edge, including a swing that hits no enemy. */
    virtual void OnAttackWindow(bool bHeavy, bool bFinisher, int32 SkillSlot, uint64 AttackId, uint64 WindowId) {}
    virtual void OnDodge() {}
    virtual void OnSkillCommitted(int32 SkillSlot) {}
    /** Returns damage left after this build's finite defenses. Never grants health. */
    virtual float AbsorbIncomingDamage(float Damage) { return Damage; }

    UFUNCTION(BlueprintPure, Category="Build") UAscendBuildComponent* GetBuildComponent() const;
    UFUNCTION(BlueprintPure, Category="Build") virtual FText GetSummaryText() const;
    virtual UWorld* GetWorld() const override;

protected:
    UPROPERTY(Transient) TWeakObjectPtr<UAscendBuildComponent> BuildComponent;
};
