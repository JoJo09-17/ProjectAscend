#include "Combat/AscendMeleeEditorLibrary.h"
#include "Combat/AscendSaberAnimInstance.h"
#include "Animation/AnimMontage.h"
#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimStateTransitionNode.h"
#include "K2Node_VariableGet.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#endif

bool UAscendMeleeEditorLibrary::ConfigureSmoothMontage(UAnimMontage* Montage, float BlendInTime, float BlendOutTime)
{
#if WITH_EDITOR
	if (!Montage || BlendInTime <= 0.f || BlendOutTime <= 0.f) { return false; }
	Montage->Modify();
	UE_LOG(LogTemp, Display, TEXT("Saber blend %s: %.3f/%.3f -> %.3f/%.3f"), *Montage->GetName(),
		Montage->BlendIn.GetBlendTime(), Montage->BlendOut.GetBlendTime(), BlendInTime, BlendOutTime);
	Montage->BlendIn.SetBlendTime(BlendInTime);
	Montage->BlendOut.SetBlendTime(BlendOutTime);
	Montage->BlendIn.SetBlendOption(EAlphaBlendOption::Cubic);
	Montage->BlendOut.SetBlendOption(EAlphaBlendOption::Cubic);
	Montage->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

bool UAscendMeleeEditorLibrary::ConfigureSmoothLocomotion(UAnimBlueprint* Blueprint, float StateBlendTime)
{
#if WITH_EDITOR
	if (!Blueprint || !Blueprint->ParentClass->IsChildOf(UAscendSaberAnimInstance::StaticClass()) || StateBlendTime <= 0.f) { return false; }
	Blueprint->Modify();
	TArray<UEdGraph*> Graphs; Blueprint->GetAllGraphs(Graphs);
	int32 Slots = 0, Stances = 0;
	for (auto* Graph : Graphs)
	{
		Graph->Modify();
		const auto Nodes = Graph->Nodes;
		for (UEdGraphNode* Node : Nodes)
		{
			if (auto* Slot = Cast<UAnimGraphNode_Slot>(Node))
			{
				UE_LOG(LogTemp, Display, TEXT("Saber slot %s source update: %d -> 1"), *Slot->Node.SlotName.ToString(), Slot->Node.bAlwaysUpdateSourcePose);
				Slot->Modify(); Slot->Node.bAlwaysUpdateSourcePose = true; ++Slots;
			}
			if (auto* Transition = Cast<UAnimStateTransitionNode>(Node))
			{
				// Keep airborne state timing and all transition conditions intact.
				if (Graph->GetFName() == TEXT("Main States"))
				{
					Transition->Modify();
					Transition->CrossfadeDuration = FMath::Max(Transition->CrossfadeDuration, StateBlendTime);
					Transition->BlendMode = EAlphaBlendOption::Cubic;
				}
			}
			if (auto* Mix = Cast<UAnimGraphNode_BlendListByBool>(Node))
			{
				// Identify by the actual binding: editor comments may have been cleared.
				auto* Active = Mix->FindPin(TEXT("bActiveValue"));
				bool bCombatStance = false;
				if (Active) for (auto* Link : Active->LinkedTo)
				{
					if (auto* Getter = Cast<UK2Node_VariableGet>(Link->GetOwningNode()))
					{
						bCombatStance |= Getter->VariableReference.GetMemberName() == GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, bSaberCombatPose);
					}
				}
				if (!bCombatStance) { continue; }
				for (const TCHAR* Name : {TEXT("BlendTime_0"), TEXT("BlendTime_1")})
				{
					auto* Pin = Mix->FindPin(Name);
					if (!Pin)
					{
						FString Pins; for (auto* P : Mix->Pins) { Pins += P->PinName.ToString() + TEXT(" "); }
						UE_LOG(LogTemp, Error, TEXT("Saber stance missing %s: %s"), Name, *Pins);
						return false;
					}
					const FName Variable = GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, SaberCombatPoseBlendTime);
					if (Pin->LinkedTo.Num() == 1)
					{
						const auto* Existing = Cast<UK2Node_VariableGet>(Pin->LinkedTo[0]->GetOwningNode());
						if (Existing && Existing->VariableReference.GetMemberName() == Variable) { continue; }
					}
					Pin->BreakAllPinLinks();
					FGraphNodeCreator<UK2Node_VariableGet> Creator(*Graph);
					auto* Getter = Creator.CreateNode(); Getter->VariableReference.SetSelfMember(Variable);
					Getter->NodePosX = Mix->NodePosX - 240; Getter->NodePosY = Mix->NodePosY + 180;
					Creator.Finalize();
					if (!Graph->GetSchema()->TryCreateConnection(Getter->GetValuePin(), Pin)) { return false; }
				}
				++Stances;
			}
		}
	}
	if (!Slots || !Stances) { UE_LOG(LogTemp, Error, TEXT("Saber graph counts slots=%d stances=%d"), Slots, Stances); return false; }
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Blueprint->Status != BS_Error;
#else
	return false;
#endif
}
