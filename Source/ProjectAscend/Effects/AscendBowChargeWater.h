#pragma once
#include "FluidNinjaCppActor.h"
#include "AscendBowChargeWater.generated.h"

UCLASS(Transient, NotPlaceable)
class PROJECTASCEND_API AAscendBowChargeWater : public AFluidNinjaCppActor
{
    GENERATED_BODY()
public:
    AAscendBowChargeWater();
    static AAscendBowChargeWater* Start(class AAscendCharacterBase& Hero, class UFluidNinjaWaterPreset& Preset);
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Archer|Water Charge")
    static TArray<FString> ConfigureParticleAsset(class UNiagaraSystem* System);
#endif
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaTime) override;
    UPROPERTY(Transient, BlueprintReadOnly) FVector2D GatherTargetUV;
private:
    float SpawnRadiusCm = 0;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> Particles;
    UPROPERTY() TObjectPtr<class UAscendChargeTrackInterface> TrackInterface;
    UPROPERTY() TObjectPtr<UMaterialInterface> ChargeMaterial;
    void UpdateParticleInputs(float DeltaTime);
    TWeakObjectPtr<USceneComponent> Bow;
    double Age = 0;
    float FullDrawSeconds = 1;
    FVector TipOffset = FVector::ZeroVector;
};

