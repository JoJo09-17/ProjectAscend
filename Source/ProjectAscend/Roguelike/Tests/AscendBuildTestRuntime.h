#pragma once

#include "CoreMinimal.h"
#include "Roguelike/AscendBuildTypes.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "AscendBuildTestRuntime.generated.h"

/** No presentation, combat or asset dependencies: verifies generic build lifecycle ownership. */
UCLASS(Transient, NotBlueprintable)
class UAscendBuildTestRuntime : public UAscendBuildRuntime
{
    GENERATED_BODY()
public:
    virtual void Shutdown() override { bShutdown = true; Super::Shutdown(); }
    virtual void OnDirectHit(const FAscendBuildHit&) override { ++HitCount; }
    virtual void OnDodge() override { ++DodgeCount; }
    virtual void OnSkillCommitted(int32) override { ++SkillCount; }
    int32 HitCount = 0;
    int32 DodgeCount = 0;
    int32 SkillCount = 0;
    bool bShutdown = false;
};

/** A second concrete implementation deliberately shares the first build's profession and element. */
UCLASS(Transient, NotBlueprintable)
class UAscendAlternateBuildTestRuntime : public UAscendBuildTestRuntime
{
    GENERATED_BODY()
};

/** A real GAS enemy without an authored mesh; death must not attempt ragdoll physics on no asset. */
UCLASS(Transient, NotBlueprintable)
class AAscendBuildTestEnemy : public AAscendEnemyCharacter
{
    GENERATED_BODY()
public:
    AAscendBuildTestEnemy()
    {
        AutoPossessAI = EAutoPossessAI::Disabled;
        AIControllerClass = nullptr;
    }
    virtual void HandleDamageReaction(AActor* DamageSource, const FHitResult* Hit = nullptr) override
    {
        LastDamageSource = DamageSource;
        Super::HandleDamageReaction(DamageSource, Hit);
    }
    TWeakObjectPtr<AActor> LastDamageSource;
protected:
    virtual void HandleDeathFinished() override
    {
        AAscendCharacterBase::HandleDeathFinished();
        SetActorEnableCollision(false);
    }
};
