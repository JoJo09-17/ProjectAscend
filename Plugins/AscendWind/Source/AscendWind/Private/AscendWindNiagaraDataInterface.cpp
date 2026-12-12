#include "AscendWindNiagaraDataInterface.h"
#include "NiagaraCompileHashVisitor.h"
#include "NiagaraShaderParametersBuilder.h"
#include "RenderingThread.h"
#include "NiagaraGpuComputeDispatchInterface.h"
#include "NiagaraSystemInstance.h"
#include "Engine/TextureRenderTargetVolume.h"
#include "Engine/VolumeTexture.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHIStaticStates.h"
#include "TextureResource.h"

static const FName GetWindBoundsName(TEXT("GetWindBounds"));
static const FName SampleWindWorldName(TEXT("SampleWindWorld"));

namespace
{
    struct FWindInstanceGT
    {
        FNiagaraParameterDirectBinding<UObject*> TextureBinding;
        FIntVector Dimensions = FIntVector::ZeroValue;
    };

    struct FWindInstanceRT
    {
        FTextureReferenceRHIRef TextureReference;
        FVector3f Dimensions = FVector3f::ZeroVector;
        FVector3f Min = FVector3f::ZeroVector;
        FVector3f Max = FVector3f::ZeroVector;
    };

    struct FWindProxy final : FNiagaraDataInterfaceProxy
    {
        TMap<FNiagaraSystemInstanceID, FWindInstanceRT> Instances;
        virtual int32 PerInstanceDataPassedToRenderThreadSize() const override { return 0; }
        virtual void ConsumePerInstanceDataFromGameThread(void*, const FNiagaraSystemInstanceID&) override { checkNoEntry(); }
    };
}

UAscendWindNiagaraDataInterface::UAscendWindNiagaraDataInterface(FObjectInitializer const& ObjectInitializer)
    : Super(ObjectInitializer)
{
    Proxy.Reset(new FWindProxy());
}

void UAscendWindNiagaraDataInterface::SetBounds(FVector Min, FVector Max)
{
    BoundsMin = Min;
    BoundsMax = Max;
}

int32 UAscendWindNiagaraDataInterface::PerInstanceDataSize() const
{
    return sizeof(FWindInstanceGT);
}

bool UAscendWindNiagaraDataInterface::InitPerInstanceData(void* PerInstanceData, FNiagaraSystemInstance* SystemInstance)
{
    FWindInstanceGT* Data = new (PerInstanceData) FWindInstanceGT();
    Data->TextureBinding.Init(SystemInstance->GetInstanceParameters(), TextureUserParameter.Parameter);
    return true;
}

void UAscendWindNiagaraDataInterface::DestroyPerInstanceData(void* PerInstanceData, FNiagaraSystemInstance* SystemInstance)
{
    static_cast<FWindInstanceGT*>(PerInstanceData)->~FWindInstanceGT();
    ENQUEUE_RENDER_COMMAND(AscendWindRemoveNiagaraInstance)(
        [WindProxy = GetProxyAs<FWindProxy>(), Id = SystemInstance->GetId()](FRHICommandListImmediate&)
        {
            WindProxy->Instances.Remove(Id);
        });
}

bool UAscendWindNiagaraDataInterface::PerInstanceTick(void* PerInstanceData, FNiagaraSystemInstance* SystemInstance, float DeltaSeconds)
{
    FWindInstanceGT* Data = static_cast<FWindInstanceGT*>(PerInstanceData);
    UTexture* CurrentTexture = Data->TextureBinding.GetValueOrDefault<UTexture>(Texture);
    Data->Dimensions = FIntVector::ZeroValue;
    if (const UTextureRenderTargetVolume* Volume = Cast<UTextureRenderTargetVolume>(CurrentTexture))
        Data->Dimensions = FIntVector(Volume->SizeX, Volume->SizeY, Volume->SizeZ);
    else if (const UVolumeTexture* StaticVolume = Cast<UVolumeTexture>(CurrentTexture))
        Data->Dimensions = FIntVector(StaticVolume->GetSizeX(), StaticVolume->GetSizeY(), StaticVolume->GetSizeZ());

    FWindInstanceRT RenderData;
    if (CurrentTexture && Data->Dimensions.GetMin() > 0)
        RenderData.TextureReference = CurrentTexture->TextureReference.TextureReferenceRHI;
    RenderData.Dimensions = FVector3f(Data->Dimensions);
    RenderData.Min = FVector3f(BoundsMin);
    RenderData.Max = FVector3f(BoundsMax);
    ENQUEUE_RENDER_COMMAND(AscendWindUpdateNiagaraInstance)(
        [WindProxy = GetProxyAs<FWindProxy>(), Id = SystemInstance->GetId(), RenderData](FRHICommandListImmediate&)
        {
            WindProxy->Instances.FindOrAdd(Id) = RenderData;
        });
    return false;
}

void UAscendWindNiagaraDataInterface::GetVMExternalFunction(const FVMExternalFunctionBindingInfo& BindingInfo, void* InstanceData, FVMExternalFunction& OutFunc)
{
    if (BindingInfo.Name == TextureDimsName)
        OutFunc = FVMExternalFunction::CreateUObject(this, &UAscendWindNiagaraDataInterface::GetWindTextureDimensions);
}

void UAscendWindNiagaraDataInterface::GetWindTextureDimensions(FVectorVMExternalFunctionContext& Context)
{
    VectorVM::FUserPtrHandler<FWindInstanceGT> Data(Context);
    FNDIOutputParam<float> X(Context), Y(Context), Z(Context);
    for (int32 I = 0; I < Context.GetNumInstances(); ++I)
    {
        X.SetAndAdvance(float(Data->Dimensions.X));
        Y.SetAndAdvance(float(Data->Dimensions.Y));
        Z.SetAndAdvance(float(Data->Dimensions.Z));
    }
}

bool UAscendWindNiagaraDataInterface::Equals(const UNiagaraDataInterface* Other) const
{
    const UAscendWindNiagaraDataInterface* WindOther = Cast<UAscendWindNiagaraDataInterface>(Other);
    return WindOther && Super::Equals(Other) && BoundsMin == WindOther->BoundsMin && BoundsMax == WindOther->BoundsMax;
}

bool UAscendWindNiagaraDataInterface::CopyToInternal(UNiagaraDataInterface* Destination) const
{
    if (!Super::CopyToInternal(Destination)) { return false; }
    CastChecked<UAscendWindNiagaraDataInterface>(Destination)->SetBounds(BoundsMin, BoundsMax);
    return true;
}

#if WITH_EDITORONLY_DATA
void UAscendWindNiagaraDataInterface::GetFunctionsInternal(TArray<FNiagaraFunctionSignature>& OutFunctions) const
{
    Super::GetFunctionsInternal(OutFunctions);
    FNiagaraFunctionSignature& Bounds = OutFunctions.AddDefaulted_GetRef();
    Bounds.Name = GetWindBoundsName;
    Bounds.bMemberFunction = true;
    Bounds.bRequiresContext = false;
    Bounds.bSupportsCPU = false;
    Bounds.bSupportsGPU = true;
    Bounds.Inputs.Emplace(FNiagaraTypeDefinition(GetClass()), TEXT("WindField"));
    Bounds.Outputs.Emplace(FNiagaraTypeDefinition::GetVec3Def(), TEXT("Min"));
    Bounds.Outputs.Emplace(FNiagaraTypeDefinition::GetVec3Def(), TEXT("Max"));

    FNiagaraFunctionSignature& Sample = OutFunctions.AddDefaulted_GetRef();
    Sample.Name = SampleWindWorldName;
    Sample.bMemberFunction = true;
    Sample.bRequiresContext = false;
    Sample.bSupportsCPU = false;
    Sample.bSupportsGPU = true;
    Sample.Inputs.Emplace(FNiagaraTypeDefinition(GetClass()), TEXT("WindField"));
    Sample.Inputs.Emplace(FNiagaraTypeDefinition::GetVec3Def(), TEXT("WorldPosition"));
    Sample.Outputs.Emplace(FNiagaraTypeDefinition::GetVec3Def(), TEXT("Velocity"));
}

bool UAscendWindNiagaraDataInterface::AppendCompileHash(FNiagaraCompileHashVisitor* InVisitor) const
{
    return Super::AppendCompileHash(InVisitor) && InVisitor->UpdateShaderParameters<FBoundsShaderParameters>();
}

void UAscendWindNiagaraDataInterface::GetParameterDefinitionHLSL(const FNiagaraDataInterfaceGPUParamInfo& ParamInfo, FString& OutHLSL)
{
    Super::GetParameterDefinitionHLSL(ParamInfo, OutHLSL);
    OutHLSL.Appendf(TEXT("float3 %s_BoundsMin;\nfloat3 %s_BoundsMax;\n"), *ParamInfo.DataInterfaceHLSLSymbol, *ParamInfo.DataInterfaceHLSLSymbol);
}

bool UAscendWindNiagaraDataInterface::GetFunctionHLSL(const FNiagaraDataInterfaceGPUParamInfo& ParamInfo, const FNiagaraDataInterfaceGeneratedFunction& FunctionInfo, int FunctionInstanceIndex, FString& OutHLSL)
{
    const FString& Symbol = ParamInfo.DataInterfaceHLSLSymbol;
    if (FunctionInfo.DefinitionName == GetWindBoundsName)
    {
        OutHLSL += FString::Printf(TEXT("void %s(out float3 Out_Min, out float3 Out_Max) { Out_Min = %s_BoundsMin; Out_Max = %s_BoundsMax; }\n"),
            *FunctionInfo.InstanceName, *Symbol, *Symbol);
        return true;
    }
    if (FunctionInfo.DefinitionName == SampleWindWorldName)
    {
        OutHLSL += FString::Printf(TEXT("void %s(float3 In_WorldPosition, out float3 Out_Velocity) { float3 UVW = (In_WorldPosition - %s_BoundsMin) / max(%s_BoundsMax - %s_BoundsMin, 0.001); Out_Velocity = %s_Texture.SampleLevel(%s_TextureSampler, UVW, 0).xyz; }\n"),
            *FunctionInfo.InstanceName, *Symbol, *Symbol, *Symbol, *Symbol, *Symbol);
        return true;
    }
    return Super::GetFunctionHLSL(ParamInfo, FunctionInfo, FunctionInstanceIndex, OutHLSL);
}
#endif

void UAscendWindNiagaraDataInterface::BuildShaderParameters(FNiagaraShaderParametersBuilder& ShaderParametersBuilder) const
{
    Super::BuildShaderParameters(ShaderParametersBuilder);
    ShaderParametersBuilder.AddNestedStruct<FBoundsShaderParameters>();
}

void UAscendWindNiagaraDataInterface::SetShaderParameters(const FNiagaraDataInterfaceSetShaderParametersContext& Context) const
{
    // Niagara invokes this on the CDO. All live state must come from Context's proxy.
    const FWindInstanceRT* Data = Context.GetProxy<FWindProxy>().Instances.Find(Context.GetSystemInstanceID());
    FShaderParameters* TextureParameters = Context.GetParameterNestedStruct<FShaderParameters>();
    FBoundsShaderParameters* BoundsParameters = Context.GetParameterNestedStruct<FBoundsShaderParameters>();
    TextureParameters->TextureSize = Data ? Data->Dimensions : FVector3f::ZeroVector;
    TextureParameters->TextureSampler = TStaticSamplerState<SF_Trilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
    BoundsParameters->BoundsMin = Data ? Data->Min : FVector3f::ZeroVector;
    BoundsParameters->BoundsMax = Data ? Data->Max : FVector3f::ZeroVector;
    if (Context.IsResourceBound(&TextureParameters->Texture))
    {
        FRDGBuilder& GraphBuilder = Context.GetGraphBuilder();
        FRDGTextureRef Volume = nullptr;
        FTextureRHIRef TextureRHI = Data && Data->TextureReference.IsValid() ? Data->TextureReference->GetReferencedTexture() : nullptr;
        if (TextureRHI.IsValid())
        {
            Volume = GraphBuilder.FindExternalTexture(TextureRHI);
            if (!Volume)
            {
                Volume = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(TextureRHI, TEXT("AscendWind.NiagaraVolume")));
                GraphBuilder.UseInternalAccessMode(Volume);
                Context.GetRDGExternalAccessQueue().Add(Volume);
            }
        }
        TextureParameters->Texture = Volume ? Volume : Context.GetComputeDispatchInterface().GetBlackTexture(GraphBuilder, ETextureDimension::Texture3D);
    }
}
