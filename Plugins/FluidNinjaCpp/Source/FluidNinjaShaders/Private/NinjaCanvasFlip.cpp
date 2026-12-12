#include "NinjaCanvasFlip.h"
#include "PixelShaderUtils.h"
#include "RenderGraphUtils.h"

class FNinjaCanvasFlipPS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FNinjaCanvasFlipPS);
    SHADER_USE_PARAMETER_STRUCT(FNinjaCanvasFlipPS,FGlobalShader);
public:
    class FStage : SHADER_PERMUTATION_INT("FLIP_STAGE",11);
    using FPermutationDomain = TShaderPermutationDomain<FStage>;
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
        SHADER_PARAMETER(FVector4f, Step)
        SHADER_PARAMETER(FVector4f, Gather)
        SHADER_PARAMETER(float, Gravity)
        SHADER_PARAMETER(FIntPoint, Extent)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Source)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Particle)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Weight)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Before)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Grid)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Pressure)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()
};
IMPLEMENT_GLOBAL_SHADER(FNinjaCanvasFlipPS,"/Project/NinjaCanvasFlip.usf","MainPS",SF_Pixel);

void StepNinjaCanvasFlip(FRHICommandListImmediate& Cmd,const FTextureRHIRef& Canvas,const FTextureRHIRef& Markers,
    const FTextureRHIRef& Mass,FVector4f Step,float Gravity,int32 Iterations,const FTextureRHIRef& ParticleGrid,const FTextureRHIRef& Feedback,FVector4f Gather)
{
    FRDGBuilder Graph(Cmd);
    auto External=[&](const FTextureRHIRef& T,const TCHAR* Name){return Graph.RegisterExternalTexture(CreateRenderTarget(T,Name));};
    auto Src=External(Canvas,TEXT("NinjaCanvas"));
    const bool ExternalParticles = ParticleGrid.IsValid();
    auto P=External(ExternalParticles ? ParticleGrid : Markers,TEXT("FlipParticles"));
    auto W=ExternalParticles ? P : External(Mass,TEXT("FlipWeight"));
    const FIntPoint Size=Src->Desc.Extent;
    auto Temp=[&](const TCHAR* Name,EPixelFormat Format=PF_FloatRGBA){
        return Graph.CreateTexture(FRDGTextureDesc::Create2D(Size,Format,FClearValueBinding::Black,
            TexCreate_RenderTargetable|TexCreate_ShaderResource),Name);
    };
    auto Before=Temp(TEXT("FlipP2G")), Grid=Temp(TEXT("FlipForcedGrid"));
    auto Pressure=Temp(TEXT("FlipPressure"),PF_R16F), Scratch=Temp(TEXT("FlipJacobi"),PF_R16F);
    auto Pass=[&](int Stage,FRDGTextureRef Output){
        auto* Params=Graph.AllocParameters<FNinjaCanvasFlipPS::FParameters>();
        Params->Gather=Gather; Params->Step=Step; Params->Gravity=Gravity; Params->Extent=Size;
        Params->Source=Src; Params->Particle=P; Params->Weight=W; Params->Before=Before;
        Params->Grid=Grid; Params->Pressure=Pressure;
        Params->RenderTargets[0]=FRenderTargetBinding(Output,ERenderTargetLoadAction::ENoAction);
        FNinjaCanvasFlipPS::FPermutationDomain Perm; Perm.Set<FNinjaCanvasFlipPS::FStage>(Stage);
        auto* Map=GetGlobalShaderMap(GMaxRHIFeatureLevel);
        TShaderMapRef<FNinjaCanvasFlipPS> Shader(Map,Perm);
        ClearUnusedGraphResources(Shader,Params);
        FPixelShaderUtils::AddFullscreenPass(Graph,Map,RDG_EVENT_NAME("Ninja FLIP %d",Stage),Shader,Params,FIntRect(FIntPoint::ZeroValue,Size));
    };
    if (ExternalParticles) { Before=P; Pass(8,Grid); }
    else { Pass(0,Before); Pass(1,Grid); }
    AddClearRenderTargetPass(Graph,Pressure,FLinearColor::Black);
    for(int i=0;i<Iterations;++i){Pass(2,Scratch);Swap(Scratch,Pressure);}
    auto Projected=Temp(TEXT("FlipProjected")); Pass(3,Projected); Grid=Projected;
    if (ExternalParticles)
    {
        Pass(9,External(Feedback,TEXT("NinjaParticleFeedback")));
        Pass(10,Src);
        Graph.Execute();
        return;
    }
    auto Moved=Temp(TEXT("FlipMoved")); Pass(4,Moved); P=Moved;
    auto NextP=Temp(TEXT("FlipNewMarkers")), NextW=Temp(TEXT("FlipNewMass"));
    Pass(5,NextP); Pass(6,NextW);
    P=NextP; W=NextW; Pass(7,Src);
    AddCopyTexturePass(Graph,NextP,External(Markers,TEXT("FlipMarkers")));
    AddCopyTexturePass(Graph,NextW,External(Mass,TEXT("FlipWeight")));
    Graph.Execute();
}
