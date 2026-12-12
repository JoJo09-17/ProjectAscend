#pragma once

#include "CoreMinimal.h"
#include "NiagaraDataInterfaceVolumeTexture.h"
#include "AscendWindNiagaraDataInterface.generated.h"

/** GPU Niagara wind sampler: inherited Sample/Load/Dimensions plus world Bounds and SampleWindWorld. */
UCLASS(EditInlineNew, Category="Vector Field", CollapseCategories, meta=(DisplayName="Ascend Wind Vector Field"))
class ASCENDWIND_API UAscendWindNiagaraDataInterface : public UNiagaraDataInterfaceVolumeTexture
{
    GENERATED_BODY()
public:
    BEGIN_SHADER_PARAMETER_STRUCT(FBoundsShaderParameters, )
        SHADER_PARAMETER(FVector3f, BoundsMin)
        SHADER_PARAMETER(FVector3f, BoundsMax)
    END_SHADER_PARAMETER_STRUCT()

    UAscendWindNiagaraDataInterface(FObjectInitializer const& ObjectInitializer);
    void SetBounds(FVector Min, FVector Max);

    UPROPERTY(VisibleAnywhere, Category="Wind") FVector BoundsMin = FVector::ZeroVector;
    UPROPERTY(VisibleAnywhere, Category="Wind") FVector BoundsMax = FVector::OneVector;

    virtual bool Equals(const UNiagaraDataInterface* Other) const override;
    virtual int32 PerInstanceDataSize() const override;
    virtual bool InitPerInstanceData(void* PerInstanceData, FNiagaraSystemInstance* SystemInstance) override;
    virtual void DestroyPerInstanceData(void* PerInstanceData, FNiagaraSystemInstance* SystemInstance) override;
    virtual bool PerInstanceTick(void* PerInstanceData, FNiagaraSystemInstance* SystemInstance, float DeltaSeconds) override;
    virtual void GetVMExternalFunction(const FVMExternalFunctionBindingInfo& BindingInfo, void* InstanceData, FVMExternalFunction& OutFunc) override;
    virtual void BuildShaderParameters(FNiagaraShaderParametersBuilder& ShaderParametersBuilder) const override;
    virtual void SetShaderParameters(const FNiagaraDataInterfaceSetShaderParametersContext& Context) const override;
#if WITH_EDITORONLY_DATA
    virtual bool AppendCompileHash(FNiagaraCompileHashVisitor* InVisitor) const override;
    virtual void GetParameterDefinitionHLSL(const FNiagaraDataInterfaceGPUParamInfo& ParamInfo, FString& OutHLSL) override;
    virtual bool GetFunctionHLSL(const FNiagaraDataInterfaceGPUParamInfo& ParamInfo, const FNiagaraDataInterfaceGeneratedFunction& FunctionInfo, int FunctionInstanceIndex, FString& OutHLSL) override;
protected:
    virtual void GetFunctionsInternal(TArray<FNiagaraFunctionSignature>& OutFunctions) const override;
#endif
    virtual bool CopyToInternal(UNiagaraDataInterface* Destination) const override;
private:
    void GetWindTextureDimensions(FVectorVMExternalFunctionContext& Context);
};
