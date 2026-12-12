#include "Environment/AscendSceneParticleEditor.h"
#include "NiagaraSystem.h"
#if WITH_EDITOR
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "NiagaraSystemFactoryNew.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraEmitter.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraScriptSource.h"
#include "NiagaraDataInterfaceExport.h"
#include "NiagaraRendererProperties.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"
namespace
{
 void RemoveSourceRenderers(UNiagaraSystem* System)
 {
  for (auto& Handle : System->GetEmitterHandles())
  {
   auto* Data=Handle.GetEmitterData();
   if (!Data) continue;
   TArray<UNiagaraRendererProperties*> Renderers;
   Data->ForEachRenderer([&](UNiagaraRendererProperties* R){ Renderers.Add(R); });
   for (auto* R : Renderers) Handle.GetInstance().Emitter->RemoveRenderer(R,Data->Version.VersionGuid);
  }
  System->RequestCompile(false); System->WaitForCompilationComplete(); System->MarkPackageDirty();
 }
}
#endif

UNiagaraSystem* UAscendSceneParticleEditor::BuildSourceSystem()
{
#if WITH_EDITOR
 const TCHAR* Path=TEXT("/Game/Environment/NS_SceneCombustionSource.NS_SceneCombustionSource");
 if (auto* Existing=LoadObject<UNiagaraSystem>(nullptr,Path,nullptr,LOAD_NoWarn)) { RemoveSourceRenderers(Existing); return Existing; }
 auto* Template=LoadObject<UNiagaraEmitter>(nullptr,TEXT("/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal"));
 if (!Template) return nullptr;
 auto& Assets=FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
 auto* System=Cast<UNiagaraSystem>(Assets.CreateAsset(TEXT("NS_SceneCombustionSource"),TEXT("/Game/Environment"),UNiagaraSystem::StaticClass(),NewObject<UNiagaraSystemFactoryNew>()));
 if (!System) return nullptr;
 auto* Emitter=DuplicateObject<UNiagaraEmitter>(Template,GetTransientPackage());
 Emitter->SetUniqueEmitterName(TEXT("SceneFireSeeds"));
 auto* Data=Emitter->GetLatestEmitterData();
 Data->SimTarget=ENiagaraSimTarget::CPUSim;
 Data->bLocalSpace=false;
 auto* Source=Cast<UNiagaraScriptSource>(Data->GraphSource);
 auto* Graph=Source ? Source->NodeGraph.Get() : nullptr;
 if (!Graph) return nullptr;
 auto Output=[&](ENiagaraScriptUsage Usage)->UNiagaraNodeOutput*
 {
  for (UEdGraphNode* Node : Graph->Nodes) if (auto* N=Cast<UNiagaraNodeOutput>(Node);N && N->GetUsage()==Usage) return N;
  return nullptr;
 };
 auto* Spawn=Output(ENiagaraScriptUsage::ParticleSpawnScript);
 auto* Update=Output(ENiagaraScriptUsage::ParticleUpdateScript);
 auto* Emit=Output(ENiagaraScriptUsage::EmitterUpdateScript);
 if (!Spawn || !Update || !Emit) return nullptr;
 auto Module=[&](UNiagaraNodeOutput* O,const TCHAR* P)
 {
  auto* Script=LoadObject<UNiagaraScript>(nullptr,P);
  return Script ? FNiagaraStackGraphUtilities::AddScriptModuleToStack(Script,*O) : nullptr;
 };
 auto Override=[](UNiagaraNodeFunctionCall* N,const TCHAR* Name,FNiagaraTypeDefinition Type)->UEdGraphPin&
 {
  auto Handle=FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(FNiagaraParameterHandle::CreateModuleParameterHandle(FName(Name)),N);
  return FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(*N,Handle,Type,FGuid(),FGuid());
 };
 auto Link=[&](UNiagaraNodeFunctionCall* N,const TCHAR* Input,const TCHAR* Name,FNiagaraTypeDefinition Type)
 {
  if (!N) return false;
  FNiagaraVariable Var(Type,Name);
  if (FString(Name).StartsWith(TEXT("User.")) && System->GetExposedParameters().IndexOf(Var)==INDEX_NONE) System->GetExposedParameters().AddParameter(Var);
  FNiagaraStackGraphUtilities::SetLinkedParameterValueForFunctionInput(Override(N,Input,Type),Var,{});
  return true;
 };
 const auto Float=FNiagaraTypeDefinition::GetFloatDef(), Vec=FNiagaraTypeDefinition::GetVec3Def();
 auto* Rate=Module(Emit,TEXT("/Niagara/Modules/Emitter/SpawnRate.SpawnRate"));
 if (!Link(Rate,TEXT("SpawnRate"),TEXT("User.SpawnRate"),Float)) return nullptr;
 auto* Init=Module(Spawn,TEXT("/Niagara/Modules/Spawn/Initialization/V2/InitializeParticle.InitializeParticle"));
 if (!Init) return nullptr;
 for (const TCHAR* Name : {TEXT("Lifetime"),TEXT("Lifetime Min"),TEXT("Lifetime Max")}) Link(Init,Name,TEXT("User.Lifetime"),Float);
 auto* Sphere=Module(Spawn,TEXT("/Niagara/Modules/Spawn/Location/SphereLocation.SphereLocation"));
 if (!Link(Sphere,TEXT("Sphere Radius"),TEXT("User.SpawnRadius"),Float)) return nullptr;
 auto* Velocity=Module(Spawn,TEXT("/Niagara/Modules/Spawn/Velocity/AddVelocity.AddVelocity"));
 if (!Link(Velocity,TEXT("Velocity"),TEXT("User.Velocity"),Vec)) return nullptr;
 if (!Module(Update,TEXT("/Niagara/Modules/Update/Lifetime/UpdateAge.UpdateAge")) ||
     !Module(Update,TEXT("/Niagara/Modules/Solvers/SolveForcesAndVelocity.SolveForcesAndVelocity"))) return nullptr;
 auto* Export=Module(Update,TEXT("/Niagara/Modules/ExportParticleData/ExportParticleDataToBlueprint.ExportParticleDataToBlueprint"));
 if (!Export) return nullptr;
 Override(Export,TEXT("Condition To Export Data"),FNiagaraTypeDefinition::GetBoolDef()).DefaultValue=TEXT("true");
 Override(Export,TEXT("Delay Between Data Exports"),Float).DefaultValue=TEXT("0.0");
 Link(Export,TEXT("Vector to Send (As Struct Position)"),TEXT("Particles.Position"),FNiagaraTypeDefinition::GetPositionDef());
 Link(Export,TEXT("Vector To Send (As Struct Velocity)"),TEXT("Particles.Velocity"),Vec);
 Link(Export,TEXT("Float To Send (As Struct Size)"),TEXT("User.Radius"),Float);
 UNiagaraDataInterface* Interface=nullptr;
 FNiagaraStackGraphUtilities::SetDataInterfaceValueForFunctionInput(
  Override(Export,TEXT("Export Particle Data Interface"),FNiagaraTypeDefinition(UNiagaraDataInterfaceExport::StaticClass())),
  UNiagaraDataInterfaceExport::StaticClass(),TEXT("SceneParticleExport"),Interface);
 auto* ExportDI=Cast<UNiagaraDataInterfaceExport>(Interface);
 if (!ExportDI) return nullptr;
 FNiagaraVariable Callback(FNiagaraTypeDefinition::GetUObjectDef(),TEXT("User.Callback"));
 ExportDI->CallbackHandlerParameter.Parameter=Callback;
 System->GetExposedParameters().AddParameter(Callback);
 FNiagaraEditorUtilities::AddEmitterToSystem(*System,*Emitter,Emitter->GetExposedVersion().VersionGuid);
 RemoveSourceRenderers(System);
 return System;
#else
 return nullptr;
#endif
}
