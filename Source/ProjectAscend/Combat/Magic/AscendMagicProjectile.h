#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendMagicProjectile.generated.h"

class UAscendMagicScrollDefinition;
class UStaticMeshComponent;
class UNiagaraComponent;

/** A spell keeps its scroll identity in flight; no weapon-element or reaction callbacks. */
UCLASS()
class PROJECTASCEND_API AAscendMagicProjectile : public AActor
{
    GENERATED_BODY()
public:
    AAscendMagicProjectile();
    void InitializeSpell(UAscendMagicScrollDefinition* InScroll, const FVector& InDirection, int32 InRank = 1);
    UPROPERTY(Transient) FVector MirageGround = FVector::ZeroVector;
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    friend class FAscendMagicCastingTest;
    bool SweepTo(const FVector& Destination);
    UPROPERTY() TObjectPtr<UAscendMagicScrollDefinition> Scroll;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Visual;
    UPROPERTY() TObjectPtr<UNiagaraComponent> FlightFX;
    FVector Direction = FVector::ForwardVector;
    FVector LaunchLocation = FVector::ZeroVector;
    FVector TurnLocation = FVector::ZeroVector;
    float FlightTime = 0.f;
    int32 Rank = 1;
    TWeakObjectPtr<AActor> HopTarget;
    float HopDuration = 0.f;
    bool bReturning = false;
    TSet<TWeakObjectPtr<AActor>> HitActors;
};
