#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendMagicField.generated.h"

class UAscendMagicScrollDefinition;
class AAscendCharacterBase;

/** Bounded, source-owned ground effect. No timers or callbacks survive its actor/world. */
UCLASS()
class PROJECTASCEND_API AAscendMagicField : public AActor
{
    GENERATED_BODY()
public:
    AAscendMagicField();
    void Initialize(UAscendMagicScrollDefinition* Definition, FVector Center, FVector Ground, FVector VisibilityOrigin, int32 InRank = 1);
    virtual void Tick(float DeltaSeconds) override;
    virtual void BeginPlay() override;
    static void Pulse(AAscendCharacterBase* Source, UAscendMagicScrollDefinition* Spell,
        FVector Center, FVector Ground, FVector VisibilityOrigin, bool bApplyControl = true);
    static void Hit(AAscendCharacterBase* Source, AActor* Target, UAscendMagicScrollDefinition* Spell,
        const FHitResult& Result, FVector ForceOrigin, bool bApplyControl = true);
    static AActor* FindHopTarget(AActor* Source, FVector Origin, float Radius, const TSet<TWeakObjectPtr<AActor>>& Visited);
    static void Heal(AAscendCharacterBase* Source, UAscendMagicScrollDefinition* Spell, float Amount);
private:
    UPROPERTY() TObjectPtr<UAscendMagicScrollDefinition> Scroll;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> GroundDisc;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Material;
    UPROPERTY() TArray<TObjectPtr<class UNiagaraComponent>> GroundWriters;
    FVector DamageCenter, VisualCenter, OcclusionOrigin;
    float Age = 0.f;
    float NextPulse = 0.f;
    int32 Rank = 1;
    void Explode(AAscendCharacterBase* Source);
    int32 Pulses = 0;
};
