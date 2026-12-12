#include "AscendWindNiagaraEditorLibrary.h"

#include "AscendWindNiagaraDataInterface.h"
#include "AssetToolsModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "IAssetTools.h"
#include "NiagaraEmitter.h"
#include "NiagaraDataInterface.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeCustomHlsl.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraNodeInput.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraScript.h"
#include "NiagaraScriptSource.h"
#include "NiagaraSystem.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"

namespace
{
    constexpr TCHAR ModuleFolder[] = TEXT("/Game/Combat/Wind/Modules");
    constexpr TCHAR ModuleName[] = TEXT("NM_ApplyWindField");

    UEdGraphPin* Find(UEdGraphNode* Node, const TCHAR* Name, EEdGraphPinDirection Direction)
    {
        return Node ? Node->FindPin(FName(Name), Direction) : nullptr;
    }

    bool Link(UEdGraphPin* Output, UEdGraphPin* Input)
    {
        if (!Output || !Input) return false;
        Output->MakeLinkTo(Input);
        return true;
    }

    UEdGraphPin* AddSetPin(UEdGraphNode* Node, const FEdGraphPinType& Type, const TCHAR* Name)
    {
        UEdGraphPin* Pin = Node->CreatePin(EGPD_Input, Type, FName(Name));
        Node->Pins.Remove(Pin);
        const int32 AddIndex = Node->Pins.IndexOfByPredicate([](const UEdGraphPin* Existing)
        {
            return Existing && Existing->Direction == EGPD_Input && Existing->PinType.PinSubCategory == TEXT("DynamicAddPin");
        });
        Node->Pins.Insert(Pin, AddIndex == INDEX_NONE ? Node->Pins.Num() : AddIndex);
        return Pin;
    }

    UEdGraphPin* CloneRead(UNiagaraGraph* Target, UEdGraphPin* MapPin, const TCHAR* TemplatePath,
        const FNiagaraTypeDefinition& Type, const TCHAR* NewName, const TCHAR* ExactTemplateName = nullptr,
        const TCHAR* DefaultText = nullptr)
    {
        UNiagaraScript* Template = LoadObject<UNiagaraScript>(nullptr, TemplatePath);
        const UNiagaraScriptSource* TemplateSource = Template ? Cast<UNiagaraScriptSource>(Template->GetLatestSource()) : nullptr;
        if (!TemplateSource || !TemplateSource->NodeGraph) return nullptr;
        for (UEdGraphNode* TemplateNode : TemplateSource->NodeGraph->Nodes)
        {
            if (!TemplateNode || TemplateNode->GetClass()->GetName() != TEXT("NiagaraNodeParameterMapGet")) continue;
            for (UEdGraphPin* TemplatePin : TemplateNode->Pins)
            {
                if (!TemplatePin || TemplatePin->Direction != EGPD_Output ||
                    (ExactTemplateName && TemplatePin->PinName != FName(ExactTemplateName))) continue;
                UObject* PinObject = TemplatePin->PinType.PinSubCategoryObject.Get();
                const bool bTypeMatches = Type.IsDataInterface()
                    ? Cast<UClass>(PinObject) && Cast<UClass>(PinObject)->IsChildOf(UNiagaraDataInterface::StaticClass())
                    : PinObject == Type.GetStruct();
                if (!bTypeMatches) continue;
                UEdGraphNode* Clone = DuplicateObject<UEdGraphNode>(TemplateNode, Target);
                Target->AddNode(Clone, false, false);
                Clone->CreateNewGuid();
                for (UEdGraphPin* Pin : Clone->Pins) if (Pin) Pin->LinkedTo.Reset();
                if (!Link(MapPin, Find(Clone, TEXT("Source"), EGPD_Input))) return nullptr;
                UEdGraphPin* Value = Find(Clone, *TemplatePin->PinName.ToString(), EGPD_Output);
                if (!Value) return nullptr;
                for (UEdGraphPin* Pin : TArray<UEdGraphPin*>(Clone->Pins))
                    if (Pin && Pin->Direction == EGPD_Output && Pin != Value &&
                        Pin->PinType.PinSubCategory != TEXT("DynamicAddPin"))
                        Clone->RemovePin(Pin);
                Value->PinName = FName(NewName);
                if (Type.IsDataInterface())
                {
                    Value->PinType.PinSubCategoryObject = Type.GetClass();
                    for (UEdGraphPin* Pin : Clone->Pins)
                        if (Pin && Pin->Direction == EGPD_Input && Pin->PinType.PinSubCategoryObject == PinObject)
                            Pin->PinType.PinSubCategoryObject = Type.GetClass();
                }
                if (DefaultText)
                    for (UEdGraphPin* Pin : Clone->Pins)
                        if (Pin && Pin->Direction == EGPD_Input && Pin->PinName.IsNone() &&
                            Pin->PinType.PinSubCategoryObject == Value->PinType.PinSubCategoryObject)
                            Pin->DefaultValue = DefaultText;
                return Value;
            }
        }
        return nullptr;
    }
}

UNiagaraScript* UAscendWindNiagaraEditorLibrary::BuildWindForceModule()
{
    const FString Path = FString(ModuleFolder) / ModuleName;
    UNiagaraScript* Script = LoadObject<UNiagaraScript>(nullptr, *(Path + TEXT(".") + ModuleName));
    if (!Script)
    {
        UNiagaraScript* Template = LoadObject<UNiagaraScript>(nullptr,
            TEXT("/Niagara/Modules/Update/Forces/AccelerationForce.AccelerationForce"));
        if (!Template) return nullptr;
        Script = Cast<UNiagaraScript>(FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools")
            .Get().DuplicateAsset(ModuleName, ModuleFolder, Template));
    }
    UNiagaraScriptSource* Source = Script ? Cast<UNiagaraScriptSource>(Script->GetLatestSource()) : nullptr;
    UNiagaraGraph* Graph = Source ? Source->NodeGraph : nullptr;
    if (!Graph) return nullptr;

    UNiagaraNodeInput* MapInput = nullptr;
    UNiagaraNodeOutput* MapOutput = nullptr;
    for (UEdGraphNode* Node : Graph->Nodes)
    {
        if (UNiagaraNodeInput* Candidate = Cast<UNiagaraNodeInput>(Node))
            if (Candidate->Input.GetType() == FNiagaraTypeDefinition::GetParameterMapDef()) MapInput = Candidate;
        if (UNiagaraNodeOutput* Candidate = Cast<UNiagaraNodeOutput>(Node))
            if (Candidate->GetUsage() == ENiagaraScriptUsage::Module) MapOutput = Candidate;
    }
    if (!MapInput || !MapOutput) return nullptr;
    for (UEdGraphNode* Node : TArray<UEdGraphNode*>(Graph->Nodes))
        if (Node && Node != MapInput && Node != MapOutput) Node->DestroyNode();
    MapInput->BreakAllNodeLinks();
    MapOutput->BreakAllNodeLinks();

    UClass* SetterClass = LoadClass<UEdGraphNode>(nullptr, TEXT("/Script/NiagaraEditor.NiagaraNodeParameterMapSet"));
    if (!SetterClass) return nullptr;
    auto* Set = NewObject<UEdGraphNode>(Graph, SetterClass);
    if (!Set) return nullptr;
    Graph->AddNode(Set, false, false); Set->CreateNewGuid(); Set->AllocateDefaultPins();

    UEdGraphPin* InputMap = Find(MapInput, TEXT("Input"), EGPD_Output);
    if (!Link(InputMap, Find(Set, TEXT("Source"), EGPD_Input)) ||
        !Link(Find(Set, TEXT("Dest"), EGPD_Output), Find(MapOutput, TEXT("OutputMap"), EGPD_Input))) return nullptr;

    constexpr TCHAR Acceleration[] = TEXT("/Niagara/Modules/Update/Forces/AccelerationForce.AccelerationForce");
    constexpr TCHAR Curl[] = TEXT("/Niagara/Modules/Update/Forces/CurlNoiseForce.CurlNoiseForce");
    constexpr TCHAR Gravity[] = TEXT("/Niagara/Modules/Update/Forces/GravityForce.GravityForce");
    UEdGraphPin* WindField = CloneRead(Graph, InputMap, Curl,
        FNiagaraTypeDefinition(UAscendWindNiagaraDataInterface::StaticClass()), TEXT("User.WindField"));
    UEdGraphPin* ParticlePosition = CloneRead(Graph, InputMap, Curl,
        FNiagaraTypeDefinition::GetPositionDef(), TEXT("Particles.Position"), TEXT("Particles.Position"));
    UEdGraphPin* ParticleVelocity = CloneRead(Graph, InputMap, Acceleration,
        FNiagaraTypeDefinition::GetVec3Def(), TEXT("Particles.Velocity"));
    UEdGraphPin* CurrentForce = CloneRead(Graph, InputMap, Acceleration,
        FNiagaraTypeDefinition::GetVec3Def(), TEXT("Transient.PhysicsForce"));
    UEdGraphPin* DeltaTime = CloneRead(Graph, InputMap, Gravity,
        FNiagaraTypeDefinition::GetFloatDef(), TEXT("Engine.DeltaTime"));
    UEdGraphPin* VelocityResponse = CloneRead(Graph, InputMap, Gravity,
        FNiagaraTypeDefinition::GetFloatDef(), TEXT("Module.VelocityResponse"), nullptr, TEXT("1.000000"));
    UEdGraphPin* ForceResponse = CloneRead(Graph, InputMap, Gravity,
        FNiagaraTypeDefinition::GetFloatDef(), TEXT("Module.ForceResponse"), nullptr, TEXT("0.500000"));
    if (!WindField || !ParticlePosition || !ParticleVelocity || !CurrentForce || !DeltaTime || !VelocityResponse || !ForceResponse) return nullptr;

    UNiagaraScript* TransformScript = LoadObject<UNiagaraScript>(nullptr,
        TEXT("/Niagara/Functions/Localspace/NF_TransformPosition.NF_TransformPosition"));
    if (!TransformScript) return nullptr;
    UNiagaraNodeFunctionCall* Transform = NewObject<UNiagaraNodeFunctionCall>(Graph);
    Graph->AddNode(Transform, false, false);
    Transform->CreateNewGuid();
    Transform->FunctionScript = TransformScript;
    Transform->FunctionScriptAssetObjectPath = FName(*TransformScript->GetPathName());
    // Assigning FunctionScript directly bypasses AllocateDefaultPins' version setup.
    // Match the exposed version now so reload/compilation cannot change the pins.
    Transform->SelectedScriptVersion = TransformScript->GetExposedVersion().VersionGuid;
    Transform->AllocateDefaultPins();
    // Read the active signature: stale/orphaned pins from another version can
    // silently leave the live input at zero after Niagara refreshes the graph.
    UEdGraphPin* TransformIn = Find(Transform, TEXT("InPosition"), EGPD_Input);
    if (!TransformIn) TransformIn = Find(Transform, TEXT("Position"), EGPD_Input);
    UEdGraphPin* TransformOut = Find(Transform, TEXT("OutPosition"), EGPD_Output);
    if (!TransformOut) TransformOut = Find(Transform, TEXT("Position"), EGPD_Output);
    if (!TransformIn || !TransformOut)
    {
        for (UEdGraphPin* Pin : Transform->Pins)
            UE_LOG(LogTemp, Error, TEXT("Wind Niagara transform pin: %s %d"), *Pin->PinName.ToString(), Pin->Direction);
        return nullptr;
    }
    if (!Link(ParticlePosition, TransformIn)) return nullptr;
    if (UEdGraphPin* SourceSpace = Find(Transform, TEXT("Source Space"), EGPD_Input)) SourceSpace->DefaultValue = TEXT("Simulation");
    if (UEdGraphPin* DestinationSpace = Find(Transform, TEXT("Destination Space"), EGPD_Input)) DestinationSpace->DefaultValue = TEXT("World");
    if (UEdGraphPin* TransformMap = Find(Transform, TEXT("InputMap"), EGPD_Input)) Link(InputMap, TransformMap);

    UNiagaraNodeCustomHlsl* Apply = NewObject<UNiagaraNodeCustomHlsl>(Graph);
    Graph->AddNode(Apply, false, false);
    Apply->CreateNewGuid();
    Apply->OnRenameNode(TEXT("ApplyWindField"));
    Apply->Signature.Inputs = {
        FNiagaraVariable(FNiagaraTypeDefinition(UAscendWindNiagaraDataInterface::StaticClass()), TEXT("WindField")),
        FNiagaraVariable(FNiagaraTypeDefinition::GetPositionDef(), TEXT("WorldPosition")),
        FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("Velocity")),
        FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("Force")),
        FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("DeltaTime")),
        FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("VelocityResponse")),
        FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("ForceResponse"))
    };
    Apply->Signature.Outputs = {
        FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("NewVelocity")),
        FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("NewForce"))
    };
    Apply->AllocateDefaultPins();
    FindFProperty<FStrProperty>(Apply->GetClass(), TEXT("CustomHlsl"))->SetPropertyValue_InContainer(Apply, TEXT(
        "float3 WindMin, WindMax;\n"
        "WindField.GetWindBounds(WindMin, WindMax);\n"
        "float3 WindVelocity = Velocity;\n"
        "if (all(WorldPosition >= WindMin) && all(WorldPosition <= WindMax)) { WindField.SampleWindWorld(WorldPosition, WindVelocity); }\n"
        "float3 DeltaVelocity = WindVelocity - Velocity;\n"
        "NewVelocity = Velocity + DeltaVelocity * saturate(max(VelocityResponse, 0.0) * max(DeltaTime, 0.0));\n"
        "NewForce = Force + DeltaVelocity * max(ForceResponse, 0.0);\n"));
    if (!Link(WindField, Find(Apply, TEXT("WindField"), EGPD_Input)) ||
        !Link(TransformOut, Find(Apply, TEXT("WorldPosition"), EGPD_Input)) ||
        !Link(ParticleVelocity, Find(Apply, TEXT("Velocity"), EGPD_Input)) ||
        !Link(CurrentForce, Find(Apply, TEXT("Force"), EGPD_Input)) ||
        !Link(DeltaTime, Find(Apply, TEXT("DeltaTime"), EGPD_Input)) ||
        !Link(VelocityResponse, Find(Apply, TEXT("VelocityResponse"), EGPD_Input)) ||
        !Link(ForceResponse, Find(Apply, TEXT("ForceResponse"), EGPD_Input)) ||
        !Link(Find(Apply, TEXT("NewVelocity"), EGPD_Output), AddSetPin(Set, ParticleVelocity->PinType, TEXT("Particles.Velocity"))) ||
        !Link(Find(Apply, TEXT("NewForce"), EGPD_Output), AddSetPin(Set, CurrentForce->PinType, TEXT("Transient.PhysicsForce")))) return nullptr;

    Graph->NotifyGraphChanged();
    Script->MarkPackageDirty();
    return Script;
}

int32 UAscendWindNiagaraEditorLibrary::AddWindForceModule(UNiagaraSystem* System)
{
    UNiagaraScript* Module = LoadObject<UNiagaraScript>(nullptr,
        TEXT("/Game/Combat/Wind/Modules/NM_ApplyWindField.NM_ApplyWindField"));
    if (!Module) Module = BuildWindForceModule();
    if (!System || !Module) return 0;
    int32 AddedCount = 0;
    for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
    {
        FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
        UNiagaraScriptSource* Source = Data ? Cast<UNiagaraScriptSource>(Data->GraphSource) : nullptr;
        if (!Source || !Source->NodeGraph || Data->SimTarget != ENiagaraSimTarget::GPUComputeSim) continue;
        UNiagaraNodeOutput* Update = nullptr;
        for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
            if (UNiagaraNodeOutput* Candidate = Cast<UNiagaraNodeOutput>(Node))
                if (Candidate->GetUsage() == ENiagaraScriptUsage::ParticleUpdateScript) { Update = Candidate; break; }
        if (!Update) continue;
        bool bHasSolver = false, bHasModule = false;
        for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
            if (const UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node))
            {
                bHasSolver |= Call->GetFunctionName().Contains(TEXT("SolveForcesAndVelocity"));
                bHasModule |= Call->GetFunctionName().Contains(TEXT("NM_ApplyWindField"));
            }
        if (!bHasSolver || bHasModule) continue;
        if (FNiagaraStackGraphUtilities::AddScriptModuleToStack(Module, *Update, 0)) ++AddedCount;
    }
    if (AddedCount)
    {
        System->RequestCompile(false);
        System->WaitForCompilationComplete();
        System->MarkPackageDirty();
    }
    return AddedCount;
}

TArray<FString> UAscendWindNiagaraEditorLibrary::CompileWindSystem(UNiagaraSystem* System)
{
    TArray<FString> Lines;
    if (!System) { Lines.Add(TEXT("System missing")); return Lines; }
    System->RequestCompile(false);
    System->WaitForCompilationComplete();
    for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
        if (const FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
            Data->ForEachScript([&](const UNiagaraScript* Script)
            {
                if (!Script) return;
                const FNiagaraVMExecutableData& VM = Script->GetVMExecutableData();
                Lines.Add(FString::Printf(TEXT("%s/%s status=%d error=%s"),
                    *Handle.GetName().ToString(), *Script->GetName(),
                    static_cast<int32>(Script->GetLastCompileStatus()), *VM.ErrorMsg));
            });
    return Lines;
}

#include "NiagaraDataInterfaceRenderTarget2D.h"
#include "NiagaraSimulationStageBase.h"
#include "Engine/TextureRenderTarget2D.h"
#include "UObject/UObjectHash.h"

bool UAscendWindNiagaraEditorLibrary::ConfigureFinPreview(UNiagaraSystem* System, UTextureRenderTarget2D* Target)
{
    const bool bCube = System && System->GetPathName() == TEXT("/Game/Prototypes/Fin/NS_InertialCube.NS_InertialCube");
    if (!System || !Target || (!bCube && System->GetPathName() != TEXT("/Game/Prototypes/Fin/NS_Fin.NS_Fin"))) return false;
    UNiagaraScript* Paint = FindObject<UNiagaraScript>(System, TEXT("RenderCircleToGrid"));
    UNiagaraScriptSource* Source = Paint ? Cast<UNiagaraScriptSource>(Paint->GetLatestSource()) : nullptr;
    UNiagaraGraph* Graph = Source ? Source->NodeGraph : nullptr;
    if (!Graph) return false;
    UEdGraphPin *Prev=nullptr, *UV=nullptr, *Result=nullptr, *Map=nullptr;
    for (UEdGraphNode* Node : Graph->Nodes)
    {
        if (auto* Call = Cast<UNiagaraNodeFunctionCall>(Node))
        {
            if (Call->GetFunctionName() == TEXT("GetPreviousVector4Value")) Prev=Find(Call,TEXT("Value"),EGPD_Output);
            if (Call->GetFunctionName() == TEXT("ExecutionIndexToUnit")) UV=Find(Call,TEXT("Unit"),EGPD_Output);
        }
        if (auto* Pin=Find(Node,TEXT("StackContext.RGBA"),EGPD_Input)) Result=Pin;
        if (Cast<UNiagaraNodeInput>(Node)) Map=Find(Node,TEXT("Input"),EGPD_Output);
    }
    if (!Prev || !UV || !Result || !Map) return false;
    auto Float=FNiagaraTypeDefinition::GetFloatDef();
    const TCHAR* Gravity=TEXT("/Niagara/Modules/Update/Forces/GravityForce.GravityForce");
    auto* Time=CloneRead(Graph,Map,Gravity,Float,TEXT("Engine.Time"));
    auto* Dt=CloneRead(Graph,Map,Gravity,Float,TEXT("Engine.DeltaTime"));
    if (!Time || !Dt) return false;
    auto* Step=NewObject<UNiagaraNodeCustomHlsl>(Graph);
    Graph->AddNode(Step,false,false);
    Step->CreateNewGuid();
    Step->OnRenameNode(TEXT("IntegrateFinRay"));
    Step->Signature.Inputs={
        FNiagaraVariable(FNiagaraTypeDefinition::GetVec4Def(),TEXT("Previous")),
        FNiagaraVariable(FNiagaraTypeDefinition::GetVec2Def(),TEXT("UV")),
        FNiagaraVariable(Float,TEXT("Time")), FNiagaraVariable(Float,TEXT("Dt"))};
    Step->Signature.Outputs={FNiagaraVariable(FNiagaraTypeDefinition::GetVec4Def(),TEXT("State"))};
    UEdGraphPin* Motion = nullptr;
    if (bCube)
    {
        const auto Vec = FNiagaraTypeDefinition::GetVec3Def();
        System->GetExposedParameters().AddParameter(FNiagaraVariable(Vec,TEXT("User.Motion")));
        Motion = CloneRead(Graph,Map,TEXT("/Niagara/Modules/Update/Forces/AccelerationForce.AccelerationForce"),Vec,TEXT("User.Motion"));
        if (!Motion) return false;
        Step->Signature.Inputs.Add(FNiagaraVariable(Vec,TEXT("Motion")));
    }
    Step->AllocateDefaultPins();
    FindFProperty<FStrProperty>(Step->GetClass(),TEXT("CustomHlsl"))->SetPropertyValue_InContainer(Step,TEXT(
        "float u = saturate((UV.x*3-0.5)/2); float ray = (UV.y*5-2.5)/2;\n"
        "float cycle = fmod(Time, 5.0); float drive = sin(Time*6.0)*smoothstep(0,0.3,cycle)*(1-smoothstep(2.8,3.2,cycle));\n"
        "float target = drive*u*(26+8*abs(ray)); float omega = lerp(16,6,u)*(1-0.1*abs(ray));\n"
        "float h=min(max(Dt,0),0.08)/4; float y=Previous.y; float v=Previous.w;\n"
        "for(int i=0;i<4;++i){v+=(omega*omega*(target-y)-0.95*omega*v)*h; y+=v*h;}\n"
        "State=float4(-0.004*y*y,y,0,v);"));
    if (bCube)
    {
        FindFProperty<FStrProperty>(Step->GetClass(),TEXT("CustomHlsl"))->SetPropertyValue_InContainer(Step,TEXT(
            "float height=saturate((UV.x*3-0.5)/2); int axis=clamp(int(UV.y*3),0,2);"
            "float goal=Motion[axis]*height; float freq=lerp(22,15,height);"
            "float h=clamp(Dt,0,0.1)/6; float x=Previous.x; float v=Previous.y;"
            "for(int i=0;i<6;++i){v+=(freq*freq*(goal-x)-0.76*freq*v)*h; x+=v*h;}"
            "State=float4(x,v,0,0);"));
        Link(Motion,Find(Step,TEXT("Motion"),EGPD_Input));
    }
    Link(Prev,Find(Step,TEXT("Previous"),EGPD_Input));
    Link(UV,Find(Step,TEXT("UV"),EGPD_Input));
    Link(Time,Find(Step,TEXT("Time"),EGPD_Input));
    Link(Dt,Find(Step,TEXT("Dt"),EGPD_Input));
    Result->BreakAllPinLinks();
    Link(Find(Step,TEXT("State"),EGPD_Output),Result);
    Graph->NotifyGraphChanged();
    Paint->MarkScriptAndSourceDesynchronized(TEXT("Fin spring solver"), Paint->GetExposedVersion().VersionGuid);
    for (auto& Handle : System->GetEmitterHandles())
    {
        auto* Data=Handle.GetEmitterData();
        auto Stages=Data->GetSimulationStages();
        if (Stages.Num()!=4) return false;
        Stages[1]->SetEnabled(false);
        Stages[2]->SetEnabled(false);
    }
    FNiagaraVariable Tex(bCube ? FNiagaraTypeDefinition::GetUTextureRenderTargetDef() : FNiagaraTypeDefinition(UTextureRenderTarget2D::StaticClass()),TEXT("User.FinOffsets"));
    auto& Store=System->GetExposedParameters();
    Store.AddParameter(Tex);
    Store.SetUObject(Target,Tex);
    ForEachObjectWithOuter(System,[&](UObject* Object)
    {
        if(auto* RT=Cast<UNiagaraDataInterfaceRenderTarget2D>(Object))
        {
            RT->RenderTargetUserParameter.Parameter=Tex;
            RT->Size=Target->GetSurfaceWidth() > 0 ? FIntPoint(Target->SizeX,Target->SizeY) : FIntPoint(3,5);
            RT->bInheritUserParameterSettings=true;
        }
    },true);
    System->RequestCompile(true);
    System->WaitForCompilationComplete();
    System->MarkPackageDirty();
    return true;
}


UNiagaraScript* UAscendWindNiagaraEditorLibrary::BuildMeshLaunchModule(UNiagaraSystem* System, UTextureRenderTarget2D* Target)
{
    if (!System || !Target) return nullptr;
    const FNiagaraTypeDefinition RTType(UNiagaraDataInterfaceRenderTarget2D::StaticClass());
    FNiagaraVariable RTVar(RTType,TEXT("User.ParticleAtlas"));
    FNiagaraVariable TexVar(FNiagaraTypeDefinition::GetUTextureRenderTargetDef(),TEXT("User.MeshOffsets"));
    auto& Store=System->GetExposedParameters();
    Store.AddParameter(TexVar);
    Store.SetUObject(Target,TexVar);
    Store.AddParameter(RTVar);
    auto* RT=NewObject<UNiagaraDataInterfaceRenderTarget2D>(System);
    RT->RenderTargetUserParameter.Parameter=TexVar;
    RT->bInheritUserParameterSettings=true;
    Store.SetDataInterface(RT,RTVar);
    System->MarkPackageDirty();
    constexpr TCHAR Base[]=TEXT("/Niagara/Modules/Update/Forces/AccelerationForce.AccelerationForce");
    constexpr TCHAR Curl[]=TEXT("/Niagara/Modules/Update/Forces/CurlNoiseForce.CurlNoiseForce");
    constexpr TCHAR Gravity[]=TEXT("/Niagara/Modules/Update/Forces/GravityForce.GravityForce");
    const TCHAR* Folder=TEXT("/Game/Prototypes/MeshLaunch");
    UNiagaraScript* Script=LoadObject<UNiagaraScript>(nullptr,TEXT("/Game/Prototypes/MeshLaunch/NM_FlightAndSpring.NM_FlightAndSpring"));
    if(!Script)
        Script=Cast<UNiagaraScript>(FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get().DuplicateAsset(TEXT("NM_FlightAndSpring"),Folder,LoadObject<UNiagaraScript>(nullptr,Base)));
    auto* Source=Script?Cast<UNiagaraScriptSource>(Script->GetLatestSource()):nullptr;
    UNiagaraGraph* Graph=Source?Source->NodeGraph.Get():nullptr;
    if (!Graph) return nullptr;
    UNiagaraNodeInput* In=nullptr;
    UNiagaraNodeOutput* Out=nullptr;
    for (auto* Node:TArray<UEdGraphNode*>(Graph->Nodes))
    {
        if(auto* I=Cast<UNiagaraNodeInput>(Node); I && I->Input.GetType()==FNiagaraTypeDefinition::GetParameterMapDef()) In=I;
        else if(auto* O=Cast<UNiagaraNodeOutput>(Node); O && O->GetUsage()==ENiagaraScriptUsage::Module) Out=O;
        else Node->DestroyNode();
    }
    if(!In || !Out) return nullptr;
    In->BreakAllNodeLinks(); Out->BreakAllNodeLinks();
    auto* Setter=NewObject<UEdGraphNode>(Graph,LoadClass<UEdGraphNode>(nullptr,TEXT("/Script/NiagaraEditor.NiagaraNodeParameterMapSet")));
    Graph->AddNode(Setter,false,false); Setter->CreateNewGuid(); Setter->AllocateDefaultPins();
    auto* Map=Find(In,TEXT("Input"),EGPD_Output);
    Link(Map,Find(Setter,TEXT("Source"),EGPD_Input));
    Link(Find(Setter,TEXT("Dest"),EGPD_Output),Find(Out,TEXT("OutputMap"),EGPD_Input));
    const auto Vec=FNiagaraTypeDefinition::GetVec3Def();
    const auto Pos=FNiagaraTypeDefinition::GetPositionDef();
    const auto Float=FNiagaraTypeDefinition::GetFloatDef();
    auto* Step=NewObject<UNiagaraNodeCustomHlsl>(Graph);
    Graph->AddNode(Step,false,false); Step->CreateNewGuid(); Step->OnRenameNode(TEXT("AdvanceMeshParticle"));
    struct FInput { const TCHAR* Pin; const TCHAR* Attribute; FNiagaraTypeDefinition Type; const TCHAR* Template; };
    TArray<FInput> Inputs={
        {TEXT("Atlas"),TEXT("User.ParticleAtlas"),RTType,Curl}, {TEXT("Dt"),TEXT("Engine.DeltaTime"),Float,Gravity},
        {TEXT("P"),TEXT("Particles.Position"),Pos,Curl}, {TEXT("V"),TEXT("Particles.Velocity"),Vec,Base},
        {TEXT("OldState"),TEXT("Particles.FlightState"),Vec,Base}, {TEXT("Spring"),TEXT("Particles.Spring"),Vec,Base}};
    struct FOutput {const TCHAR* Pin; const TCHAR* Attribute; FNiagaraTypeDefinition Type;};
    TArray<FOutput> Outputs={
        {TEXT("NewP"),TEXT("Particles.Position"),Pos},{TEXT("NewV"),TEXT("Particles.Velocity"),Vec},
        {TEXT("State"),TEXT("Particles.FlightState"),Vec},{TEXT("NewSpring"),TEXT("Particles.Spring"),Vec},
        {TEXT("Orientation"),TEXT("Particles.MeshOrientation"),FNiagaraTypeDefinition::GetQuatDef()},
        {TEXT("Shape"),TEXT("Particles.MeshIndex"),FNiagaraTypeDefinition::GetIntDef()},
        {TEXT("Data"),TEXT("Particles.DynamicMaterialParameter"),FNiagaraTypeDefinition::GetVec4Def()}};
    for(auto& I:Inputs) Step->Signature.Inputs.Emplace(I.Type,I.Pin);
    for(auto& O:Outputs) Step->Signature.Outputs.Emplace(O.Type,O.Pin);
    Step->AllocateDefaultPins();
    for(auto& I:Inputs)
    {
        auto* Value=CloneRead(Graph,Map,I.Template,I.Type,I.Attribute,I.Type==Pos?TEXT("Particles.Position"):nullptr);
        if(!Link(Value,Find(Step,I.Pin,EGPD_Input))) return nullptr;
    }
    for(auto& O:Outputs)
    {
        auto* Value=Find(Step,O.Pin,EGPD_Output);
        if(!Value || !Link(Value,AddSetPin(Setter,Value->PinType,O.Attribute))) return nullptr;
    }
    FindFProperty<FStrProperty>(Step->GetClass(),TEXT("CustomHlsl"))->SetPropertyValue_InContainer(Step,TEXT(R"(
NewP=P; NewV=V; State=OldState; NewSpring=Spring; Orientation=float4(0,0,0,1); Shape=0; Data=0;
#if GPU_SIMULATION
// All four particles burst together; retain the atlas index for their entire lifetime.
if(State.x<0.5) {
    int slot=ExecIndex()%4;
    State=float3(slot+1,0,slot%2==0?2.8+.4*slot:0);
    NewSpring=float3(0,-100-slot*12,0);
    NewP=float3((slot-1.5)*18,0,54);
    NewV=float3((slot-1.5)*78, (slot%2==0?-1:1)*31,390+slot*38);
}
int id=int(State.x)-1;
Shape=id%2;
float spin=(id%2==0?1:-1)*(2.4+.2*id);
float dt=clamp(Dt,0,0.08);
float3 axis=Shape==0?float3(0,1,0):normalize(float3(.65,1,.25));
for(int n=0;n<6;n++) {
    float h=dt/6;
    NewV.z-=980*h;
    NewP+=NewV*h;
    float support=22;
    float impactSpeed=0;
    bool airborne;
    if(Shape==0) {
        // Rounded 52 cm cube, mesh scale 0.6. Cross-section is a square
        // with a circular bevel. Rotation about Y keeps the contact solve planar.
        float core=10.8, bevel=4.8, invI=1.0/162.24;
        float omega=State.z;
        State.y+=omega*h;
        float sn=sin(State.y), cs=cos(State.y);
        support=core*(abs(sn)+abs(cs))+bevel;
        airborne=NewP.z>support+.025;
        if(!airborne) {
            NewP.z=max(NewP.z,support);
            float rx=core*(sign(sn)*cs-sign(cs)*sn);
            float normalSpeed=NewV.z-omega*rx;
            float j=max(0.,-(1+(normalSpeed < -80 ? .17 : 0))*normalSpeed/(1+rx*rx*invI));
            impactSpeed=normalSpeed < -32 ? -normalSpeed : 0;
            NewV.z+=j;
            omega-=rx*j*invI;
            float slip=NewV.x-omega*support;
            float jt=clamp(-slip/(1+support*support*invI),-.62*j,.62*j);
            NewV.x+=jt;
            omega-=support*jt*invI;
            NewV.y*=exp(-8*h);
            float flat=round(State.y/1.57079633)*1.57079633;
            if(abs(State.y-flat)<.028 && abs(omega)<1.25 && abs(NewV.z)<22) {
                State.y=flat; omega=0; NewP.z=core+bevel; NewV.z=0;
                NewV.xy*=exp(-14*h);
            }
        }
        State.z=omega;
    } else {
        airborne=NewP.z>support+.3;
        if(NewP.z<=support && NewV.z<0) {
            impactSpeed=abs(NewV.z)>30?-NewV.z:0;
            NewP.z=support;
            NewV.z=abs(NewV.z)>65?-NewV.z*.29:0;
            NewV.xy*=exp(-16*h);
        }
        if(airborne) State.y+=h*spin;
    }
    if(Shape==1) {
        // Two serial bending modes. Spring.xy are mid-span displacement and
        // velocity; Spring.z and State.z are the distal pair.
        float3 upLocal=float3(0,0,1)*cos(State.y)-cross(axis,float3(0,0,1))*sin(State.y)
            +axis*axis.z*(1-cos(State.y));
        float drive=airborne?clamp(-NewV.z*.058*upLocal.z-spin*7,-26,26):0;
        NewSpring.y-=impactSpeed*.66*upLocal.z;
        NewSpring.y+=(120*(drive-NewSpring.x)-7.5*NewSpring.y)*h;
        NewSpring.x+=NewSpring.y*h;
        State.z+=(68*(1.36*NewSpring.x-NewSpring.z)-5.4*State.z)*h;
        NewSpring.z+=State.z*h;
    } else {
        // Axial compression on contact and lateral shear have different
        // frequencies, so the upper half keeps moving after the base hits.
        float goal=airborne?clamp(-NewV.z*.041,-12,17):0;
        NewSpring.y-=impactSpeed*.82;
        NewSpring.y+=(170*(goal-NewSpring.x)-7.6*NewSpring.y)*h;
        NewSpring.x+=NewSpring.y*h;
        NewSpring.z+=impactSpeed*.032*sign(NewV.x);
        NewSpring.z=lerp(NewSpring.z,airborne?-NewV.x*.071:0,1-exp(-7*h));
    }
}
Orientation=float4(axis*sin(State.y*.5),cos(State.y*.5));
Data=float4((id+.5)/4.0,0,0,0);
Atlas.SetRenderTargetValue(true,id,0,float4(NewSpring.x,NewSpring.z,State.y,NewP.z));
#endif
)"));
    Graph->NotifyGraphChanged();
    Script->MarkScriptAndSourceDesynchronized(TEXT("Mesh particle flight"),Script->GetExposedVersion().VersionGuid);
    Script->MarkPackageDirty();
    return Script;
}

