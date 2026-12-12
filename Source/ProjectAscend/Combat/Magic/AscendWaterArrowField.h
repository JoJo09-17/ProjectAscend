#pragma once
#include "GameFramework/Actor.h"
#include "AscendWaterArrowField.generated.h"

class UAscendMagicScrollDefinition;
class UBoxComponent;
class UInstancedStaticMeshComponent;

UCLASS()
class PROJECTASCEND_API AAscendWaterArrowField : public AActor
{
    GENERATED_BODY()
public:
    AAscendWaterArrowField();
    static void Place(AActor* Shooter, UAscendMagicScrollDefinition* Definition, FVector Ground, FVector Direction, int32 Rank);
    bool Crosses(FVector Start, FVector End, float Radius, float& Time) const;
    bool CanPush() const;
    void Push();
    bool Intercept(AActor* Projectile);
    virtual void Tick(float DeltaSeconds) override;
private:
    void RainPulse(bool bErupt);
    void MoveWave(float Step);
    void UpdateVisual();
    UFUNCTION() void OnContact(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent,
        int32 BodyIndex, bool bSwept, const FHitResult& Hit);
    UPROPERTY() TObjectPtr<UAscendMagicScrollDefinition> Spell;
    UPROPERTY() TObjectPtr<UBoxComponent> Curtain;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Water;
    TSet<TWeakObjectPtr<AActor>> Pushed;
    float Age = 0.f;
    float Travel = 0.f;
    int32 Pulses = 0;
    int32 Rank = 1;
    bool bCharged = false;
    bool bMoving = false;
};
