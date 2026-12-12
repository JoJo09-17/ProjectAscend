#include "Energy/AscendEnergyEditorLibrary.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "IAssetTools.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraCommon.h"
#include "NiagaraConstants.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraDataInterfaceParticleRead.h"
#include "NiagaraDataInterfaceCamera.h"
#include "NiagaraEmitter.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraNodeCustomHlsl.h"
#include "NiagaraNodeWithDynamicPins.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraMeshRendererProperties.h"
#include "NiagaraScript.h"
#include "NiagaraScriptSource.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemFactoryNew.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"

#define LOCTEXT_NAMESPACE "AscendEnergyEditorLibrary"

namespace
{
    bool EncodeArrowCanvasParticles(UNiagaraSystem& System, FName TrailEmitter)
    {
        auto* Handle = System.GetEmitterHandles().FindByPredicate([&](const auto& H) { return H.GetName() == TrailEmitter; });
        if (!Handle) return false;
        auto* Source = Cast<UNiagaraScriptSource>(Handle->GetEmitterData()->GraphSource);
        auto* Module = LoadObject<UNiagaraScript>(nullptr, TEXT("/Game/FluidNinjaLive/Core/Niagara/Modules/Set2DVelocityColor.Set2DVelocityColor"));
        if (!Source || !Source->NodeGraph || !Module) return false;
        for (const UEdGraphNode* Node : Source->NodeGraph->Nodes)
            if (const auto* Call = Cast<UNiagaraNodeFunctionCall>(Node); Call && Call->FunctionScript == Module) return true;
        UNiagaraNodeOutput* Output = nullptr;
        for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
            if (auto* Candidate = Cast<UNiagaraNodeOutput>(Node); Candidate && Candidate->GetUsage() == ENiagaraScriptUsage::ParticleUpdateScript)
            {
                Output = Candidate;
                break;
            }
        auto* Call = Output ? FNiagaraStackGraphUtilities::AddScriptModuleToStack(Module, *Output) : nullptr;
        if (!Call) return false;
        const auto Camera = FNiagaraParameterHandle::CreateModuleParameterHandle(TEXT("Camera Query"));
        const auto Alias = FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(Camera, Call);
        auto& Pin = FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(*Call, Alias,
            FNiagaraTypeDefinition(UNiagaraDataInterfaceCamera::StaticClass()), FGuid(), FGuid());
        UNiagaraDataInterface* DI = nullptr;
        FNiagaraStackGraphUtilities::SetDataInterfaceValueForFunctionInput(Pin, UNiagaraDataInterfaceCamera::StaticClass(),
            TEXT("Camera Query"), DI);
        Call->PostEditChange();
        System.RequestCompile(true);
        System.WaitForCompilationComplete();
        System.MarkPackageDirty();
        return DI != nullptr;
    }
}
bool UAscendEnergyEditorLibrary::ConfigureBlastStepTrail(UNiagaraSystem* Copy)
{
    if (!Copy || Copy->GetName() != TEXT("NS_Archer_BlastStep_Retreat") || Copy->GetEmitterHandles().Num() != 3) return false;
    Copy->Modify();
    {
        TSet<FGuid> Heads;
        for (const auto& H : Copy->GetEmitterHandles())
            for (auto* Renderer : H.GetEmitterData()->GetRenderers())
                if (Renderer && Renderer->IsA<UNiagaraMeshRendererProperties>()) Heads.Add(H.GetId());
        if (Heads.Num() != 1) return false;
        Copy->RemoveEmitterHandlesById(Heads);
    }
    Copy->RequestCompile(false);
    Copy->WaitForCompilationComplete();
    Copy->MarkPackageDirty();
    return true;
}

bool UAscendEnergyEditorLibrary::ConfigureArrowCanvasEmitters(UNiagaraSystem* ImpactCopy, UNiagaraSystem* FlightSystem, FName TrailEmitter)
{
    if (!ImpactCopy || !FlightSystem || ImpactCopy == FlightSystem) return false;
    const FName BurstName(TEXT("HiddenParticlesUsedAsNinjaInput"));
    const auto& Handles = ImpactCopy->GetEmitterHandles();
    const auto* Burst = Handles.FindByPredicate([&](const auto& H) { return H.GetName() == BurstName; });
    const auto* Writer = Handles.FindByPredicate([](const auto& H) { return H.GetName() == TEXT("NE_ParticleCaptureBasic"); });
    const auto* Trail = FlightSystem->GetEmitterHandles().FindByPredicate([&](const auto& H) { return H.GetName() == TrailEmitter; });
    if (Writer && !Burst && Trail) return EncodeArrowCanvasParticles(*ImpactCopy, TrailEmitter);
    if (Handles.Num() != 2 || !Burst || !Writer || !Trail || Trail->GetEmitterData()->bLocalSpace) return false;
    const FGuid BurstId = Burst->GetId();
    TArray<UObject*> Objects;
    GetObjectsWithOuter(Writer->GetInstance().Emitter, Objects, true);
    int32 Readers = 0;
    for (UObject* Object : Objects)
    {
        auto* Reader = Cast<UNiagaraDataInterfaceParticleRead>(Object);
        if (Reader && Reader->EmitterBinding.EmitterName == BurstName)
        {
            Reader->Modify();
            Reader->EmitterBinding.EmitterName = TrailEmitter;
            ++Readers;
        }
    }
    if (!Readers) return false;
    ImpactCopy->Modify();
    FlightSystem->GetExposedParameters().CopyParametersTo(ImpactCopy->GetExposedParameters(), true);
    ImpactCopy->RemoveEmitterHandlesById({BurstId});
    for (const auto& Handle : FlightSystem->GetEmitterHandles())
    {
        const FGuid Id = FNiagaraEditorUtilities::AddEmitterToSystem(*ImpactCopy,
            *Handle.GetInstance().Emitter, Handle.GetInstance().Version);
        auto* Copy = ImpactCopy->GetEmitterHandles().FindByPredicate([&](const auto& H) { return H.GetId() == Id; });
        if (!Copy) return false;
        Copy->GetEmitterData()->RemoveParent();
        Copy->SetName(Handle.GetName(), *ImpactCopy);
        if (Handle.GetName() == TrailEmitter) Copy->GetEmitterData()->SimTarget = ENiagaraSimTarget::GPUComputeSim;
    }
    return EncodeArrowCanvasParticles(*ImpactCopy, TrailEmitter);
}

int32 UAscendEnergyEditorLibrary::UseComponentOriginForMeshLocation(UNiagaraSystem* System)
{
	if (!System) return 0;
	int32 Matched = 0;
	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		auto* Source = Data ? Cast<UNiagaraScriptSource>(Data->GraphSource) : nullptr;
		if (!Source || !Source->NodeGraph) continue;
		for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
		{
			auto* Call = Cast<UNiagaraNodeFunctionCall>(Node);
			if (!Call || !Call->FunctionScript) continue;
			const FName ScriptName = Call->FunctionScript->GetFName();
			if (ScriptName != TEXT("SkeletalMeshLocation") && ScriptName != TEXT("StaticMeshLocation")) continue;
			// Initialize Particle already uses the Niagara component's origin. Sampling the
			// character mesh here overwrites it even when the component is attached to a weapon.
			FNiagaraStackGraphUtilities::SetModuleIsEnabled(*Call, false);
			++Matched;
		}
	}
	if (Matched)
	{
		System->RequestCompile(false);
		System->WaitForCompilationComplete();
		System->MarkPackageDirty();
	}
	return Matched;
}

namespace
{
	/** Appends a readable dump of one graph: every node, its pins, and where the pins link to. */	void DescribeGraph(const UEdGraph* Graph, const FString& Label, TArray<FString>& Out)
	{
		if (!Graph)
		{
			Out.Add(FString::Printf(TEXT("[%s] <no graph>"), *Label));
			return;
		}
		Out.Add(FString::Printf(TEXT("[%s] nodes=%d"), *Label, Graph->Nodes.Num()));
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node)
			{
				continue;
			}
			FString Header = Node->GetClass()->GetName();
			if (const UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node))
			{
				Header += FString::Printf(TEXT(" '%s'"), *Call->GetFunctionName());
			}
			else if (const UNiagaraNodeOutput* Output = Cast<UNiagaraNodeOutput>(Node))
			{
				Header += FString::Printf(TEXT(" usage=%s"), *UEnum::GetValueAsString(Output->GetUsage()));
			}
			Out.Add(FString::Printf(TEXT("  %s"), *Header));
			if (const UNiagaraNodeCustomHlsl* Hlsl = Cast<UNiagaraNodeCustomHlsl>(Node))
			{
				Out.Add(FindFProperty<FStrProperty>(Hlsl->GetClass(), TEXT("CustomHlsl"))->GetPropertyValue_InContainer(Hlsl));
			}

			for (const UEdGraphPin* Pin : Node->Pins)
			{
				if (!Pin || Pin->Direction != EGPD_Input)
				{
					continue;
				}
				TArray<FString> Sources;
				for (const UEdGraphPin* Linked : Pin->LinkedTo)
				{
					if (!Linked || !Linked->GetOwningNode())
					{
						continue;
					}
					FString SourceNode = Linked->GetOwningNode()->GetClass()->GetName();
					if (const UNiagaraNodeFunctionCall* SourceCall =
						Cast<UNiagaraNodeFunctionCall>(Linked->GetOwningNode()))
					{
						SourceNode = SourceCall->GetFunctionName();
					}
					Sources.Add(FString::Printf(TEXT("%s.%s"), *SourceNode, *Linked->PinName.ToString()));
				}
				if (Sources.Num() == 0 && Pin->DefaultValue.IsEmpty())
				{
					continue;
				}
				Out.Add(FString::Printf(TEXT("      in %s <- %s%s"),
					*Pin->PinName.ToString(),
					Sources.Num() > 0 ? *FString::Join(Sources, TEXT(", ")) : TEXT("(default)"),
					Pin->DefaultValue.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [%s]"), *Pin->DefaultValue)));
			}
		}
	}

	/** Collects every graph reachable from a Niagara object. */
	void CollectGraphs(UObject* Object, TArray<TPair<FString, const UEdGraph*>>& Out)
	{
		if (const UNiagaraScript* Script = Cast<UNiagaraScript>(Object))
		{
			if (const UNiagaraScriptSource* Source = Cast<UNiagaraScriptSource>(Script->GetLatestSource()))
			{
				Out.Emplace(Script->GetName(), Source->NodeGraph);
			}
		}
		else if (const UNiagaraEmitter* Emitter = Cast<UNiagaraEmitter>(Object))
		{
			if (const FVersionedNiagaraEmitterData* Data = Emitter->GetLatestEmitterData())
			{
				Data->ForEachScript([&](const UNiagaraScript* Script)
				{
					if (const UNiagaraScriptSource* Source = Cast<UNiagaraScriptSource>(Script->GetLatestSource()))
					{
						Out.Emplace(FString::Printf(TEXT("%s/%s"), *Emitter->GetName(), *Script->GetName()),
							Source->NodeGraph);
					}
				});
			}
		}
		else if (const UNiagaraSystem* System = Cast<UNiagaraSystem>(Object))
		{
			for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
			{
				// An inherited emitter is resolved through the handle; the raw instance may be null.
				if (UNiagaraEmitter* HandleEmitter = Handle.GetInstance().Emitter)
				{
					CollectGraphs(HandleEmitter, Out);
				}
			}
		}
	}
}

TArray<FString> UAscendEnergyEditorLibrary::DescribeNiagaraScriptGraph(UObject* ScriptOrEmitterOrSystem)
{
	TArray<FString> Lines;
	if (!ScriptOrEmitterOrSystem)
	{
		Lines.Add(TEXT("<null>"));
		return Lines;
	}
	TArray<TPair<FString, const UEdGraph*>> Graphs;
	CollectGraphs(ScriptOrEmitterOrSystem, Graphs);
	if (Graphs.Num() == 0)
	{
		Lines.Add(FString::Printf(TEXT("%s: no graph reachable"), *GetNameSafe(ScriptOrEmitterOrSystem)));
		return Lines;
	}
	for (const TPair<FString, const UEdGraph*>& Entry : Graphs)
	{
		DescribeGraph(Entry.Value, Entry.Key, Lines);
	}
	return Lines;
}

FString UAscendEnergyEditorLibrary::GetNiagaraGpuShaderText(UNiagaraSystem* System)
{
	FString Result;
	if (System)
		for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
			if (const FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
				Data->ForEachScript([&](const UNiagaraScript* Script)
				{
					if (Script) Result += Script->GetVMExecutableData().LastHlslTranslationGPU;
				});
	return Result;
}

bool UAscendEnergyEditorLibrary::ConfigureProjectileCanvasCapture(UNiagaraSystem* System)
{
	if (!System) return false;
	const FString Folder = TEXT("/Game/FluidNinjaLive/FluidProjectile");
	const FString Name = TEXT("WriteParticlesToPlayerCanvas");
	const FString Path = Folder / Name;
	UNiagaraScript* Module = LoadObject<UNiagaraScript>(nullptr, *(Path + TEXT(".") + Name));
	if (!Module)
	{
		UNiagaraScript* Original = LoadObject<UNiagaraScript>(nullptr,
			TEXT("/Game/FluidNinjaLive/Core/Niagara/Modules/WriteParticlesToGridBasic.WriteParticlesToGridBasic"));
		if (!Original) return false;
		Module = Cast<UNiagaraScript>(FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools")
			.Get().DuplicateAsset(Name, Folder, Original));
	}
	UNiagaraScriptSource* Source = Module ? Cast<UNiagaraScriptSource>(Module->GetLatestSource()) : nullptr;
	if (!Source || !Source->NodeGraph) return false;
	UNiagaraGraph* Graph = Source->NodeGraph;
	UNiagaraNodeCustomHlsl* Projection = nullptr;
	UNiagaraNodeFunctionCall* OldProjection = nullptr;
	UEdGraphPin* MapSource = nullptr;
	UEdGraphPin* Particle = nullptr;
	UEdGraphPin* Camera = nullptr;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node))
		{
			if (Call->GetFunctionName() == TEXT("ProjectToPlayerCanvas")) Projection = Cast<UNiagaraNodeCustomHlsl>(Call);
			if (Call->GetFunctionName() == TEXT("ViewRayToEmitterPlane_Static")) OldProjection = Call;
		}
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin->Direction != EGPD_Output) continue;
			if (Pin->PinName == TEXT("Local.Module.ParticleWorldPosition")) Particle = Pin;
			if (Pin->PinName == TEXT("Local.Module.CameraPositionWorld")) Camera = Pin;
		}
	}
	if (!Projection)
	{
		if (!OldProjection || !Particle || !Camera) return false;
		for (UEdGraphPin* Pin : Particle->GetOwningNode()->Pins)
		{
			if (Pin->Direction == EGPD_Input && Pin->PinName == TEXT("Source") && !Pin->LinkedTo.IsEmpty())
				MapSource = Pin->LinkedTo[0];
		}
		if (!MapSource) return false;
		Projection = NewObject<UNiagaraNodeCustomHlsl>(Graph);
		Graph->AddNode(Projection, false, false);
		Projection->CreateNewGuid();
		Projection->OnRenameNode(TEXT("ProjectToPlayerCanvas"));
		TMap<FName, UEdGraphPin*> InputSources;
		const auto Input = [&](FName PinName, FName UserName, const FNiagaraTypeDefinition& Type)
		{
			// Clone a getter of the same type, preserving its default-pin GUID pair. The Niagara
			// dynamic-pin helpers are private to NiagaraEditor and cannot be linked from a game DLL.
			UEdGraphPin* TemplatePin = nullptr;
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				if (Node->GetClass()->GetName() != TEXT("NiagaraNodeParameterMapGet")) continue;
				for (UEdGraphPin* Pin : Node->Pins)
					if (Pin->Direction == EGPD_Output && Pin->PinType.PinSubCategoryObject == Type.GetStruct()) TemplatePin = Pin;
			}
			check(TemplatePin);
			UEdGraphNode* Get = DuplicateObject<UEdGraphNode>(TemplatePin->GetOwningNode(), Graph);
			Get->CreateNewGuid();
			Graph->AddNode(Get, false, false);
			for (UEdGraphPin* Pin : Get->Pins) Pin->LinkedTo.Reset();
			Get->FindPinChecked(TEXT("Source"), EGPD_Input)->MakeLinkTo(MapSource);
			UEdGraphPin* Value = Get->FindPinChecked(TemplatePin->PinName, EGPD_Output);
			Value->PinName = UserName;
			Projection->Signature.Inputs.Add(FNiagaraVariable(Type, PinName));
			InputSources.Add(PinName, Value);
		};
		Input(TEXT("CanvasOrigin"), TEXT("User.NinjaCanvasOrigin"), FNiagaraTypeDefinition::GetVec3Def());
		Input(TEXT("CanvasNormal"), TEXT("User.NinjaCanvasNormal"), FNiagaraTypeDefinition::GetVec3Def());
		Input(TEXT("WorldToCanvas"), TEXT("User.NinjaWorldToCanvas"), FNiagaraTypeDefinition::GetMatrix4Def());
		Input(TEXT("Enabled"), TEXT("User.NinjaCanvasEnabled"), FNiagaraTypeDefinition::GetFloatDef());
		Projection->Signature.Inputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("ParticleWorld")));
		Projection->Signature.Inputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("CameraWorld")));
		InputSources.Add(TEXT("ParticleWorld"), Particle);
		InputSources.Add(TEXT("CameraWorld"), Camera);
		Projection->Signature.Outputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetVec2Def(), TEXT("UV")));
		Projection->Signature.Outputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("WorldPosition")));
		Projection->AllocateDefaultPins();
		for (const auto& Pair : InputSources) Projection->FindPinChecked(Pair.Key, EGPD_Input)->MakeLinkTo(Pair.Value);
		for (const auto& Output : {TPair<FName, FNiagaraTypeDefinition>(TEXT("UV"), FNiagaraTypeDefinition::GetVec2Def()),
			TPair<FName, FNiagaraTypeDefinition>(TEXT("WorldPosition"), FNiagaraTypeDefinition::GetVec3Def())})
		{
			UEdGraphPin* NewPin = Projection->FindPinChecked(Output.Key, EGPD_Output);
			UEdGraphPin* OldPin = OldProjection->FindPinChecked(Output.Key, EGPD_Output);
			const TArray<UEdGraphPin*> Consumers = OldPin->LinkedTo;
			OldPin->BreakAllPinLinks();
			for (UEdGraphPin* Consumer : Consumers) Consumer->MakeLinkTo(NewPin);
		}
	}
	if (!Projection->FindPin(TEXT("SourceLocalToWorld"), EGPD_Input))
	{
		UEdGraphPin* TemplatePin = nullptr;
		for (UEdGraphNode* Node : Graph->Nodes)
			for (UEdGraphPin* Pin : Node->Pins)
				if (Pin->Direction == EGPD_Output && Pin->PinName == TEXT("User.NinjaWorldToCanvas")) TemplatePin = Pin;
		if (!TemplatePin) return false;
		UEdGraphNode* Get = DuplicateObject<UEdGraphNode>(TemplatePin->GetOwningNode(), Graph);
		Get->CreateNewGuid();
		Graph->AddNode(Get, false, false);
		for (UEdGraphPin* Pin : Get->Pins) Pin->LinkedTo.Reset();
		Get->FindPinChecked(TEXT("Source"), EGPD_Input)->MakeLinkTo(
			TemplatePin->GetOwningNode()->FindPinChecked(TEXT("Source"), EGPD_Input)->LinkedTo[0]);
		UEdGraphPin* Value = Get->FindPinChecked(TemplatePin->PinName, EGPD_Output);
		Value->PinName = TEXT("User.NinjaSourceLocalToWorld");
		Projection->Signature.Inputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetMatrix4Def(), TEXT("SourceLocalToWorld")));
		UEdGraphPin* NewPin = Projection->CreatePin(EGPD_Input, TemplatePin->PinType, TEXT("SourceLocalToWorld"));
		Projection->Pins.Remove(NewPin);
		const int32 AddIndex = Projection->Pins.IndexOfByPredicate([](const UEdGraphPin* Pin)
		{
			return Pin->Direction == EGPD_Input && Pin->PinType.PinSubCategory == TEXT("DynamicAddPin");
		});
		Projection->Pins.Insert(NewPin, AddIndex);
		NewPin->MakeLinkTo(Value);
	}
	if (!Projection->FindPin(TEXT("WorldParticle"), EGPD_Output))
	{
		Projection->Signature.Outputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("WorldParticle")));
		UEdGraphPin* NewPin = Projection->CreatePin(EGPD_Output, Particle->PinType, TEXT("WorldParticle"));
		Projection->Pins.Remove(NewPin);
		const int32 AddIndex = Projection->Pins.IndexOfByPredicate([](const UEdGraphPin* Pin)
		{
			return Pin->Direction == EGPD_Output && Pin->PinType.PinSubCategory == TEXT("DynamicAddPin");
		});
		Projection->Pins.Insert(NewPin, AddIndex);
		// Radius/depth calculations must use the same world position as the projection.
		const TArray<UEdGraphPin*> Consumers = Particle->LinkedTo;
		for (UEdGraphPin* Consumer : Consumers)
			if (Consumer->GetOwningNode() != Projection)
			{
				Particle->BreakLinkTo(Consumer);
				NewPin->MakeLinkTo(Consumer);
			}
	}
	// Keep the same particle stamping / velocity encoding. Only the projection frame changes.
	// Invalid particles are sent well outside the grid, never clamped to its centre or border.
	FindFProperty<FStrProperty>(Projection->GetClass(), TEXT("CustomHlsl"))->SetPropertyValue_InContainer(Projection, TEXT(
		"WorldParticle = mul(float4(ParticleWorld, 1.0), SourceLocalToWorld).xyz;\n"
        "if (dot(CanvasNormal,CanvasNormal) < 0.5) {\n"
        " float4 Clip = mul(float4(WorldParticle,1),WorldToCanvas);\n"
        " float2 Screen = Clip.xy / max(Clip.w, 1e-6) * float2(0.5,-0.5) + 0.5;\n"
        " WorldPosition = WorldParticle;\n"
        " UV = Enabled > 0.5 && Clip.w > 0 && Clip.z >= 0 && Clip.z <= Clip.w && all(Screen >= 0) && all(Screen < 1) ? Screen : float2(-10000,-10000);\n"
        "} else {\n"
        "float3 Ray = WorldParticle - CameraWorld;\n"
		"float Denom = dot(Ray, CanvasNormal);\n"
		"float T = dot(CanvasOrigin - CameraWorld, CanvasNormal) / (abs(Denom) > 0.00001 ? Denom : 1.0);\n"
		"WorldPosition = CameraWorld + Ray * T;\n"
		"float2 Unit = mul(float4(WorldPosition, 1.0), WorldToCanvas).xy;\n"
		"float InvWidth = length(float3(WorldToCanvas[0][0], WorldToCanvas[1][0], WorldToCanvas[2][0]));\n"
        "float InvHeight = length(float3(WorldToCanvas[0][1], WorldToCanvas[1][1], WorldToCanvas[2][1]));\n"
        "float MaxDepth = 0.5 / max(min(InvWidth, InvHeight), 0.000001);\n"
        "bool Valid = Enabled > 0.5 && abs(dot(WorldParticle - CanvasOrigin, CanvasNormal)) <= MaxDepth && abs(Denom) > 0.00001 && T > 0.0 && all(Unit >= 0.0) && all(Unit <= 1.0);\n"
		"UV = Valid ? Unit : float2(-10000.0, -10000.0); }\n"));
	Projection->MarkNodeRequiresSynchronization(TEXT("Player canvas projection"), true);
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		UNiagaraNodeCustomHlsl* Stamp = Cast<UNiagaraNodeCustomHlsl>(Node);
		if (!Stamp || Stamp->GetFunctionName() != TEXT("WriteParticleCirclesToGrid")) continue;
		FindFProperty<FStrProperty>(Stamp->GetClass(), TEXT("CustomHlsl"))->SetPropertyValue_InContainer(Stamp, TEXT(
			"#if GPU_SIMULATION\n"
			"int Width, Height; InGrid2D.GetNumCells(Width, Height);\n"
			"int Radius = max(1, int(ceil(InSearchIndexRadius)));\n"
			"int2 Center = int2(round(InIndex));\n"
			"for (int X = -Radius; X <= Radius; ++X) { for (int Y = -Radius; Y <= Radius; ++Y) {\n"
			"  int2 P = Center + int2(X,Y);\n"
			"  float D = float(X*X + Y*Y) / float(Radius*Radius);\n"
			"  if (D < 1.0 && all(P >= 0) && P.x < Width && P.y < Height) {\n"
			"    float4 C = lerp(InColor, InColor * (1.0-D), GradientScale); C.a = InDepth;\n"
			"    InGrid2D.SetVector4Value<Attribute=RGBA>(P.x,P.y,C);\n"
			"  }\n"
			"} }\n"
			"#endif\n"));
		Stamp->MarkNodeRequiresSynchronization(TEXT("Clip stamps to the player canvas"), true);
	}
	Graph->NotifyGraphChanged();
	Module->MarkPackageDirty();
	FNiagaraUserRedirectionParameterStore& Params = System->GetExposedParameters();
	for (const FNiagaraVariable& Var : {
		FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("User.NinjaCanvasOrigin")),
		FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("User.NinjaCanvasNormal")),
		FNiagaraVariable(FNiagaraTypeDefinition::GetMatrix4Def(), TEXT("User.NinjaWorldToCanvas")),
		FNiagaraVariable(FNiagaraTypeDefinition::GetMatrix4Def(), TEXT("User.NinjaSourceLocalToWorld")),
		FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.NinjaCanvasEnabled"))})
	{
		if (Params.IndexOf(Var) == INDEX_NONE) Params.AddParameter(Var);
	}
	Params.SetParameterValue(0.f, FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.NinjaCanvasEnabled")));
	// The orb component supplies the world transform. A second spawn offset would apply it twice.
	Params.SetParameterValue(FVector3f::ZeroVector, FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("User.ProjectilePosition")));
	const bool Result = RetargetSystemWriteModule(System, Path) > 0;
	// Every Ninja writer uses the stock encoded output. The RT data interface
	// decodes velocity once at the shared accumulation boundary.
	UNiagaraScript* SharedWriter = LoadObject<UNiagaraScript>(nullptr,
		TEXT("/Game/FluidNinjaLive/Core/Niagara/Modules/WriteGridToRenderTargetBasic.WriteGridToRenderTargetBasic"));
	if (!SharedWriter) return false;
	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		UNiagaraScriptSource* EmitterSource = Data ? Cast<UNiagaraScriptSource>(Data->GraphSource) : nullptr;
		if (!EmitterSource || !EmitterSource->NodeGraph) continue;
		for (UEdGraphNode* Node : EmitterSource->NodeGraph->Nodes)
		{
			UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node);
			if (!Call || Call->GetFunctionName() != TEXT("WriteGridToRenderTargetBasic")) continue;
			Call->Modify();
			Call->FunctionScript = SharedWriter;
			Call->FunctionScriptAssetObjectPath = FName(*SharedWriter->GetPathName());
			Call->PostEditChange();
			if (UEdGraphPin* Flip = Call->FindPin(TEXT("FlipRenderTargetUV"), EGPD_Input))
			{
				Flip->DefaultValue = TEXT("false");
				Call->MarkNodeRequiresSynchronization(TEXT("Canvas UVs already match the render target"), true);
			}
		}
	}
	System->RequestCompile(false);
	System->WaitForCompilationComplete();
	System->MarkPackageDirty();
	return Result;
}

namespace
{
	/** Finds the first module call node in a graph whose function name matches. */
	UNiagaraNodeFunctionCall* FindFunctionCallNode(UEdGraph& Graph, const FString& FunctionName)
	{
		for (UEdGraphNode* Node : Graph.Nodes)
		{
			if (UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node))
			{
				if (Call->GetFunctionName() == FunctionName)
				{
					return Call;
				}
			}
		}
		return nullptr;
	}

	/** Follows reroute nodes back to the first node that actually produces a value. */
	UEdGraphPin* ResolveSourcePin(UEdGraphPin* Pin, int32 Depth = 0)
	{
		if (!Pin || Depth > 12)
		{
			return Pin;
		}
		UEdGraphNode* Node = Pin->GetOwningNode();
		if (Node && Node->GetClass()->GetName().Contains(TEXT("Reroute")) && Pin->LinkedTo.Num() > 0)
		{
			return ResolveSourcePin(Pin->LinkedTo[0], Depth + 1);
		}
		return Pin;
	}

	/** Makes Target feed from Source, replacing whatever it was fed by. */
	void ReroutePinTo(UEdGraphPin* Target, UEdGraphPin* Source)
	{
		if (!Target || !Source)
		{
			return;
		}
		Target->BreakAllPinLinks();
		Target->MakeLinkTo(Source);
	}
}

UNiagaraScript* UAscendEnergyEditorLibrary::ForkWriteParticlesToGridBasic(const FString& SourceModulePath,
	const FString& DestPackagePath, const FString& DestAssetName)
{
	UNiagaraScript* SourceModule = LoadObject<UNiagaraScript>(nullptr,
		*FString::Printf(TEXT("%s.%s"), *SourceModulePath, *FPaths::GetBaseFilename(SourceModulePath)));
	if (!SourceModule)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Fork: source module %s not found."), *SourceModulePath);
		return nullptr;
	}
	const FString DestObjectPath = FString::Printf(TEXT("%s/%s.%s"), *DestPackagePath, *DestAssetName, *DestAssetName);

	// Re-forking is safe: an existing fork is loaded and rewired again rather than duplicated, so a
	// failed first attempt (a missing graph, a stale copy) can simply be rerun.
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	UNiagaraScript* Copy = LoadObject<UNiagaraScript>(nullptr, *DestObjectPath);
	if (!Copy)
	{
		FAssetRegistryModule& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
		if (AssetRegistry.Get().GetAssetByObjectPath(FSoftObjectPath(DestObjectPath)).IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Fork: %s is occupied by an asset that is not a Niagara script."),
				*DestObjectPath);
			return nullptr;
		}
		Copy = Cast<UNiagaraScript>(AssetTools.DuplicateAsset(DestAssetName, DestPackagePath, SourceModule));
	}
	if (!Copy)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Fork: duplicating %s failed."), *SourceModulePath);
		return nullptr;
	}

	UNiagaraScriptSource* Source = Cast<UNiagaraScriptSource>(Copy->GetLatestSource());
	if (!Source || !Source->NodeGraph)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Fork: the copy has no graph."));
		return nullptr;
	}
	UEdGraph& Graph = *Source->NodeGraph;

	UNiagaraNodeFunctionCall* Intersection = FindFunctionCallNode(Graph, TEXT("ViewRayToEmitterPlane_Static"));
	if (!Intersection)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Fork: ViewRayToEmitterPlane_Static not found in the copy."));
		return nullptr;
	}

	UEdGraphPin* EmitterLocationPin = nullptr;
	for (UEdGraphPin* Pin : Intersection->Pins)
	{
		if (Pin && Pin->Direction == EGPD_Input && Pin->PinName.ToString() == TEXT("EmitterLocation"))
		{
			EmitterLocationPin = Pin;
			break;
		}
	}
	if (!EmitterLocationPin)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Fork: EmitterLocation pin not found."));
		return nullptr;
	}

	// What the pin resolves to now is Engine.Owner.Position; the parameter map holds the particle
	// position under the same Local.Module namespace, so the replacement source is the sibling getter.
	UEdGraphPin* CurrentSource = EmitterLocationPin->LinkedTo.Num() > 0
		? ResolveSourcePin(EmitterLocationPin->LinkedTo[0]) : nullptr;
	if (!CurrentSource)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Fork: EmitterLocation has no source to mirror."));
		return nullptr;
	}
	UEdGraphNode* SourceNode = CurrentSource->GetOwningNode();
	// The particle's world position is not a map-get: it is the value the graph writes into
	// Local.Module.ParticleWorldPosition, produced by the If node that selects between the
	// local-space transform and the raw truncated position. Take that node's output.
	UEdGraphPin* Replacement = nullptr;
	for (UEdGraphNode* Node : Graph.Nodes)
	{
		if (!Node || !Node->GetClass()->GetName().Contains(TEXT("If")))
		{
			continue;
		}
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && Pin->Direction == EGPD_Output && Pin->LinkedTo.Num() > 0)
			{
				// Only accept the If whose output actually feeds ParticleWorldPosition.
				for (UEdGraphPin* Linked : Pin->LinkedTo)
				{
					UEdGraphNode* Consumer = Linked ? Linked->GetOwningNode() : nullptr;
					if (Consumer && Consumer->GetClass()->GetName().Contains(TEXT("ParameterMapSet"))
						&& Linked->PinName.ToString().Contains(TEXT("ParticleWorldPosition")))
					{
						Replacement = Pin;
						break;
					}
				}
			}
			if (Replacement)
			{
				break;
			}
		}
		if (Replacement)
		{
			break;
		}
	}
	if (!Replacement)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Fork: could not find the ParticleWorldPosition producer."));
		return nullptr;
	}

	Graph.Modify();
	ReroutePinTo(EmitterLocationPin, Replacement);
	// Only the pivot moves. The plane normal has to stay normalise(Owner - Camera): rebuilding it
	// from the particle instead zeroes the normal whenever the particle sits on the owner (the
	// common case), and a zero normal collapses the intersection and writes nothing at all.
	Copy->PostEditChange();
	Copy->MarkPackageDirty();

	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] Fork: wrote %s with the projection pivot on the particle."),
		*DestObjectPath);
	return Copy;
}

UNiagaraEmitter* UAscendEnergyEditorLibrary::ForkEmitterWithWriteModule(const FString& SourceEmitterPath,
	const FString& ReplacementModulePath, const FString& DestPackagePath, const FString& DestAssetName)
{
	UNiagaraEmitter* SourceEmitter = LoadObject<UNiagaraEmitter>(nullptr,
		*FString::Printf(TEXT("%s.%s"), *SourceEmitterPath, *FPaths::GetBaseFilename(SourceEmitterPath)));
	if (!SourceEmitter)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] ForkEmitter: %s not found."), *SourceEmitterPath);
		return nullptr;
	}
	UNiagaraScript* Replacement = LoadObject<UNiagaraScript>(nullptr,
		*FString::Printf(TEXT("%s.%s"), *ReplacementModulePath, *FPaths::GetBaseFilename(ReplacementModulePath)));
	if (!Replacement)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] ForkEmitter: replacement module %s not found."),
			*ReplacementModulePath);
		return nullptr;
	}

	const FString DestObjectPath = FString::Printf(TEXT("%s/%s.%s"), *DestPackagePath, *DestAssetName, *DestAssetName);
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	UNiagaraEmitter* Copy = LoadObject<UNiagaraEmitter>(nullptr, *DestObjectPath);
	if (!Copy)
	{
		Copy = Cast<UNiagaraEmitter>(AssetTools.DuplicateAsset(DestAssetName, DestPackagePath, SourceEmitter));
	}
	if (!Copy)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] ForkEmitter: duplicating %s failed."), *SourceEmitterPath);
		return nullptr;
	}

	FVersionedNiagaraEmitterData* Data = Copy->GetLatestEmitterData();
	if (!Data)
	{
		return nullptr;
	}
	UNiagaraScriptSource* Source = Cast<UNiagaraScriptSource>(Data->GraphSource);
	if (!Source || !Source->NodeGraph)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] ForkEmitter: the copy has no graph."));
		return nullptr;
	}

	// The call node is matched by name and repointed at the replacement script asset.
	int32 Repointed = 0;
	for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
	{
		UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node);
		if (!Call || !Call->GetFunctionName().Contains(TEXT("WriteParticlesToGridBasic")))
		{
			continue;
		}
		Call->Modify();
		Call->FunctionScript = Replacement;
		Call->PostEditChange();
		++Repointed;
	}
	if (Repointed == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] ForkEmitter: no WriteParticlesToGridBasic call in %s."),
			*DestObjectPath);
		return nullptr;
	}

	Copy->PostEditChange();
	Copy->MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] ForkEmitter: %s repointed %d call(s) at %s."),
		*DestObjectPath, Repointed, *Replacement->GetName());
	return Copy;
}

UNiagaraSystem* UAscendEnergyEditorLibrary::ForkSystemWithEmitter(const FString& SourceSystemPath,
	const FString& DestPackagePath, const FString& DestAssetName)
{
	UNiagaraSystem* SourceSystem = LoadObject<UNiagaraSystem>(nullptr,
		*FString::Printf(TEXT("%s.%s"), *SourceSystemPath, *FPaths::GetBaseFilename(SourceSystemPath)));
	if (!SourceSystem)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] ForkSystem: %s not found."), *SourceSystemPath);
		return nullptr;
	}
	const FString DestObjectPath = FString::Printf(TEXT("%s/%s.%s"), *DestPackagePath, *DestAssetName, *DestAssetName);
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	UNiagaraSystem* Copy = LoadObject<UNiagaraSystem>(nullptr, *DestObjectPath);
	if (!Copy)
	{
		Copy = Cast<UNiagaraSystem>(AssetTools.DuplicateAsset(DestAssetName, DestPackagePath, SourceSystem));
	}
	if (!Copy)
	{
		return nullptr;
	}
	Copy->RequestCompile(false);
	Copy->WaitForCompilationComplete();
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] ForkSystem: wrote %s."), *DestObjectPath);
	return Copy;
}

bool UAscendEnergyEditorLibrary::AddEmitterAssetToSystem(UNiagaraSystem* System, UNiagaraEmitter* Emitter)
{
	if (!System || !Emitter)
	{
		return false;
	}
	FNiagaraEditorUtilities::AddEmitterToSystem(*System, *Emitter, Emitter->GetExposedVersion().VersionGuid);
	System->RequestCompile(false);
	System->WaitForCompilationComplete();
	System->MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] AddEmitterAssetToSystem: %s now has %d emitter(s)."),
		*System->GetName(), System->GetEmitterHandles().Num());
	return true;
}

int32 UAscendEnergyEditorLibrary::RetargetSystemWriteModule(UNiagaraSystem* System,
	const FString& ReplacementModulePath)
{
	UNiagaraScript* Replacement = LoadObject<UNiagaraScript>(nullptr,
		*FString::Printf(TEXT("%s.%s"), *ReplacementModulePath, *FPaths::GetBaseFilename(ReplacementModulePath)));
	if (!System || !Replacement)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Retarget: system or module %s missing."), *ReplacementModulePath);
		return 0;
	}

	int32 Repointed = 0;
	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		UNiagaraEmitter* Emitter = Handle.GetInstance().Emitter;
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		if (!Emitter || !Data)
		{
			continue;
		}
		UNiagaraScriptSource* Source = Cast<UNiagaraScriptSource>(Data->GraphSource);
		if (!Source || !Source->NodeGraph)
		{
			continue;
		}
		UEdGraph& Graph = *Source->NodeGraph;

		// Reassigning FunctionScript alone leaves the node's stack inputs and enabled state behind,
		// which silently produces a call that writes nothing. Remove the call and add a fresh one in
		// the same position, keeping the parameter-map chain intact.
		TArray<UNiagaraNodeFunctionCall*> Existing;
		for (UEdGraphNode* Node : Graph.Nodes)
		{
			UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node);
			if (Call && Call->GetFunctionName().Contains(TEXT("WriteParticlesToGridBasic")))
			{
				Existing.Add(Call);
			}
		}
		for (UNiagaraNodeFunctionCall* Call : Existing)
		{
			// Reassigning FunctionScript keeps the node, its stack context and its parameter-map links.
			// The module's input overrides live on pins keyed by the node's GUID, and the GUID is kept
			// as well, so the inputs survive the swap. Removing and re-adding the node instead wipes
			// them and (in this project) crashes the editor, so the node is never removed here.
			Call->Modify();
			Call->FunctionScript = Replacement;
			Call->FunctionScriptAssetObjectPath = FName(*Replacement->GetPathName());
			Call->PostEditChange();
			++Repointed;
			UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] Retarget: %s/%s -> %s"),
				*Handle.GetName().ToString(), *Call->GetFunctionName(), *Replacement->GetName());
		}
	}
	if (Repointed > 0)
	{
		System->RequestCompile(false);
		System->WaitForCompilationComplete();
		System->MarkPackageDirty();
	}
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] Retarget: %s repointed %d call(s)."),
		*System->GetName(), Repointed);
	return Repointed;
}

TArray<FString> UAscendEnergyEditorLibrary::DescribeSystemWriteCalls(UNiagaraSystem* System)
{
	TArray<FString> Lines;
	if (!System)
	{
		Lines.Add(TEXT("<null system>"));
		return Lines;
	}
	for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		const UNiagaraScriptSource* Source = Data ? Cast<UNiagaraScriptSource>(Data->GraphSource) : nullptr;
		if (!Source || !Source->NodeGraph)
		{
			continue;
		}
		for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
		{
			UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node);
			if (!Call || !Call->GetFunctionName().Contains(TEXT("WriteParticlesToGridBasic")))
			{
				continue;
			}
			Lines.Add(FString::Printf(TEXT("emitter=%s call=%s script=%s enabled=%s"),
				*Handle.GetName().ToString(), *Call->GetFunctionName(),
				Call->FunctionScript ? *Call->FunctionScript->GetPathName() : TEXT("<NULL>"),
				Call->IsNodeEnabled() ? TEXT("yes") : TEXT("no")));
			for (const UEdGraphPin* Pin : Call->Pins)
			{
				if (!Pin || Pin->Direction != EGPD_Input || Pin->PinType.PinCategory != TEXT("struct"))
				{
					continue;
				}
				FString Bound = Pin->DefaultValue;
				if (Pin->LinkedTo.Num() > 0 && Pin->LinkedTo[0] && Pin->LinkedTo[0]->GetOwningNode())
				{
					Bound = FString::Printf(TEXT("linked to %s.%s"),
						*Pin->LinkedTo[0]->GetOwningNode()->GetClass()->GetName(),
						*Pin->LinkedTo[0]->PinName.ToString());
				}
				else if (Bound.IsEmpty())
				{
					Bound = Pin->bDefaultValueIsIgnored ? TEXT("<ignored>") : TEXT("<empty>");
				}
				Lines.Add(FString::Printf(TEXT("    in %s = %s"), *Pin->PinName.ToString(), *Bound));
			}
		}
	}
	if (Lines.Num() == 0)
	{
		Lines.Add(TEXT("no WriteParticlesToGridBasic call found"));
	}
	return Lines;
}

int32 UAscendEnergyEditorLibrary::DriveModuleInputFromUserParameter(UNiagaraSystem* System,
	const FString& FunctionNameContains, const FString& InputPinName, const FString& UserParameterName)
{
	if (!System || FunctionNameContains.IsEmpty() || InputPinName.IsEmpty())
	{
		return 0;
	}
	const FName ParameterFName(*UserParameterName);
	int32 Rewired = 0;
	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		const UNiagaraScriptSource* Source = Data ? Cast<UNiagaraScriptSource>(Data->GraphSource) : nullptr;
		if (!Source || !Source->NodeGraph)
		{
			continue;
		}
		for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
		{
			UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node);
			if (!Call || !Call->GetFunctionName().Contains(FunctionNameContains))
			{
				continue;
			}
			UEdGraphPin* Target = Call->FindPin(FName(*InputPinName));
			if (!Target || Target->Direction != EGPD_Input)
			{
				// Pin display names carry spaces ("Position Offset") while the graph stores the
				// sanitised name ("PositionOffset"), so fall back to a name-normalised lookup and
				// report what is actually on the node.
				const FString Wanted = InputPinName.Replace(TEXT(" "), TEXT(""));
				FString Available;
				for (UEdGraphPin* Pin : Call->Pins)
				{
					if (!Pin || Pin->Direction != EGPD_Input)
					{
						continue;
					}
					const FString Name = Pin->PinName.ToString();
					if (!Available.Contains(Name))
					{
						Available += Name + TEXT("|");
					}
					if (Name.Equals(InputPinName, ESearchCase::IgnoreCase)
						|| Name.Equals(Wanted, ESearchCase::IgnoreCase)
						|| Name.Replace(TEXT(" "), TEXT("")).Equals(Wanted, ESearchCase::IgnoreCase))
					{
						Target = Pin;
					}
				}
				if (!Target)
				{
					UE_LOG(LogTemp, Warning, TEXT("[AscendEnergy] Drive: %s has no '%s' pin. inputs=[%s]"),
						*Call->GetFunctionName(), *InputPinName, *Available);
					continue;
				}
				UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] Drive: matched '%s' to pin '%s'"),
					*InputPinName, *Target->PinName.ToString());
			}
			// Linking an input to a user parameter is what the stack does when a user picks "link to
			// parameter" in the editor. The lookup needs the *aliased* input handle (the module input
			// is namespaced by the call node), and the override pin is what a parameter link attaches
			// to; passing the bare display name finds nothing.
			const FNiagaraParameterHandle InputHandle =
				FNiagaraParameterHandle::CreateModuleParameterHandle(FName(*InputPinName));
			const FNiagaraParameterHandle AliasedHandle =
				FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(InputHandle, Call);
			const FNiagaraTypeDefinition InputType = FNiagaraTypeDefinition::GetVec3Def();
			FNiagaraVariable Parameter(InputType, FName(*UserParameterName));
			UEdGraphPin& OverridePin = FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(
				*Call, AliasedHandle, InputType, FGuid(), FGuid());
			FNiagaraStackGraphUtilities::SetLinkedParameterValueForFunctionInput(OverridePin, Parameter,
				TSet<FNiagaraVariableBase>(), ENiagaraDefaultMode::Value);
			Call->PostEditChange();
			++Rewired;
			UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] Drive: %s.%s <- %s"),
				*Call->GetFunctionName(), *InputPinName, *UserParameterName);
		}
	}
	if (Rewired > 0)
	{
		System->RequestCompile(false);
		System->WaitForCompilationComplete();
		System->MarkPackageDirty();
	}
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] Drive: %s rewired %d pin(s)."),
		*System->GetName(), Rewired);
	return Rewired;
}

bool UAscendEnergyEditorLibrary::EnsureVectorUserParameter(UNiagaraSystem* System,
	const FString& ParameterName, FVector DefaultValue){
	if (!System || ParameterName.IsEmpty())
	{
		return false;
	}
	if (!ParameterName.StartsWith(TEXT("User.")))
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] EnsureVectorUserParameter: %s must start with User."),
			*ParameterName);
		return false;
	}
	FNiagaraUserRedirectionParameterStore& Exposed = System->GetExposedParameters();
	const FNiagaraVariable Variable(FNiagaraTypeDefinition::GetVec3Def(), FName(*ParameterName));
	if (HasNiagaraUserParameter(System, ParameterName))
	{
		return true;
	}
	System->Modify();
	Exposed.AddParameter(Variable);
	Exposed.SetParameterValue(FVector3f(DefaultValue), Variable);
	System->PostEditChange();
	System->MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] EnsureVectorUserParameter: added %s to %s."),
		*ParameterName, *System->GetName());
	return true;
}

int32 UAscendEnergyEditorLibrary::SetModuleInputOnSystem(UNiagaraSystem* System,
	const FString& FunctionNameContains, const FString& InputName, const FString& ValueText)
{
	if (!System || FunctionNameContains.IsEmpty() || InputName.IsEmpty())
	{
		return 0;
	}
	int32 Written = 0;
	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		UNiagaraEmitter* Emitter = Handle.GetInstance().Emitter;
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		const UNiagaraScriptSource* Source = Data ? Cast<UNiagaraScriptSource>(Data->GraphSource) : nullptr;
		if (!Emitter || !Source || !Source->NodeGraph)
		{
			continue;
		}
		for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
		{
			UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node);
			if (!Call || !Call->GetFunctionName().Contains(FunctionNameContains))
			{
				continue;
			}
			// The input lives as a rapid-iteration parameter keyed by the aliased handle, which is the
			// same mechanism the engine's own emitter factory uses to seed module defaults.
			const FNiagaraParameterHandle InputHandle =
				FNiagaraParameterHandle::CreateModuleParameterHandle(FName(*InputName));
			const FNiagaraParameterHandle AliasedHandle =
				FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(InputHandle, Call);
			const FString UniqueName = Emitter->GetUniqueEmitterName();
			// Both scripts are written: which one owns the module depends on the stage it sits in.
			for (UNiagaraScript* Script : { Data->SpawnScriptProps.Script.Get(),
											Data->UpdateScriptProps.Script.Get(),
											Data->EmitterUpdateScriptProps.Script.Get() })
			{
				if (!Script)
				{
					continue;
				}
				FNiagaraVariable Parameter = FNiagaraUtilities::ConvertVariableToRapidIterationConstantName(
					FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), AliasedHandle.GetParameterHandleString()),
					*UniqueName, Script->GetUsage());
				FVector3f Value;
				if (!Value.InitFromString(ValueText))
				{
					Value = FVector3f::ZeroVector;
				}
				Parameter.SetValue(Value);
				if (Script->RapidIterationParameters.SetParameterData(Parameter.GetData(), Parameter, true))
				{
					++Written;
				}
			}
			UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] SetModuleInputOnSystem: %s.%s = %s (%s)"),
				*Call->GetFunctionName(), *InputName, *ValueText, *Handle.GetName().ToString());
		}
	}
	if (Written > 0)
	{
		System->RequestCompile(false);
		System->WaitForCompilationComplete();
		System->MarkPackageDirty();
	}
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] SetModuleInputOnSystem: %d write(s)."), Written);
	return Written;
}

bool UAscendEnergyEditorLibrary::EnsureUserParameterGetter(UObject* ScriptOrEmitterOrSystem,
	const FString& UserParameterName, const FString& InputTypeName)
{
	TArray<TPair<FString, const UEdGraph*>> Graphs;
	CollectGraphs(ScriptOrEmitterOrSystem, Graphs);
	if (Graphs.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] EnsureGetter: no graph reachable."));
		return false;
	}
	FNiagaraTypeDefinition InputType = FNiagaraTypeDefinition::GetVec3Def();
	if (InputTypeName.Equals(TEXT("float"), ESearchCase::IgnoreCase))
	{
		InputType = FNiagaraTypeDefinition::GetFloatDef();
	}

	for (const TPair<FString, const UEdGraph*>& Entry : Graphs)
	{
		UEdGraph* Graph = const_cast<UEdGraph*>(Entry.Value);
		if (!Graph)
		{
			continue;
		}
		// Reuse an existing getter when the graph already reads the parameter.
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			for (UEdGraphPin* Pin : Node ? Node->Pins : TArray<UEdGraphPin*>())
			{
				if (Pin && Pin->Direction == EGPD_Output
					&& Pin->PinName.ToString().Contains(UserParameterName))
				{
					UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] EnsureGetter: %s already read by %s."),
						*UserParameterName, *Node->GetClass()->GetName());
					return true;
				}
			}
		}
		// Creating a getter by asking for an override pin of a made-up input name crashed the editor,
		// so this only reports whether the graph already reads the parameter. Anything else has to be
		// authored in the Niagara editor.
		(void)InputType;
		UE_LOG(LogTemp, Display,
			TEXT("[AscendEnergy] EnsureGetter: %s is not read by [%s]; author the getter in the editor."),
			*UserParameterName, *Entry.Key);
	}
	return false;
}

int32 UAscendEnergyEditorLibrary::DriveWriteWorldPositionFromUserParameter(
	UObject* ScriptOrEmitterOrSystem, const FString& UserParameterName)
{
	TArray<TPair<FString, const UEdGraph*>> Graphs;
	CollectGraphs(ScriptOrEmitterOrSystem, Graphs);
	int32 Rewired = 0;
	for (const TPair<FString, const UEdGraph*>& Entry : Graphs)
	{
		UEdGraph* Graph = const_cast<UEdGraph*>(Entry.Value);
		if (!Graph)
		{
			continue;
		}
		// Find the parameter-map set that writes Local.Module.ParticleWorldPosition, then the pin it
		// takes its value from.
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UEdGraphPin* ValuePin = nullptr;
			bool bWritesParticleWorldPosition = false;
			for (UEdGraphPin* Pin : Node ? Node->Pins : TArray<UEdGraphPin*>())
			{
				if (!Pin || Pin->Direction != EGPD_Input)
				{
					continue;
				}
				if (Pin->PinName.ToString().Contains(TEXT("ParticleWorldPosition")))
				{
					bWritesParticleWorldPosition = true;
					ValuePin = Pin;
				}
			}
			if (!bWritesParticleWorldPosition || !ValuePin)
			{
				continue;
			}
			// The value feeding it is the If node; take the getter for the user parameter instead.
			UEdGraphPin* UserSource = nullptr;
			for (UEdGraphNode* Other : Graph->Nodes)
			{
				for (UEdGraphPin* Pin : Other ? Other->Pins : TArray<UEdGraphPin*>())
				{
					if (Pin && Pin->Direction == EGPD_Output
						&& Pin->PinName.ToString().Contains(UserParameterName))
					{
						UserSource = Pin;
						break;
					}
				}
				if (UserSource)
				{
					break;
				}
			}
			if (!UserSource)
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[AscendEnergy] DriveWrite: no getter for %s; call EnsureUserParameterGetter first."),
					*UserParameterName);
				continue;
			}
			Node->Modify();
			ValuePin->BreakAllPinLinks();
			ValuePin->MakeLinkTo(UserSource);
			Node->PostEditChange();
			++Rewired;
			UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] DriveWrite: %s <- %s"),
				*ValuePin->PinName.ToString(), *UserParameterName);
		}
	}
	if (Rewired > 0)
	{
		// A module script has no compile entry point of its own; the owning system recompiles when its
		// emitter nodes are rebuilt, which MarkPackageDirty plus a system request covers.
		if (UNiagaraScript* Script = Cast<UNiagaraScript>(ScriptOrEmitterOrSystem))
		{
			Script->MarkPackageDirty();
		}
		else if (UNiagaraEmitter* Emitter = Cast<UNiagaraEmitter>(ScriptOrEmitterOrSystem))
		{
			Emitter->MarkPackageDirty();
		}
		else if (UNiagaraSystem* OwningSystem = Cast<UNiagaraSystem>(ScriptOrEmitterOrSystem))
		{
			OwningSystem->RequestCompile(false);
			OwningSystem->WaitForCompilationComplete();
			OwningSystem->MarkPackageDirty();
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] DriveWrite: rewired %d assignment(s)."), Rewired);
	return Rewired;
}

bool UAscendEnergyEditorLibrary::LinkModuleInputToParameter(UObject* ScriptOrEmitterOrSystem,
	const FString& FunctionNameContains, const FString& InputPinName, const FString& InputTypeName,
	const FString& ParameterName)
{
	TArray<TPair<FString, const UEdGraph*>> Graphs;
	CollectGraphs(ScriptOrEmitterOrSystem, Graphs);
	FNiagaraTypeDefinition InputType = FNiagaraTypeDefinition::GetVec3Def();
	if (InputTypeName.Equals(TEXT("float"), ESearchCase::IgnoreCase))
	{
		InputType = FNiagaraTypeDefinition::GetFloatDef();
	}

	for (const TPair<FString, const UEdGraph*>& Entry : Graphs)
	{
		UEdGraph* Graph = const_cast<UEdGraph*>(Entry.Value);
		if (!Graph)
		{
			continue;
		}
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UNiagaraNodeFunctionCall* Call = Cast<UNiagaraNodeFunctionCall>(Node);
			if (!Call || !Call->GetFunctionName().Contains(FunctionNameContains))
			{
				continue;
			}
			// The override-pin API is only valid for a stack node inside an *emitter* graph. Applying
			// it to a module/function script's internal graph crashes the editor, so those are skipped.
			const UNiagaraNodeOutput* OwningOutput = nullptr;
			for (UEdGraphNode* Candidate : Graph->Nodes)
			{
				if (const UNiagaraNodeOutput* Output = Cast<UNiagaraNodeOutput>(Candidate))
				{
					OwningOutput = Output;
					break;
				}
			}
			if (OwningOutput
				&& (OwningOutput->GetUsage() == ENiagaraScriptUsage::Module
					|| OwningOutput->GetUsage() == ENiagaraScriptUsage::Function
					|| OwningOutput->GetUsage() == ENiagaraScriptUsage::DynamicInput))
			{
				UE_LOG(LogTemp, Display,
					TEXT("[AscendEnergy] LinkModuleInput: skipping %s in a %s graph (stack inputs only exist in emitter graphs)."),
					*Call->GetFunctionName(), *Entry.Key);
				continue;
			}
			// Aliased handle: the module input is namespaced by the call node. This is the same lookup
			// the editor's own "link to parameter" action performs, and it creates no nodes of its own.
			const FNiagaraParameterHandle InputHandle =
				FNiagaraParameterHandle::CreateModuleParameterHandle(FName(*InputPinName));
			const FNiagaraParameterHandle AliasedHandle =
				FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(InputHandle, Call);
			FNiagaraVariable Parameter(InputType, FName(*ParameterName));
			UEdGraphPin& OverridePin = FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(
				*Call, AliasedHandle, InputType, FGuid(), FGuid());
			FNiagaraStackGraphUtilities::SetLinkedParameterValueForFunctionInput(OverridePin, Parameter,
				TSet<FNiagaraVariableBase>(), ENiagaraDefaultMode::Value);
			Call->PostEditChange();
			UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] LinkModuleInput: %s.%s <- %s (%s)"),
				*Call->GetFunctionName(), *InputPinName, *ParameterName, *Entry.Key);
			return true;
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("[AscendEnergy] LinkModuleInput: no '%s' call found."),
		*FunctionNameContains);
	return false;
}

TArray<FString> UAscendEnergyEditorLibrary::ListParameterGetters(UObject* ScriptOrEmitterOrSystem)
{
	TArray<FString> Lines;
	TArray<TPair<FString, const UEdGraph*>> Graphs;
	CollectGraphs(ScriptOrEmitterOrSystem, Graphs);
	for (const TPair<FString, const UEdGraph*>& Entry : Graphs)
	{
		const UEdGraph* Graph = Entry.Value;
		if (!Graph)
		{
			continue;
		}
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node || !Node->GetClass()->GetName().Contains(TEXT("ParameterMapGet")))
			{
				continue;
			}
			for (const UEdGraphPin* Pin : Node->Pins)
			{
				if (Pin && Pin->Direction == EGPD_Output && !Pin->PinName.IsNone())
				{
					Lines.Add(FString::Printf(TEXT("%s :: %s"), *Entry.Key, *Pin->PinName.ToString()));
				}
			}
		}
	}
	if (Lines.Num() == 0)
	{
		Lines.Add(TEXT("no parameter-map getters found"));
	}
	return Lines;
}

bool UAscendEnergyEditorLibrary::RepointWritePositionToGetter(UObject* ScriptOrEmitterOrSystem,
	const FString& GetterPinNameContains)
{
	TArray<TPair<FString, const UEdGraph*>> Graphs;
	CollectGraphs(ScriptOrEmitterOrSystem, Graphs);
	for (const TPair<FString, const UEdGraph*>& Entry : Graphs)
	{
		UEdGraph* Graph = const_cast<UEdGraph*>(Entry.Value);
		if (!Graph)
		{
			continue;
		}
		// Locate the getter that reads the requested parameter.
		UEdGraphPin* Source = nullptr;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			for (UEdGraphPin* Pin : Node ? Node->Pins : TArray<UEdGraphPin*>())
			{
				if (Pin && Pin->Direction == EGPD_Output
					&& Pin->PinName.ToString().Contains(GetterPinNameContains)
					&& Node->GetClass()->GetName().Contains(TEXT("ParameterMapGet")))
				{
					Source = Pin;
					break;
				}
			}
			if (Source)
			{
				break;
			}
		}
		if (!Source)
		{
			continue;
		}
		// Rewire the assignment that feeds Local.Module.ParticleWorldPosition. No nodes are created:
		// this is the same pure pin rewire the projection-pivot fork uses.
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UEdGraphPin* ValuePin = nullptr;
			for (UEdGraphPin* Pin : Node ? Node->Pins : TArray<UEdGraphPin*>())
			{
				if (Pin && Pin->Direction == EGPD_Input
					&& Pin->PinName.ToString().Contains(TEXT("ParticleWorldPosition")))
				{
					ValuePin = Pin;
				}
			}
			if (!ValuePin)
			{
				continue;
			}
			Node->Modify();
			ValuePin->BreakAllPinLinks();
			ValuePin->MakeLinkTo(Source);
			Node->PostEditChange();
			UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] RepointWrite: %s <- %s (%s)"),
				*ValuePin->PinName.ToString(), *Source->PinName.ToString(), *Entry.Key);
			if (UNiagaraScript* Script = Cast<UNiagaraScript>(ScriptOrEmitterOrSystem))
			{
				Script->MarkPackageDirty();
			}
			return true;
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("[AscendEnergy] RepointWrite: getter '%s' or target not found."),
		*GetterPinNameContains);
	return false;
}

bool UAscendEnergyEditorLibrary::CloneParameterGetter(UObject* ScriptOrEmitterOrSystem,
	const FString& SourcePinNameContains, const FString& NewVariableName)
{
	TArray<TPair<FString, const UEdGraph*>> Graphs;
	CollectGraphs(ScriptOrEmitterOrSystem, Graphs);
	for (const TPair<FString, const UEdGraph*>& Entry : Graphs)
	{
		UEdGraph* Graph = const_cast<UEdGraph*>(Entry.Value);
		if (!Graph)
		{
			continue;
		}
		// Find a parameter-map getter whose output pin already names the source variable.
		UEdGraphNode* Template = nullptr;
		UEdGraphPin* TemplateOutput = nullptr;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			for (UEdGraphPin* Pin : Node ? Node->Pins : TArray<UEdGraphPin*>())
			{
				if (Pin && Pin->Direction == EGPD_Output
					&& Pin->PinName.ToString().Contains(SourcePinNameContains))
				{
					Template = Node;
					TemplateOutput = Pin;
					break;
				}
			}
			if (Template)
			{
				break;
			}
		}
		if (!Template || !TemplateOutput)
		{
			UE_LOG(LogTemp, Warning, TEXT("[AscendEnergy] CloneGetter: no getter reading '%s' in [%s]."),
				*SourcePinNameContains, *Entry.Key);
			continue;
		}

		// A parameter-map getter's output pin is named after the variable it reads, and the pin's type
		// carries the value type; the clone only needs a new name.
		const FNiagaraTypeDefinition Type = FNiagaraTypeDefinition::GetVec3Def();

		Graph->Modify();
		UEdGraphNode* Clone = DuplicateObject<UEdGraphNode>(Template, Graph);
		if (!Clone)
		{
			UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] CloneGetter: duplicating %s failed."),
				*Template->GetClass()->GetName());
			return false;
		}
		Clone->NodePosX = Template->NodePosX;
		Clone->NodePosY = Template->NodePosY + 160;
		Clone->CreateNewGuid();
		Graph->AddNode(Clone, false, false);
		Clone->AllocateDefaultPins();

		// Point the clone's output at the new variable name and drop the copied links.
		UEdGraphPin* CloneOutput = nullptr;
		for (UEdGraphPin* Pin : Clone->Pins)
		{
			if (Pin && Pin->Direction == EGPD_Output
				&& Pin->PinName.ToString().Contains(SourcePinNameContains))
			{
				CloneOutput = Pin;
				break;
			}
		}
		if (!CloneOutput)
		{
			UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] CloneGetter: clone has no matching output pin."));
			return false;
		}
		CloneOutput->BreakAllPinLinks();
		CloneOutput->PinName = FName(*NewVariableName);
		Clone->PostEditChange();
		UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] CloneGetter: cloned %s as '%s'."),
			*Template->GetClass()->GetName(), *NewVariableName);
		return true;
	}
	return false;
}

bool UAscendEnergyEditorLibrary::AddUpdateModuleDrivenByUserParameter(UNiagaraSystem* System,
	const FString& EmitterNameContains, const FString& ModulePath, const FString& InputName,
	const FString& InputTypeName, const FString& UserParameterName)
{
	if (!System || ModulePath.IsEmpty() || InputName.IsEmpty())
	{
		return false;
	}
	UNiagaraScript* Module = LoadObject<UNiagaraScript>(nullptr,
		*FString::Printf(TEXT("%s.%s"), *ModulePath, *FPaths::GetBaseFilename(ModulePath)));
	if (!Module)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] AddUpdateModule: module %s not found."), *ModulePath);
		return false;
	}
	FNiagaraTypeDefinition InputType = FNiagaraTypeDefinition::GetVec3Def();
	if (InputTypeName.Equals(TEXT("float"), ESearchCase::IgnoreCase))
	{
		InputType = FNiagaraTypeDefinition::GetFloatDef();
	}
	else if (InputTypeName.Equals(TEXT("color"), ESearchCase::IgnoreCase))
	{
		InputType = FNiagaraTypeDefinition::GetColorDef();
	}

	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		if (!Handle.GetName().ToString().Contains(EmitterNameContains))
		{
			continue;
		}
		FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
		const UNiagaraScriptSource* Source = Data ? Cast<UNiagaraScriptSource>(Data->GraphSource) : nullptr;
		if (!Data || !Source || !Source->NodeGraph)
		{
			continue;
		}
		// The Particle Update stage is where a per-frame position adjustment has to live: the write
		// simulation stages run after it in the same frame.
		UNiagaraNodeOutput* UpdateOutput = nullptr;
		for (UEdGraphNode* Node : Source->NodeGraph->Nodes)
		{
			if (UNiagaraNodeOutput* Candidate = Cast<UNiagaraNodeOutput>(Node))
			{
				if (Candidate->GetUsage() == ENiagaraScriptUsage::ParticleUpdateScript)
				{
					UpdateOutput = Candidate;
					break;
				}
			}
		}
		if (!UpdateOutput)
		{
			UE_LOG(LogTemp, Warning, TEXT("[AscendEnergy] AddUpdateModule: %s has no particle update stage."),
				*Handle.GetName().ToString());
			continue;
		}

		UNiagaraNodeFunctionCall* Added = FNiagaraStackGraphUtilities::AddScriptModuleToStack(
			Module, *UpdateOutput, INDEX_NONE, FString(), FGuid());
		if (!Added)
		{
			UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] AddUpdateModule: adding %s to %s failed."),
				*Module->GetName(), *Handle.GetName().ToString());
			continue;
		}
		UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] AddUpdateModule: %s + %s -> %s"),
			*Handle.GetName().ToString(), *Module->GetName(), *Added->GetFunctionName());

		// Link the module input to the user parameter through the aliased handle, which is what the
		// stack itself does when a user picks "link to parameter".
		const FNiagaraParameterHandle InputHandle =
			FNiagaraParameterHandle::CreateModuleParameterHandle(FName(*InputName));
		const FNiagaraParameterHandle AliasedHandle =
			FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(InputHandle, Added);
		FNiagaraVariable Parameter(InputType, FName(*UserParameterName));
		UEdGraphPin& OverridePin = FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(
			*Added, AliasedHandle, InputType, FGuid(), FGuid());
		FNiagaraStackGraphUtilities::SetLinkedParameterValueForFunctionInput(OverridePin, Parameter,
			TSet<FNiagaraVariableBase>(), ENiagaraDefaultMode::Value);
		Added->PostEditChange();

		System->RequestCompile(false);
		System->WaitForCompilationComplete();
		System->MarkPackageDirty();
		UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] AddUpdateModule: linked %s.%s <- %s"),
			*Added->GetFunctionName(), *InputName, *UserParameterName);
		return true;
	}
	UE_LOG(LogTemp, Warning, TEXT("[AscendEnergy] AddUpdateModule: no emitter matched '%s'."),
		*EmitterNameContains);
	return false;
}

namespace
{
	/** One emitter layer of the orb: how it spawns and how its sprites are configured. */
	struct FOrbEmitterSpec
	{		FName Name;
		/** Particles per second, or the burst count when bBurst is set. */
		float Rate = 30.f;
		bool bBurst = false;
		float LifetimeMin = 0.5f;
		float LifetimeMax = 0.9f;
		/** Sprite size range in cm; the profile's OrbRadius scales these at runtime. */
		float SizeMin = 12.f;
		float SizeMax = 20.f;
		float RotationAngleMin = 0.f;
		float RotationAngleMax = 360.f;
		/** Particles are seeded inside a sphere of this radius (cm) so the ball keeps its volume. */
		float SpawnRadius = 0.f;
		/** Constant speed pushing outward from the spawn point (cm/s). */
		float Speed = 0.f;
		float Drag = 0.f;
	};

	UNiagaraScript* LoadModuleScript(const TCHAR* AssetPath)
	{
		UNiagaraScript* Script = Cast<UNiagaraScript>(FSoftObjectPath(AssetPath).TryLoad());
		if (!Script)
		{
			UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Orb builder is missing module %s"), AssetPath);
		}
		return Script;
	}

	UNiagaraNodeFunctionCall* AddModule(UNiagaraNodeOutput& OutputNode, const TCHAR* AssetPath)
	{
		UNiagaraScript* Script = LoadModuleScript(AssetPath);
		return Script ? FNiagaraStackGraphUtilities::AddScriptModuleToStack(Script, OutputNode) : nullptr;
	}

	/**
	 * Finds the output node a script compiles into.
	 *
	 * The emitter factory uses an editor-internal helper for this, which is not exported; walking the
	 * graph for the usage id is the same lookup and works on a copy of an existing emitter.
	 */
	UNiagaraNodeOutput* FindOutputNode(UEdGraph& Graph, ENiagaraScriptUsage Usage, const FGuid& UsageId)
	{
		for (UEdGraphNode* Node : Graph.Nodes)
		{
			if (UNiagaraNodeOutput* Output = Cast<UNiagaraNodeOutput>(Node))
			{
				if (Output->GetUsage() == Usage && Output->GetUsageId() == UsageId)
				{
					return Output;
				}
			}
		}
		return nullptr;
	}

	/**
	 * Writes one module input.
	 *
	 * A module input value lives in the script's rapid iteration store, keyed by the aliased input
	 * handle turned into a `Constants.<Emitter>.<AliasedName>` constant.
	 */
	template <typename ValueType>
	void SetModuleInput(const FString& UniqueEmitterName, UNiagaraScript& Script, UNiagaraNodeFunctionCall& FunctionCall,
		const TCHAR* InputName, FNiagaraTypeDefinition InputType, ValueType Value)
	{
		static_assert(!TIsUECoreVariant<ValueType, double>::Value, "Niagara rapid iteration parameters are float precision.");
		const FNiagaraParameterHandle InputHandle = FNiagaraParameterHandle::CreateModuleParameterHandle(FName(InputName));
		const FNiagaraParameterHandle AliasedHandle =
			FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(InputHandle, &FunctionCall);
		FNiagaraVariable Parameter = FNiagaraUtilities::ConvertVariableToRapidIterationConstantName(
			FNiagaraVariable(InputType, AliasedHandle.GetParameterHandleString()), *UniqueEmitterName, Script.GetUsage());
		Parameter.SetValue(Value);
		Script.RapidIterationParameters.SetParameterData(Parameter.GetData(), Parameter, /*bAddParameterIfMissing*/ true);
	}

	/**
	 * Creates one emitter owned by the system's package.
	 *
	 * The engine's own emitter factory builds an emitter graph by hand; copying the engine's `Minimal`
	 * emitter template is used instead so the spawn and update scripts arrive built, and only the
	 * renderer plus the modules the orb actually needs are appended on top of it.
	 */
	UNiagaraEmitter* CreateOrbEmitter(UObject* Outer, const FOrbEmitterSpec& Spec)
	{
		UNiagaraEmitter* Template = LoadObject<UNiagaraEmitter>(nullptr,
			TEXT("/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal"));
		if (!Template)
		{
			UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] The engine's Minimal emitter template is missing."));
			return nullptr;
		}
		UNiagaraEmitter* Emitter = Cast<UNiagaraEmitter>(
			StaticDuplicateObject(Template, Outer, Spec.Name, RF_Transactional));
		if (!Emitter)
		{
			return nullptr;
		}
		Emitter->SetUniqueEmitterName(Spec.Name.ToString());
		FVersionedNiagaraEmitterData* Data = Emitter->GetLatestEmitterData();
		if (!Data)
		{
			return nullptr;
		}
		Data->SimTarget = ENiagaraSimTarget::CPUSim;
		Data->bDeterminism = false;
		Emitter->TemplateAssetDescription = FText();
		Emitter->Category = FText();

		UNiagaraScriptSource* Source = Cast<UNiagaraScriptSource>(Data->GraphSource);
		if (!Source || !Source->NodeGraph)
		{
			UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Emitter %s has no graph source to edit."), *Spec.Name.ToString());
			return nullptr;
		}
		UNiagaraGraph& Graph = *Source->NodeGraph;
		UNiagaraNodeOutput* EmitterUpdateOutput = FindOutputNode(
			Graph, ENiagaraScriptUsage::EmitterUpdateScript, Data->EmitterUpdateScriptProps.Script->GetUsageId());
		UNiagaraNodeOutput* ParticleSpawnOutput = FindOutputNode(
			Graph, ENiagaraScriptUsage::ParticleSpawnScript, Data->SpawnScriptProps.Script->GetUsageId());
		UNiagaraNodeOutput* ParticleUpdateOutput = FindOutputNode(
			Graph, ENiagaraScriptUsage::ParticleUpdateScript, Data->UpdateScriptProps.Script->GetUsageId());
		if (!EmitterUpdateOutput || !ParticleSpawnOutput || !ParticleUpdateOutput)
		{
			UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Emitter %s is missing a script output node."), *Spec.Name.ToString());
			return nullptr;
		}

		// Sprites are drawn back to front so the additive layers stack predictably.
		UNiagaraSpriteRendererProperties* Renderer = NewObject<UNiagaraSpriteRendererProperties>(
			Emitter, TEXT("SpriteRenderer"), RF_Transactional);
		Renderer->Alignment = ENiagaraSpriteAlignment::Unaligned;
		Renderer->FacingMode = ENiagaraSpriteFacingMode::FaceCameraPlane;
		Renderer->SortMode = ENiagaraSortMode::ViewDistance;
		Emitter->AddRenderer(Renderer, Data->Version.VersionGuid);

		const FString EmitterName = Emitter->GetUniqueEmitterName();

		// --- emitter update: stream or burst ---------------------------------------------------
		if (Spec.bBurst)
		{
			if (UNiagaraNodeFunctionCall* Burst = AddModule(*EmitterUpdateOutput,
				TEXT("/Niagara/Modules/Emitter/SpawnBurst_Instantaneous.SpawnBurst_Instantaneous")))
			{
				SetModuleInput(EmitterName, *Data->EmitterUpdateScriptProps.Script, *Burst, TEXT("Spawn Count"),
					FNiagaraTypeDefinition::GetIntDef(), FMath::Max(FMath::RoundToInt(Spec.Rate), 1));
			}
		}
		else if (UNiagaraNodeFunctionCall* SpawnRate = AddModule(*EmitterUpdateOutput,
			TEXT("/Niagara/Modules/Emitter/SpawnRate.SpawnRate")))
		{
			SetModuleInput(EmitterName, *Data->EmitterUpdateScriptProps.Script, *SpawnRate, TEXT("SpawnRate"),
				FNiagaraTypeDefinition::GetFloatDef(), Spec.Rate);
		}

		// --- particle spawn: lifetime, size, rotation, colour, spawn shape, velocity ------------
		if (UNiagaraNodeFunctionCall* Initialize = AddModule(*ParticleSpawnOutput,
			TEXT("/Niagara/Modules/Spawn/Initialization/V2/InitializeParticle.InitializeParticle")))
		{
			UNiagaraScript& Script = *Data->SpawnScriptProps.Script;
			SetModuleInput(EmitterName, Script, *Initialize, TEXT("Lifetime Min"),
				FNiagaraTypeDefinition::GetFloatDef(), Spec.LifetimeMin);
			SetModuleInput(EmitterName, Script, *Initialize, TEXT("Lifetime Max"),
				FNiagaraTypeDefinition::GetFloatDef(), Spec.LifetimeMax);
			SetModuleInput(EmitterName, Script, *Initialize, TEXT("Uniform Sprite Size Min"),
				FNiagaraTypeDefinition::GetFloatDef(), Spec.SizeMin);
			SetModuleInput(EmitterName, Script, *Initialize, TEXT("Uniform Sprite Size Max"),
				FNiagaraTypeDefinition::GetFloatDef(), Spec.SizeMax);
			SetModuleInput(EmitterName, Script, *Initialize, TEXT("Sprite Rotation Angle Min"),
				FNiagaraTypeDefinition::GetFloatDef(), Spec.RotationAngleMin);
			SetModuleInput(EmitterName, Script, *Initialize, TEXT("Sprite Rotation Angle Max"),
				FNiagaraTypeDefinition::GetFloatDef(), Spec.RotationAngleMax);
			// White: one dynamic material instance tints every particle, so the profile colour is not
			// duplicated per particle here.
			SetModuleInput(EmitterName, Script, *Initialize, TEXT("Color"),
				FNiagaraTypeDefinition::GetColorDef(), FLinearColor::White);
		}
		if (Spec.SpawnRadius > 0.f)
		{
			if (UNiagaraNodeFunctionCall* Sphere = AddModule(*ParticleSpawnOutput,
				TEXT("/Niagara/Modules/Spawn/Location/SphereLocation.SphereLocation")))
			{
				SetModuleInput(EmitterName, *Data->SpawnScriptProps.Script, *Sphere, TEXT("Sphere Radius"),
					FNiagaraTypeDefinition::GetFloatDef(), Spec.SpawnRadius);
			}
		}
		if (Spec.Speed > 0.f)
		{
			if (UNiagaraNodeFunctionCall* Velocity = AddModule(*ParticleSpawnOutput,
				TEXT("/Niagara/Modules/Spawn/Velocity/AddVelocity.AddVelocity")))
			{
				SetModuleInput(EmitterName, *Data->SpawnScriptProps.Script, *Velocity, TEXT("Velocity"),
					FNiagaraTypeDefinition::GetVec3Def(), FVector3f(0.f, 0.f, Spec.Speed));
			}
		}

		// --- particle update: age, drag, fade (the template's Color module), force solve --------
		AddModule(*ParticleUpdateOutput, TEXT("/Niagara/Modules/Update/Lifetime/UpdateAge.UpdateAge"));
		if (Spec.Drag > 0.f)
		{
			if (UNiagaraNodeFunctionCall* Drag = AddModule(*ParticleUpdateOutput,
				TEXT("/Niagara/Modules/Update/Forces/Drag.Drag")))
			{
				SetModuleInput(EmitterName, *Data->UpdateScriptProps.Script, *Drag, TEXT("Drag"),
					FNiagaraTypeDefinition::GetFloatDef(), Spec.Drag);
			}
		}
		AddModule(*ParticleUpdateOutput, TEXT("/Niagara/Modules/Update/Color/Color.Color"));
		AddModule(*ParticleUpdateOutput, TEXT("/Niagara/Modules/Solvers/SolveForcesAndVelocity.SolveForcesAndVelocity"));
		return Emitter;
	}

	/** Points the sprite renderers of one emitter handle at the material the orb assigns at runtime. */
	void BindSpriteMaterialToUserParameter(UNiagaraSystem& System, const FGuid& EmitterHandleId)
	{
		for (FNiagaraEmitterHandle& Handle : System.GetEmitterHandles())
		{
			if (Handle.GetId() != EmitterHandleId)
			{
				continue;
			}
			FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
			if (!Data)
			{
				continue;
			}
			Data->ForEachRenderer([&](UNiagaraRendererProperties* Renderer)
			{
				if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
				{
					Sprite->Modify();
					Sprite->MaterialUserParamBinding.Parameter = FNiagaraVariable(
						FNiagaraTypeDefinition::GetUMaterialDef(), FName(TEXT("User.OrbMaterial")));
				}
			});
		}
	}
}

UNiagaraSystem* UAscendEnergyEditorLibrary::BuildEnergyOrbSystem(const FString& PackagePath, const FString& AssetName,
	UMaterialInterface* SpriteMaterial)
{
	if (PackagePath.IsEmpty() || AssetName.IsEmpty())
	{
		return nullptr;
	}
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	const FString ObjectPath = FString::Printf(TEXT("%s/%s.%s"), *PackagePath, *AssetName, *AssetName);
	// Creating over an existing asset silently stacks a second copy of the emitters on top of the
	// first, so the path is required to be free and the caller owns the cleanup.
	FAssetRegistryModule& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	if (AssetRegistry.Get().GetAssetByObjectPath(FSoftObjectPath(ObjectPath)).IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[AscendEnergy] %s already exists; delete it before rebuilding so the emitters are not duplicated."),
			*ObjectPath);
		return nullptr;
	}

	UNiagaraSystem* System = Cast<UNiagaraSystem>(AssetTools.CreateAsset(
		AssetName, PackagePath, UNiagaraSystem::StaticClass(), NewObject<UNiagaraSystemFactoryNew>()));
	if (!System)
	{
		UE_LOG(LogTemp, Error, TEXT("[AscendEnergy] Could not create the Niagara system at %s"), *ObjectPath);
		return nullptr;
	}

	// One user parameter carries the sprite material so the orb can drive a single dynamic material
	// instance for every layer instead of baking the tint into the asset. Object parameters go in
	// through SetUObject: the typed SetParameterValue overload asserts on the pointer's byte width.
	FNiagaraUserRedirectionParameterStore& Exposed = System->GetExposedParameters();
	const FNiagaraVariable MaterialVariable(FNiagaraTypeDefinition::GetUMaterialDef(), FName(TEXT("User.OrbMaterial")));
	Exposed.AddParameter(MaterialVariable);
	UMaterialInterface* ResolvedMaterial = SpriteMaterial;
	if (!ResolvedMaterial)
	{
		ResolvedMaterial = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Niagara/DefaultAssets/DefaultSpriteMaterial.DefaultSpriteMaterial"));
	}
	Exposed.SetUObject(ResolvedMaterial, MaterialVariable);

	FOrbEmitterSpec Core;
	Core.Name = TEXT("OrbCore");
	Core.Rate = 24.f;
	Core.LifetimeMin = 0.45f;
	Core.LifetimeMax = 0.75f;
	Core.SizeMin = 26.f;
	Core.SizeMax = 38.f;
	Core.SpawnRadius = 3.f;
	Core.Drag = 0.4f;

	FOrbEmitterSpec Motes;
	Motes.Name = TEXT("OrbMotes");
	Motes.Rate = 14.f;
	Motes.bBurst = true;
	Motes.LifetimeMin = 0.35f;
	Motes.LifetimeMax = 0.7f;
	Motes.SizeMin = 6.f;
	Motes.SizeMax = 12.f;
	Motes.SpawnRadius = 16.f;
	Motes.Speed = 24.f;

	int32 Added = 0;
	const FOrbEmitterSpec Specs[] = {Core, Motes};
	for (const FOrbEmitterSpec& Spec : Specs)
	{
		UNiagaraEmitter* Emitter = CreateOrbEmitter(System->GetOutermost(), Spec);
		if (!Emitter)
		{
			continue;
		}
		const FGuid HandleId = FNiagaraEditorUtilities::AddEmitterToSystem(
			*System, *Emitter, Emitter->GetExposedVersion().VersionGuid);
		BindSpriteMaterialToUserParameter(*System, HandleId);
		++Added;
	}

	System->RequestCompile(false);
	System->WaitForCompilationComplete();
	System->MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] Built %s with %d emitter(s) using material %s"),
		*ObjectPath, Added, *GetNameSafe(ResolvedMaterial));
	return System;
}

bool UAscendEnergyEditorLibrary::EnsureNiagaraSpriteUsage(UMaterialInterface* Material)
{
	// The usage flag is authored on the material asset itself, so a material instance cannot carry
	// it: instances only inherit it from their parent.
	UMaterial* BaseMaterial = Cast<UMaterial>(Material);
	if (!BaseMaterial)
	{
		UE_LOG(LogTemp, Warning, TEXT("[AscendEnergy] %s is not a material asset, so its Niagara sprite usage cannot be set."),
			*GetNameSafe(Material));
		return false;
	}
	bool bNeedsRecompile = false;
	BaseMaterial->SetMaterialUsage(bNeedsRecompile, MATUSAGE_NiagaraSprites);
	if (bNeedsRecompile)
	{
		BaseMaterial->PostEditChange();
		BaseMaterial->MarkPackageDirty();
	}
	return true;
}

int32 UAscendEnergyEditorLibrary::GetNiagaraEmitterCount(UNiagaraSystem* System)
{
	return System ? System->GetEmitterHandles().Num() : -1;
}

bool UAscendEnergyEditorLibrary::HasNiagaraUserParameter(UNiagaraSystem* System, const FString& ParameterName)
{
	if (!System || ParameterName.IsEmpty())
	{
		return false;
	}
	for (const FNiagaraVariable& Variable : System->GetExposedParameters().ReadParameterVariables())
	{
		if (Variable.GetName() == FName(*ParameterName))
		{
			return true;
		}
	}
	return false;
}

bool UAscendEnergyEditorLibrary::ConfigureBlastRing(UNiagaraSystem* Copy, int32 Count, float Radius, float Tube, float Strength, float Lifetime)
{
    if (!Copy || Copy->GetName() != TEXT("NS_Archer_BlastStep_Ring") || Count < 1 || Tube <= 0 || Radius <= Tube || Lifetime <= 0) return false;
    Copy->Modify();
    // Keep the vortex's GPU source and its matching particle reader as a pair.
    TSet<FGuid> Unused;
    for (const auto& H : Copy->GetEmitterHandles())
        if (H.GetName() != TEXT("NE_ParticleCaptureBasic") && H.GetName() != TEXT("Fountain001")) Unused.Add(H.GetId());
    if (Unused.Num()) Copy->RemoveEmitterHandlesById(Unused);
    auto* Handle = Copy->GetEmitterHandles().FindByPredicate([](const auto& H){ return H.GetName() == TEXT("Fountain001"); });
    if (!Handle || Copy->GetEmitterHandles().Num() != 2) return false;
    auto* Data = Handle->GetEmitterData();
    auto* Source = Cast<UNiagaraScriptSource>(Data->GraphSource);
    if (!Source || !Source->NodeGraph) return false;
    Data->bLocalSpace = false;
    auto& Graph = *Source->NodeGraph;
    Graph.Modify();
    auto* Output = FindOutputNode(Graph, ENiagaraScriptUsage::EmitterUpdateScript, Data->EmitterUpdateScriptProps.Script->GetUsageId());
    if (!Output) return false;
    TMap<FString, UNiagaraNodeFunctionCall*> Calls;
    for (UEdGraphNode* Node : Graph.Nodes)
        if (auto* Call = Cast<UNiagaraNodeFunctionCall>(Node)) Calls.Add(Call->GetFunctionName(), Call);
    auto* Shape = Calls.FindRef(TEXT("ShapeLocation"));
    auto* Force = Calls.FindRef(TEXT("PointForce"));
    auto* Init = Calls.FindRef(TEXT("InitializeParticle"));
    if (!Shape || !Force || !Init || !Calls.Contains(TEXT("Set2DVelocityColor"))) return false;
    auto* Primitive = Shape->FindPin(TEXT("Shape Primitive"));
    if (!Primitive) return false;
    Primitive->DefaultValue = TEXT("NewEnumerator3"); // ENiagara_LocationShapes: Torus
    for (const auto& Pair : Calls)
        if (Pair.Key == TEXT("SpawnRate") || Pair.Key == TEXT("VortexForce") ||
            Pair.Key.StartsWith(TEXT("CurlNoiseForce")) || Pair.Key == TEXT("NM_ApplyWindField"))
            FNiagaraStackGraphUtilities::SetModuleIsEnabled(*Pair.Value, false);
    FNiagaraStackGraphUtilities::SetModuleIsEnabled(*Shape, true);
    FNiagaraStackGraphUtilities::SetModuleIsEnabled(*Force, true);
    auto* Burst = Calls.FindRef(TEXT("SpawnBurst_Instantaneous"));
    if (!Burst) Burst = AddModule(*Output, TEXT("/Niagara/Modules/Emitter/SpawnBurst_Instantaneous.SpawnBurst_Instantaneous"));
    if (!Burst) return false;
    // The original vortex loops. Never inject a second, smaller ring on a later loop.
    auto* Limit = Burst->FindPin(TEXT("UseLoopCountLimit"));
    auto* State = Calls.FindRef(TEXT("EmitterState"));
    if (!Limit || !State) return false;
    Limit->DefaultValue = TEXT("true");
    const FString Name = Handle->GetInstance().Emitter->GetUniqueEmitterName();
    auto& Spawn = *Data->SpawnScriptProps.Script;
    auto& Update = *Data->UpdateScriptProps.Script;
    auto Float = FNiagaraTypeDefinition::GetFloatDef();
    SetModuleInput(Name, *Data->EmitterUpdateScriptProps.Script, *Burst, TEXT("Spawn Count"), FNiagaraTypeDefinition::GetIntDef(), Count);
    SetModuleInput(Name, *Data->EmitterUpdateScriptProps.Script, *Burst, TEXT("Loop Count Limit"), FNiagaraTypeDefinition::GetIntDef(), 1);
    SetModuleInput(Name, *Data->EmitterUpdateScriptProps.Script, *State, TEXT("Loop Duration"), Float, 2.f);
    SetModuleInput(Name, Spawn, *Shape, TEXT("Large Radius"), Float, Radius);
    SetModuleInput(Name, Spawn, *Shape, TEXT("Handle Radius"), Float, Tube);
    SetModuleInput(Name, Spawn, *Init, TEXT("Lifetime"), Float, Lifetime);
    SetModuleInput(Name, Update, *Force, TEXT("Force Strength"), Float, Strength);
    SetModuleInput(Name, Update, *Force, TEXT("Force Falloff Distance"), Float, 900.f);
    if (auto* Drag = Calls.FindRef(TEXT("Drag"))) SetModuleInput(Name, Update, *Drag, TEXT("Drag"), Float, 2.f);
    Graph.NotifyGraphChanged();
    Copy->RequestCompile(true);
    Copy->WaitForCompilationComplete();
    Copy->MarkPackageDirty();
    return true;
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
