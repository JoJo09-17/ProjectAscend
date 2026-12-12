#include "Combat/AscendMeleeEditorLibrary.h"
#include "Combat/AscendSaberAnimInstance.h"
#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "K2Node_VariableGet.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#endif

bool UAscendMeleeEditorLibrary::ConfigureSprintLocomotion(UAnimBlueprint* Blueprint)
{
#if WITH_EDITOR
	if (!Blueprint || !Blueprint->ParentClass->IsChildOf(UAscendSaberAnimInstance::StaticClass())) { return false; }
	Blueprint->Modify();
	TArray<UEdGraph*> Graphs; Blueprint->GetAllGraphs(Graphs);
	int32 Count = 0;
	for (auto* Graph : Graphs)
	{
		const auto Nodes = Graph->Nodes;
		for (UEdGraphNode* Node : Nodes)
		{
			auto* Player = Cast<UAnimGraphNode_BlendSpacePlayer>(Node);
			if (!Player) { continue; }
			for (auto& Property : Player->ShowPinForProperties)
			{
				if (Property.PropertyName == TEXT("PlayRate")) { Property.bShowPin = true; }
			}
			Player->ReconstructNode();
			auto* Pin = Player->FindPin(TEXT("PlayRate"));
			if (!Pin) { return false; }
			const FName Variable = GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, SaberLocomotionPlayRate);
			++Count;
			if (Pin->LinkedTo.Num() == 1)
			{
				const auto* Existing = Cast<UK2Node_VariableGet>(Pin->LinkedTo[0]->GetOwningNode());
				if (Existing && Existing->VariableReference.GetMemberName() == Variable) { continue; }
			}
			Pin->BreakAllPinLinks();
			FGraphNodeCreator<UK2Node_VariableGet> Creator(*Graph);
			auto* Getter = Creator.CreateNode(); Getter->VariableReference.SetSelfMember(Variable);
			Getter->NodePosX = Player->NodePosX - 250; Getter->NodePosY = Player->NodePosY + 170;
			Creator.Finalize();
			if (!Graph->GetSchema()->TryCreateConnection(Getter->GetValuePin(), Pin)) { return false; }
		}
	}
	if (!Count) { return false; }
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Blueprint->Status != BS_Error;
#else
	return false;
#endif
}
