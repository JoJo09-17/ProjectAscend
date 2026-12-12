#pragma once
#include "Character/Base/AscendCharacterBase.h"
#include "AscendWaterMirage.generated.h"

class UAscendMagicScrollDefinition;
class AAscendEnemyAIController;

UCLASS()
class PROJECTASCEND_API AAscendWaterMirage : public AAscendCharacterBase
{
    GENERATED_BODY()
public:
    AAscendWaterMirage();
    static void Place(AAscendCharacterBase* Caster, UAscendMagicScrollDefinition* Spell, FVector Ground, int32 Rank);
    virtual void Tick(float Dt) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void HandleOutOfHealth(const FAscendAttributeSetExecutionData& Data) override;
private:
    UPROPERTY() TObjectPtr<UAscendMagicScrollDefinition> Definition;
    TSet<TWeakObjectPtr<AAscendEnemyAIController>> Lured;
    int32 CastRank = 1;
    bool bBurst = false;
};
