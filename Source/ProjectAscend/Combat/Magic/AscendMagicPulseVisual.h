#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendMagicPulseVisual.generated.h"

class UAscendMagicScrollDefinition;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/** Short-lived, collision-free pulse that exposes the authored spell radius to the player. */
UCLASS(NotBlueprintable)
class PROJECTASCEND_API AAscendMagicPulseVisual : public AActor
{
    GENERATED_BODY()
public:
    AAscendMagicPulseVisual();
    static AAscendMagicPulseVisual* Spawn(UWorld* World, const UAscendMagicScrollDefinition* Spell, const FVector& GroundLocation);
    static void SpawnLink(UWorld* World, const UAscendMagicScrollDefinition* Spell, FVector Start, FVector End);
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Disc;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Material;
    bool bLink = false;
    float Radius = 100.f;
    float Age = 0.f;
    static constexpr float Duration = .4f;
    void UpdateAppearance();
};
