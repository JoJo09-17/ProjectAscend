#include "Combat/Dragon/AscendDragonEditorLibrary.h"
#include "Combat/Dragon/AscendDragonAnimInstance.h"
#include "Combat/Dragon/AscendDragonNotify.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace1D.h"
#if WITH_EDITOR
#include "AnimationBlueprintLibrary.h"
#include "Animation/Skeleton.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "UObject/UnrealType.h"
#endif

bool UAscendDragonEditorLibrary::BuildAnimation(UAnimBlueprint* Blueprint, UBlendSpace1D* Blend, const TArray<UAnimSequence*>& Sequences, const TArray<float>& Speeds)
{
#if WITH_EDITOR
	if (!Blueprint || !Blend || Sequences.Num() != Speeds.Num() || Sequences.Num() < 2) { return false; }
	for (const auto* Sequence : Sequences) { if (!Sequence || Sequence->GetSkeleton() != Blueprint->TargetSkeleton) { return false; } }
	Blend->Modify();
	auto& Axis = const_cast<FBlendParameter&>(Blend->GetBlendParameter(0));
	Axis.DisplayName = TEXT("ForwardSpeed"); Axis.Min = Speeds[0]; Axis.Max = Speeds.Last(); Axis.GridNum = 8;
	if (auto* P = FindFProperty<FFloatProperty>(Blend->GetClass(), TEXT("TargetWeightInterpolationSpeedPerSec"))) { P->SetPropertyValue_InContainer(Blend, 7.f); }
	while (Blend->GetNumberOfBlendSamples()) { Blend->DeleteSample(Blend->GetNumberOfBlendSamples() - 1); }
	for (int32 I = 0; I < Sequences.Num(); ++I) { if (Blend->AddSample(Sequences[I], FVector(Speeds[I], 0, 0)) == INDEX_NONE) { return false; } }
	Blend->ValidateSampleData(); Blend->ResampleData(); Blend->PostEditChange(); Blend->MarkPackageDirty();
	Blueprint->Modify();
	TArray<UEdGraph*> Graphs; Blueprint->GetAllGraphs(Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		if (Graph->GetFName() != TEXT("AnimGraph")) { continue; }
		Graph->Modify();
		UAnimGraphNode_Root* Root = nullptr;
		const auto Nodes = Graph->Nodes;
		for (UEdGraphNode* Node : Nodes)
		{
			if (auto* R = Cast<UAnimGraphNode_Root>(Node)) { Root = R; }
			else { FBlueprintEditorUtils::RemoveNode(Blueprint, Node, true); }
		}
		if (!Root) { return false; }
		FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> PlayerCreator(*Graph);
		auto* Player = PlayerCreator.CreateNode(); Player->Node.SetBlendSpace(Blend); Player->NodePosX = -500; PlayerCreator.Finalize();
		FGraphNodeCreator<UK2Node_VariableGet> GetterCreator(*Graph);
		auto* Getter = GetterCreator.CreateNode(); Getter->VariableReference.SetSelfMember(GET_MEMBER_NAME_CHECKED(UAscendDragonAnimInstance, ForwardSpeed)); Getter->NodePosX = -750; GetterCreator.Finalize();
		FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
		auto* Slot = SlotCreator.CreateNode(); Slot->Node.SlotName = TEXT("DragonSlot"); Slot->NodePosX = -250; SlotCreator.Finalize();
		auto Output = [](UEdGraphNode* Node) -> UEdGraphPin* { for (auto* Pin : Node->Pins) { if (Pin->Direction == EGPD_Output && Pin->PinType.PinCategory == TEXT("struct")) { return Pin; } } return nullptr; };
		const auto* Schema = Graph->GetSchema();
		if (!Schema->TryCreateConnection(Getter->GetValuePin(), Player->FindPin(TEXT("X"))) || !Schema->TryCreateConnection(Output(Player), Slot->FindPin(TEXT("Source"))) || !Schema->TryCreateConnection(Output(Slot), Root->FindPin(TEXT("Result")))) { return false; }
		Blueprint->TargetSkeleton->SetSlotGroupName(TEXT("DragonSlot"), TEXT("DragonGroup"));
		Blueprint->TargetSkeleton->MarkPackageDirty();
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint); FKismetEditorUtilities::CompileBlueprint(Blueprint);
		Blueprint->MarkPackageDirty();
		return Blueprint->Status != BS_Error;
	}
#endif
	return false;
}

bool UAscendDragonEditorLibrary::AddFlightAnimation(UAnimBlueprint* Blueprint, UBlendSpace1D* FlightBlend, const TArray<UAnimSequence*>& Sequences)
{
#if WITH_EDITOR
	if (!Blueprint || !FlightBlend || Sequences.Num()!=3) { return false; }
	for (auto* Sequence : Sequences) { if (!Sequence || Sequence->GetSkeleton()!=Blueprint->TargetSkeleton) { return false; } }
	FlightBlend->Modify();
	auto& Axis=const_cast<FBlendParameter&>(FlightBlend->GetBlendParameter(0));
	Axis.DisplayName=TEXT("ForwardSpeed"); Axis.Min=-420.f; Axis.Max=420.f; Axis.GridNum=4;
	while (FlightBlend->GetNumberOfBlendSamples()) { FlightBlend->DeleteSample(FlightBlend->GetNumberOfBlendSamples()-1); }
	for (int32 I=0;I<3;++I) { FlightBlend->AddSample(Sequences[I],FVector((I-1)*420.f,0,0)); }
	FlightBlend->ValidateSampleData(); FlightBlend->ResampleData(); FlightBlend->PostEditChange(); FlightBlend->MarkPackageDirty();
	TArray<UEdGraph*> Graphs; Blueprint->GetAllGraphs(Graphs);
	for (auto* Graph : Graphs)
	{
		if (Graph->GetFName()!=TEXT("AnimGraph")) { continue; }
		UAnimGraphNode_BlendSpacePlayer* Ground=nullptr;
		UAnimGraphNode_Slot* FullSlot=nullptr;
		UAnimGraphNode_Root* Root=nullptr;
		for (UEdGraphNode* Node:Graph->Nodes)
		{
			if (auto* P=Cast<UAnimGraphNode_BlendSpacePlayer>(Node)) { Ground=P; }
			if (auto* P=Cast<UAnimGraphNode_Slot>(Node)) { FullSlot=P; }
			if (auto* P=Cast<UAnimGraphNode_Root>(Node)) { Root=P; }
		}
		if (!Ground || !FullSlot || !Root) { return false; }
		const auto* Schema=Graph->GetSchema();
		auto Out=[](UEdGraphNode* Node)->UEdGraphPin* { for (auto* Pin:Node->Pins) { if (Pin->Direction==EGPD_Output && Pin->PinType.PinCategory==TEXT("struct")) { return Pin; } } return nullptr; };
		auto Link=[&](UEdGraphPin* A,UEdGraphPin* B) { return A && B && Schema->TryCreateConnection(A,B); };
		FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> FlyCreator(*Graph);
		auto* Fly=FlyCreator.CreateNode(); Fly->Node.SetBlendSpace(FlightBlend); Fly->NodePosX=-800; Fly->NodePosY=-300; FlyCreator.Finalize();
		FGraphNodeCreator<UK2Node_VariableGet> SpeedCreator(*Graph);
		auto* Speed=SpeedCreator.CreateNode(); Speed->VariableReference.SetSelfMember(GET_MEMBER_NAME_CHECKED(UAscendDragonAnimInstance,ForwardSpeed)); SpeedCreator.Finalize();
		FGraphNodeCreator<UK2Node_VariableGet> BoolCreator(*Graph);
		auto* Bool=BoolCreator.CreateNode(); Bool->VariableReference.SetSelfMember(GET_MEMBER_NAME_CHECKED(UAscendDragonAnimInstance,bFlying)); BoolCreator.Finalize();
		FGraphNodeCreator<UAnimGraphNode_BlendListByBool> ChooseCreator(*Graph);
		auto* Choose=ChooseCreator.CreateNode(); ChooseCreator.Finalize();
		const_cast<TArray<float>&>(Choose->Node.GetBlendTimes()).Init(.22f,2);
		Schema->BreakPinLinks(*FullSlot->FindPin(TEXT("Source")),false);
		if (!Link(Speed->GetValuePin(),Fly->FindPin(TEXT("X"))) || !Link(Bool->GetValuePin(),Choose->FindPin(TEXT("bActiveValue")))
			|| !Link(Out(Fly),Choose->FindPin(TEXT("BlendPose_0"))) || !Link(Out(Ground),Choose->FindPin(TEXT("BlendPose_1")))
			|| !Link(Out(Choose),FullSlot->FindPin(TEXT("Source")))) { return false; }
		// Cache the full-body flight/transition pose; the air slot overlays only Neck descendants.
		FGraphNodeCreator<UAnimGraphNode_SaveCachedPose> CacheCreator(*Graph);
		auto* Cache=CacheCreator.CreateNode(); Cache->CacheName=TEXT("DragonBody"); CacheCreator.Finalize();
		Schema->BreakPinLinks(*Root->FindPin(TEXT("Result")),false);
		if (!Link(Out(FullSlot),Cache->FindPin(TEXT("Pose")))) { return false; }
		auto MakeUse=[&]() { FGraphNodeCreator<UAnimGraphNode_UseCachedPose> Creator(*Graph); auto* Use=Creator.CreateNode(); Use->SaveCachedPoseNode=Cache; Creator.Finalize(); return Use; };
		auto* Base=MakeUse(); auto* AirBase=MakeUse();
		FGraphNodeCreator<UAnimGraphNode_Slot> AirCreator(*Graph);
		auto* Air=AirCreator.CreateNode(); Air->Node.SlotName=TEXT("DragonAirSlot"); AirCreator.Finalize();
		FGraphNodeCreator<UAnimGraphNode_LayeredBoneBlend> LayerCreator(*Graph);
		auto* Layer=LayerCreator.CreateNode(); Layer->Node.AddPose();
		FBranchFilter Filter; Filter.BoneName=TEXT("Neck"); Filter.BlendDepth=3;
		Layer->Node.LayerSetup[0].BranchFilters.Add(Filter); Layer->Node.bMeshSpaceRotationBlend=true; LayerCreator.Finalize();
		if (!Link(Out(Base),Layer->FindPin(TEXT("BasePose"))) || !Link(Out(AirBase),Air->FindPin(TEXT("Source")))
			|| !Link(Out(Air),Layer->FindPin(TEXT("BlendPoses_0"))) || !Link(Out(Layer),Root->FindPin(TEXT("Result")))) { return false; }
		Blueprint->TargetSkeleton->SetSlotGroupName(TEXT("DragonAirSlot"),TEXT("DragonGroup"));
		Blueprint->TargetSkeleton->MarkPackageDirty();
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint); FKismetEditorUtilities::CompileBlueprint(Blueprint); Blueprint->MarkPackageDirty();
		return Blueprint->Status!=BS_Error;
	}
#endif
	return false;
}

bool UAscendDragonEditorLibrary::SetAttackTiming(UAnimMontage* Montage, float Open, float Close, bool bProjectile)
{
#if WITH_EDITOR
	if (!Montage || Open <= 0.f || Open >= Montage->GetPlayLength() || (!bProjectile && (Close <= Open || Close >= Montage->GetPlayLength()))) { return false; }
	Montage->Modify();
	Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E) { return E.Notify && E.Notify->IsA<UAscendDragonNotify>(); });
	TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage, Tracks);
	if (!Tracks.Contains(TEXT("DragonCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage, TEXT("DragonCombat")); }
	for (int32 I = 0; I < (bProjectile ? 1 : 2); ++I)
	{
		auto* Notify = Cast<UAscendDragonNotify>(UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage, TEXT("DragonCombat"), I ? Close : Open, UAscendDragonNotify::StaticClass()));
		if (!Notify) { return false; }
		Notify->Event = bProjectile ? EAscendDragonEvent::Release : (I ? EAscendDragonEvent::DamageClose : EAscendDragonEvent::DamageOpen);
	}
	Montage->BlendIn.SetBlendTime(.18f); Montage->BlendOut.SetBlendTime(.22f);
	Montage->PostEditChange(); Montage->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

bool UAscendDragonEditorLibrary::SetActionTiming(UAnimMontage* Montage, float Time, EAscendDragonEvent Event)
{
#if WITH_EDITOR
	if (!Montage || Time <= 0.f || Time >= Montage->GetPlayLength() || (Event != EAscendDragonEvent::Roar && Event != EAscendDragonEvent::TakeOffSkill)) { return false; }
	Montage->Modify();
	Montage->Notifies.RemoveAll([Event](const FAnimNotifyEvent& Entry) { const auto* N=Cast<UAscendDragonNotify>(Entry.Notify); return N && N->Event==Event; });
	TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
	if (!Tracks.Contains(TEXT("DragonAction"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("DragonAction")); }
	auto* Notify=Cast<UAscendDragonNotify>(UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage,TEXT("DragonAction"),Time,UAscendDragonNotify::StaticClass()));
	if (!Notify) { return false; }
	Notify->Event=Event; Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
	return false;
#endif
}
