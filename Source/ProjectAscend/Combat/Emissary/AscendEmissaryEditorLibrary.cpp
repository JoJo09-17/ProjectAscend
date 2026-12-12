#include "Combat/Emissary/AscendEmissaryEditorLibrary.h"
#include "Combat/Emissary/AscendEmissaryAnimInstance.h"
#include "Combat/Emissary/AscendEmissaryNotify.h"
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

bool UAscendEmissaryEditorLibrary::BuildAnimation(UAnimBlueprint* Blueprint, UBlendSpace1D* Blend, const TArray<UAnimSequence*>& Sequences, const TArray<float>& Speeds)
{
#if WITH_EDITOR
	if (!Blueprint || !Blend || Sequences.Num() != Speeds.Num() || Sequences.Num() < 2) { return false; }
	for (const auto* Sequence : Sequences) { if (!Sequence || Sequence->GetSkeleton() != Blueprint->TargetSkeleton) { return false; } }
	Blend->Modify();
	auto& Axis = const_cast<FBlendParameter&>(Blend->GetBlendParameter(0));
	Axis.DisplayName = TEXT("Speed"); Axis.Min = Speeds[0]; Axis.Max = Speeds.Last(); Axis.GridNum = 8;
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
		auto* Getter = GetterCreator.CreateNode(); Getter->VariableReference.SetSelfMember(GET_MEMBER_NAME_CHECKED(UAscendEmissaryAnimInstance, Speed)); Getter->NodePosX = -750; GetterCreator.Finalize();
		FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
		auto* Slot = SlotCreator.CreateNode(); Slot->Node.SlotName = TEXT("EmissarySlot"); Slot->NodePosX = -250; SlotCreator.Finalize();
		auto Output = [](UEdGraphNode* Node) -> UEdGraphPin* { for (auto* Pin : Node->Pins) { if (Pin->Direction == EGPD_Output && Pin->PinType.PinCategory == TEXT("struct")) { return Pin; } } return nullptr; };
		const auto* Schema = Graph->GetSchema();
		if (!Schema->TryCreateConnection(Getter->GetValuePin(), Player->FindPin(TEXT("X"))) || !Schema->TryCreateConnection(Output(Player), Slot->FindPin(TEXT("Source"))) || !Schema->TryCreateConnection(Output(Slot), Root->FindPin(TEXT("Result")))) { return false; }
		Blueprint->TargetSkeleton->SetSlotGroupName(TEXT("EmissarySlot"), TEXT("EmissaryGroup"));
		Blueprint->TargetSkeleton->MarkPackageDirty();
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint); FKismetEditorUtilities::CompileBlueprint(Blueprint);
		Blueprint->MarkPackageDirty();
		return Blueprint->Status != BS_Error;
	}
#endif
	return false;
}

bool UAscendEmissaryEditorLibrary::BuildSpell(UAnimMontage* Montage,UAnimSequence* Ready,UAnimSequence* Cast,UAnimSequence* Channel,float ReadySeconds,float CastRate,float ChannelRate)
{
#if WITH_EDITOR
	if (!Montage || !Ready || !Cast || !Channel || ReadySeconds<=0 || ReadySeconds>Ready->GetPlayLength() || CastRate<=0 || ChannelRate<=0) { return false; }
	for (auto* Seq:{Ready,Cast,Channel}) { if (Seq->GetSkeleton()!=Montage->GetSkeleton()) { return false; } }
	Montage->Modify(); Montage->SlotAnimTracks.Reset(); FSlotAnimationTrack Track; Track.SlotName=TEXT("EmissarySlot");
	float Time=0;
	for (auto* Seq:{Ready,Cast,Channel})
	{
		FAnimSegment Segment; Segment.SetAnimReference(Seq); Segment.StartPos=Time; Segment.AnimStartTime=0.f;
		Segment.AnimEndTime=Seq->GetPlayLength(); Segment.AnimPlayRate=Seq==Ready?Ready->GetPlayLength()/ReadySeconds:(Seq==Cast?CastRate:ChannelRate); Segment.LoopingCount=1;
		Track.AnimTrack.AnimSegments.Add(Segment); Time+=Segment.GetLength();
	}
	Montage->SlotAnimTracks.Add(Track); Montage->SetCompositeLength(Time);
	Montage->CompositeSections.Reset(); Montage->AddAnimCompositeSection(TEXT("Default"),0.f);
	Montage->BlendIn.SetBlendTime(.18f); Montage->BlendOut.SetBlendTime(.22f);
	Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
	return false;
#endif
}

bool UAscendEmissaryEditorLibrary::SetTiming(UAnimMontage* Montage,bool bSpell,float Open,float Close,const TArray<float>& ReleaseTimes)
{
#if WITH_EDITOR
	if (!Montage || Open<=0 || Open>=Montage->GetPlayLength() || (!bSpell && (Close<=Open || Close>=Montage->GetPlayLength()))) { return false; }
	for (float Time:ReleaseTimes) { if (Time<Open || Time>=Montage->GetPlayLength()) { return false; } }
	Montage->Modify(); Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E) { return E.Notify && E.Notify->IsA<UAscendEmissaryNotify>(); });
	TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
	if (!Tracks.Contains(TEXT("EmissaryCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("EmissaryCombat")); }
	auto Add=[&](float Time,EAscendEmissaryEvent Event,int32 Index)
	{
		auto* N=Cast<UAscendEmissaryNotify>(UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage,TEXT("EmissaryCombat"),Time,UAscendEmissaryNotify::StaticClass()));
		if (!N) { return false; } N->Event=Event; N->ReleaseIndex=Index; return true;
	};
	if (!Add(Open,bSpell?EAscendEmissaryEvent::CastStart:EAscendEmissaryEvent::DamageOpen,0)) { return false; }
	if (bSpell) { for (int32 I=0;I<ReleaseTimes.Num();++I) { if (!Add(ReleaseTimes[I],EAscendEmissaryEvent::Release,I)) { return false; } } }
	else if (!Add(Close,EAscendEmissaryEvent::DamageClose,0)) { return false; }
	Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
	return false;
#endif
}

