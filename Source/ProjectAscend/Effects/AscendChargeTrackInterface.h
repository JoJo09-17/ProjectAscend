#pragma once

#include "NiagaraDataInterface.h"
#include "AscendChargeTrackInterface.generated.h"

// Each live Niagara particle owns one incoming stream. The canvas consumes the
// swept world-space segment before the FLIP step, in stable stream order.
UCLASS(EditInlineNew, Category="Water", meta=(DisplayName="Archer charge tracks"))
class PROJECTASCEND_API UAscendChargeTrackInterface : public UNiagaraDataInterface
{
    GENERATED_BODY()
public:
    struct FTrack
    {
        FTransform Origin;
        FVector Previous = FVector::ZeroVector;
        FVector Head = FVector::ZeroVector;
        float WidthFactor = 0;
        bool bSampled = false;
        bool bInitialized = false;
    };
    FTrack Tracks[4];
    int32 ParticleCount = 3;
    FTransform Tip;
    double Before = 0, Age = 0;
    float ReachCm = 0, CoreCm = 0;
    virtual bool CanExecuteOnTarget(ENiagaraSimTarget Target) const override { return Target == ENiagaraSimTarget::CPUSim; }
    virtual void GetVMExternalFunction(const FVMExternalFunctionBindingInfo&, void*, FVMExternalFunction&) override;
#if WITH_EDITORONLY_DATA
    virtual void GetFunctionsInternal(TArray<FNiagaraFunctionSignature>& Out) const override;
#endif
private:
    void AdvanceTrack(FVectorVMExternalFunctionContext& Context);
};
