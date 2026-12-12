#pragma once
#include "FluidNinjaCppActor.h"
#include "AscendArrowFluidTrail.generated.h"

UCLASS(Transient, NotPlaceable)
class AAscendArrowFluidTrail : public AFluidNinjaCppActor
{
    GENERATED_BODY()
public:
    AAscendArrowFluidTrail();
    UFUNCTION(BlueprintCallable, Category="Combat|Fluid", meta=(DisplayName="Start Arrow Fluid Trail"))
    static AAscendArrowFluidTrail* Start(AActor* Arrow, class UAscendProjectileProfile* Profile, class UFluidNinjaPresetAsset* Preset, UMaterialInterface* Material);
    UFUNCTION(BlueprintCallable, Category="Combat|Fluid", meta=(DisplayName="Stop Arrow Fluid Trail"))
    void Stop(FVector End);
private:
    void Paint(float DeltaTime);
    void UpdateCurves(double Now);
    TWeakObjectPtr<AActor> Source;
    UPROPERTY() TObjectPtr<UAscendProjectileProfile> Settings;
    FVector Previous, Last;
    double LaunchTime = 0., StopTime = -1.;
    bool PendingEnd = false;
    int32 CurveHandle = INDEX_NONE;
};
