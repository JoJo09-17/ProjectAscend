#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendBuildBurst.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/** Short-lived, non-blade effect causer. Preserves impact context without pretending a blast is a sword. */
UCLASS(NotBlueprintable)
class PROJECTASCEND_API AAscendBuildBurst : public AActor
{
    GENERATED_BODY()
public:
    AAscendBuildBurst();
    void Initialize(UMaterialInterface* Material, float Radius);
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Surface;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MaterialInstance;
    float Age = 0.f;
    float BurstRadius = 180.f;
};
