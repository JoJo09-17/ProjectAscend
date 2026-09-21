#include "Combat/AscendMeleeEditorLibrary.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Combat/AscendRangedNotify.h"
#include "Combat/AscendImpactFXNotify.h"
#include "NiagaraSystem.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#if WITH_EDITOR
#include "AnimationBlueprintLibrary.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Combat/AscendMeleeWindow.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Animation/BlendSpace.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_StateMachine.h"
#include "AnimationStateMachineGraph.h"
#include "AnimGraphNode_StateResult.h"
#include "K2Node_VariableGet.h"
#include "Combat/AscendSaberAnimInstance.h"
#include "Combat/AscendArcherAnimInstance.h"
#include "UObject/UnrealType.h"
#include "Misc/ScopeExit.h"
#endif

bool UAscendMeleeEditorLibrary::BuildSaberBlendSpace(UBlendSpace* Blend, UAnimSequence* Idle,
	const TArray<UAnimSequence*>& Walk, const TArray<UAnimSequence*>& Run)
{
#if WITH_EDITOR
	if (!Blend || !Idle || Walk.Num() != 9 || Run.Num() != 9) { return false; }
	for (UAnimSequence* Sequence : Walk) { if (!Sequence || Sequence->GetSkeleton() != Idle->GetSkeleton()) { return false; } }
	for (UAnimSequence* Sequence : Run) { if (!Sequence || Sequence->GetSkeleton() != Idle->GetSkeleton()) { return false; } }
	Blend->Modify();
	FBlendParameter& Speed = const_cast<FBlendParameter&>(Blend->GetBlendParameter(0));
	Speed.DisplayName = TEXT("Speed"); Speed.Min = 0; Speed.Max = 600; Speed.GridNum = 3;
	FBlendParameter& Direction = const_cast<FBlendParameter&>(Blend->GetBlendParameter(1));
	Direction.DisplayName = TEXT("Direction"); Direction.Min = -180; Direction.Max = 180; Direction.GridNum = 8; Direction.bWrapInput = true;
	if (auto* Property = FindFProperty<FStructProperty>(Blend->GetClass(), TEXT("InterpolationParam")))
	{
		Property->ContainerPtrToValuePtr<FInterpolationParameter>(Blend, 0)->InterpolationTime = .06f;
		Property->ContainerPtrToValuePtr<FInterpolationParameter>(Blend, 1)->InterpolationTime = 0.f;
	}
	if (auto* Property = FindFProperty<FFloatProperty>(Blend->GetClass(), TEXT("TargetWeightInterpolationSpeedPerSec")))
	{
		Property->SetPropertyValue_InContainer(Blend, 12.f);
	}
	while (Blend->GetNumberOfBlendSamples()) { Blend->DeleteSample(Blend->GetNumberOfBlendSamples() - 1); }
	for (int32 Index = 0; Index < 9; ++Index)
	{
		const float Angle = -180.f + Index * 45.f;
		if (Blend->AddSample(Idle, FVector(0, Angle, 0)) == INDEX_NONE ||
			Blend->AddSample(Walk[Index], FVector(200, Angle, 0)) == INDEX_NONE ||
			Blend->AddSample(Run[Index], FVector(600, Angle, 0)) == INDEX_NONE) { return false; }
	}
	Blend->ValidateSampleData(); Blend->ResampleData(); Blend->PostEditChange(); Blend->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

bool UAscendMeleeEditorLibrary::ScaleAttackRootTranslation(UAnimSequence* Sequence, FVector Scale)
{
#if WITH_EDITOR
	if (!Sequence || !Sequence->GetDataModel() || Scale.ContainsNaN()) { return false; }
	TArray<FTransform> Keys; Sequence->GetDataModel()->GetBoneTrackTransforms(TEXT("root"), Keys);
	if (Keys.Num() < 2) { return false; }
	const FVector Initial = Keys[0].GetTranslation();
	TArray<FVector3f> Positions, Scales; TArray<FQuat4f> Rotations;
	for (const auto& Key : Keys)
	{
		Positions.Add(FVector3f(Initial + (Key.GetTranslation() - Initial) * Scale));
		Scales.Add(FVector3f(Key.GetScale3D())); Rotations.Add(FQuat4f(Key.GetRotation()));
	}
	Sequence->Modify(); auto& Controller = Sequence->GetController();
	Controller.OpenBracket(FText::FromString(TEXT("Scale attack root displacement")), false);
	const bool bSuccess = Controller.SetBoneTrackKeys(TEXT("root"), Positions, Rotations, Scales, false);
	Controller.CloseBracket(false); Sequence->PostEditChange(); Sequence->MarkPackageDirty(); return bSuccess;
#else
	return false;
#endif
}

bool UAscendMeleeEditorLibrary::ReplaceMontageSequence(UAnimMontage* Montage, UAnimSequence* Sequence)
{
#if WITH_EDITOR
	if (!Montage || !Sequence || Montage->GetSkeleton() != Sequence->GetSkeleton()) { return false; }
	int32 Count = 0;
	for (const auto& Track : Montage->SlotAnimTracks) { Count += Track.AnimTrack.AnimSegments.Num(); }
	if (Count != 1) { return false; }
	Montage->Modify();
	for (auto& Track : Montage->SlotAnimTracks)
	{
		for (auto& Segment : Track.AnimTrack.AnimSegments) { Segment.SetAnimReference(Sequence); }
	}
	Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
	return false;
#endif
}

bool UAscendMeleeEditorLibrary::MakeLocomotionInPlace(UAnimSequence* Sequence)
{
#if WITH_EDITOR
	if (!Sequence || !Sequence->GetSkeleton() || !Sequence->GetDataModel()) { return false; }
	const IAnimationDataModel* Model = Sequence->GetDataModel();
	const int32 Frames = Model->GetNumberOfKeys(); if (Frames < 2) { return false; }
	TArray<FTransform> Roots, Pelvis;
	Model->GetBoneTrackTransforms(TEXT("root"), Roots); Model->GetBoneTrackTransforms(TEXT("pelvis"), Pelvis);
	if (Roots.IsEmpty() || Pelvis.IsEmpty()) { return false; }
	const FVector Initial = Roots[0].TransformPosition(Pelvis[0].GetTranslation());
	FVector Travel = Roots.Last().TransformPosition(Pelvis.Last().GetTranslation()) - Initial; Travel.Z = 0;
	const bool bLoop = Sequence->GetName().Contains(TEXT("_Loop_"));
	// Already converted, or a stationary clip with no authored travel.
	if (bLoop && Travel.Size2D() < .5f) { return true; }
	while (Roots.Num() < Frames) { Roots.Add(Roots.Last()); }
	while (Pelvis.Num() < Frames) { Pelvis.Add(Pelvis.Last()); }
	if (Roots.Num() != Frames || Pelvis.Num() != Frames) { return false; }
	TArray<FTransform> NewRoots = Roots;
	for (FTransform& Root : NewRoots)
	{
		FVector Position = Root.GetTranslation(); Position.X = Roots[0].GetTranslation().X; Position.Y = Roots[0].GetTranslation().Y;
		Root.SetTranslation(Position);
	}
	Sequence->Modify();
	IAnimationDataController& Controller = Sequence->GetController();
	Controller.OpenBracket(FText::FromString(TEXT("Remove authored locomotion travel")), false);
	auto Write = [&](FName Name, const TArray<FTransform>& Keys)
	{
		TArray<FVector3f> Positions, Scales; TArray<FQuat4f> Rotations;
		for (const auto& Key : Keys)
		{
			Positions.Add(FVector3f(Key.GetTranslation())); Scales.Add(FVector3f(Key.GetScale3D())); Rotations.Add(FQuat4f(Key.GetRotation()));
		}
		return Controller.SetBoneTrackKeys(Name, Positions, Rotations, Scales, false);
	};
	TArray<FName> Names; Model->GetBoneTrackNames(Names);
	const auto& Skeleton = Sequence->GetSkeleton()->GetReferenceSkeleton();
	const int32 RootIndex = Skeleton.FindBoneIndex(TEXT("root")); bool bSuccess = true;
	for (FName Name : Names)
	{
		const int32 Bone = Skeleton.FindBoneIndex(Name);
		if (Bone == INDEX_NONE || Skeleton.GetParentIndex(Bone) != RootIndex) { continue; }
		// Keep auxiliary IK roots in their neutral frame; foot targets are resynced afterwards.
		if (Name == TEXT("ik_foot_root") || Name == TEXT("ik_hand_root")) { continue; }
		TArray<FTransform> Keys; Model->GetBoneTrackTransforms(Name, Keys);
		if (Keys.IsEmpty()) { continue; }
		while (Keys.Num() < Frames) { Keys.Add(Keys.Last()); }
		if (Keys.Num() != Frames) { bSuccess = false; break; }
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			const FVector Original = Roots[Frame].TransformPosition(Keys[Frame].GetTranslation());
			// Loops preserve periodic horizontal sway. Starts/stops contain acceleration
			// trajectories, so remove their complete horizontal displacement instead.
			FVector Delta = bLoop ? Travel * (float(Frame) / (Frames - 1)) :
				Roots[Frame].TransformPosition(Pelvis[Frame].GetTranslation()) - Initial;
			Delta.Z = 0;
			Keys[Frame].SetTranslation(NewRoots[Frame].InverseTransformPosition(Original - Delta));
		}
		bSuccess &= Write(Name, Keys);
	}
	bSuccess &= Write(TEXT("root"), NewRoots);
	Controller.CloseBracket(false); Sequence->PostEditChange(); Sequence->MarkPackageDirty();
	return bSuccess;
#else
	return false;
#endif
}

bool UAscendMeleeEditorLibrary::SyncFootIKTracks(UAnimSequence* Sequence)
{
#if WITH_EDITOR
	if (!Sequence || !Sequence->GetSkeleton() || !Sequence->GetDataModel()) { return false; }
	const IAnimationDataModel* Model = Sequence->GetDataModel();
	const FReferenceSkeleton& Skeleton = Sequence->GetSkeleton()->GetReferenceSkeleton();
	const int32 Frames = Model->GetNumberOfKeys();
	if (Frames < 1) { return false; }
	const int32 LeftFoot = Skeleton.FindBoneIndex(TEXT("foot_l")), RightFoot = Skeleton.FindBoneIndex(TEXT("foot_r"));
	const int32 LeftIK = Skeleton.FindBoneIndex(TEXT("ik_foot_l")), RightIK = Skeleton.FindBoneIndex(TEXT("ik_foot_r"));
	if (LeftFoot == INDEX_NONE || RightFoot == INDEX_NONE || LeftIK == INDEX_NONE || RightIK == INDEX_NONE) { return false; }
	TArray<TArray<FTransform>> Tracks; Tracks.SetNum(Skeleton.GetNum());
	TArray<FName> TrackNames; Model->GetBoneTrackNames(TrackNames);
	for (FName Name : TrackNames)
	{
		const int32 Bone = Skeleton.FindBoneIndex(Name);
		if (Bone != INDEX_NONE) { Model->GetBoneTrackTransforms(Name, Tracks[Bone]); }
	}
	TArray<FTransform> LeftKeys, RightKeys, ComponentPose; ComponentPose.SetNum(Skeleton.GetNum());
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		for (int32 Bone = 0; Bone < Skeleton.GetNum(); ++Bone)
		{
			const auto& Keys = Tracks[Bone];
			const FTransform Local = Keys.IsEmpty() ? Skeleton.GetRefBonePose()[Bone] : Keys[FMath::Min(Frame, Keys.Num() - 1)];
			const int32 Parent = Skeleton.GetParentIndex(Bone);
			ComponentPose[Bone] = Parent == INDEX_NONE ? Local : Local * ComponentPose[Parent];
		}
		LeftKeys.Add(ComponentPose[LeftFoot].GetRelativeTransform(ComponentPose[Skeleton.GetParentIndex(LeftIK)]));
		RightKeys.Add(ComponentPose[RightFoot].GetRelativeTransform(ComponentPose[Skeleton.GetParentIndex(RightIK)]));
	}
	Sequence->Modify();
	IAnimationDataController& Controller = Sequence->GetController();
	Controller.OpenBracket(FText::FromString(TEXT("Match foot IK targets to animated feet")), false);
	auto Write = [&](FName Name, const TArray<FTransform>& Keys)
	{
		if (!TrackNames.Contains(Name) && !Controller.AddBoneCurve(Name, false)) { return false; }
		TArray<FVector3f> Positions, Scales; TArray<FQuat4f> Rotations;
		for (const auto& Key : Keys)
		{
			Positions.Add(FVector3f(Key.GetTranslation())); Scales.Add(FVector3f(Key.GetScale3D())); Rotations.Add(FQuat4f(Key.GetRotation()));
		}
		return Controller.SetBoneTrackKeys(Name, Positions, Rotations, Scales, false);
	};
	const bool LeftWritten = Write(TEXT("ik_foot_l"), LeftKeys);
	const bool RightWritten = Write(TEXT("ik_foot_r"), RightKeys);
	Controller.CloseBracket(false); Sequence->PostEditChange(); Sequence->MarkPackageDirty();
	return LeftWritten && RightWritten;
#else
	return false;
#endif
}

float UAscendMeleeEditorLibrary::GetAuthoredMovementSpeed(UAnimSequence* Sequence)
{
#if WITH_EDITOR
	if (!Sequence || Sequence->GetPlayLength() <= 0.f || !Sequence->GetDataModel()) { return 0.f; }
	TArray<FTransform> Keys;
	Sequence->GetDataModel()->GetBoneTrackTransforms(TEXT("root"), Keys);
	float Travel = Keys.Num() > 1 ? (Keys.Last().GetTranslation() - Keys[0].GetTranslation()).Size2D() : 0.f;
	if (Travel < 1.f)
	{
		Keys.Reset();
		Sequence->GetDataModel()->GetBoneTrackTransforms(TEXT("pelvis"), Keys);
		Travel = Keys.Num() > 1 ? (Keys.Last().GetTranslation() - Keys[0].GetTranslation()).Size2D() : 0.f;
	}
	return Travel / Sequence->GetPlayLength();
#else
	return 0.f;
#endif
}

bool UAscendMeleeEditorLibrary::ConfigureSaberLocomotion(UAnimBlueprint* Blueprint, UBlendSpace* Blend, UAnimSequence* Idle)
{
	return ConfigureCombatLocomotion(Blueprint, Blend, Idle, EAscendCombatProfileStyle::Saber);
}

bool UAscendMeleeEditorLibrary::ConfigureCombatLocomotion(UAnimBlueprint* Blueprint, UBlendSpace* Blend, UAnimSequence* Idle, EAscendCombatProfileStyle Style)
{
#if WITH_EDITOR
	if (!Blueprint || !Blend || !Idle || Blueprint->TargetSkeleton != Idle->GetSkeleton()) { return false; }
	Blueprint->Modify();
	Blueprint->ParentClass = Style == EAscendCombatProfileStyle::Archer ? UAscendArcherAnimInstance::StaticClass() : UAscendSaberAnimInstance::StaticClass();
	FBlueprintEditorUtils::RefreshAllNodes(Blueprint);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	TArray<UEdGraph*> Graphs; Blueprint->GetAllGraphs(Graphs);
	int32 Players = 0, Idles = 0;
	for (UEdGraph* Graph : Graphs)
	{
		const auto Nodes = Graph->Nodes;
		for (UEdGraphNode* Node : Nodes)
		{
			if (auto* Getter = Cast<UK2Node_VariableGet>(Node); Getter && Getter->VariableReference.GetMemberName() == TEXT("ShouldMove"))
			{
				Getter->VariableReference.SetSelfMember(GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, bSaberShouldMove));
				Getter->ReconstructNode();
			}
			if (auto* Sequence = Cast<UAnimGraphNode_SequencePlayer>(Node); Sequence && Sequence->GetAnimationAsset() &&
				(Sequence->GetAnimationAsset()->GetName() == TEXT("MM_Idle") || Sequence->GetAnimationAsset() == Idle))
			{
				Sequence->SetAnimationAsset(Idle); ++Idles;
			}
			if (auto* Player = Cast<UAnimGraphNode_BlendSpacePlayer>(Node))
			{
				Player->SetAnimationAsset(Blend);
				for (auto& Pin : Player->ShowPinForProperties) { if (Pin.PropertyName == TEXT("Y")) { Pin.bShowPin = true; } }
				Player->ReconstructNode();
				UEdGraphPin* DirectionPin = Player->FindPin(TEXT("Y"));
				if (!DirectionPin) { return false; }
				DirectionPin->BreakAllPinLinks();
				FGraphNodeCreator<UK2Node_VariableGet> Creator(*Graph);
				auto* Getter = Creator.CreateNode();
				Getter->VariableReference.SetSelfMember(GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, SaberMovementDirection));
				Getter->NodePosX = Player->NodePosX - 220; Getter->NodePosY = Player->NodePosY + 100;
				Creator.Finalize();
				if (!Graph->GetSchema()->TryCreateConnection(Getter->GetValuePin(), DirectionPin)) { return false; }
				++Players;
			}
		}
	}
	if (!Players || !Idles) { return false; }
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Blueprint->Status != BS_Error;
#else
	return false;
#endif
}

bool UAscendMeleeEditorLibrary::ConfigureSaberStateVariants(UAnimBlueprint* Blueprint, UBlendSpace* RelaxedBlend, UAnimSequence* RelaxedIdle, UAscendMeleeProfile* Profile)
{
	return ConfigureCombatStateVariants(Blueprint, RelaxedBlend, RelaxedIdle, Profile);
}

bool UAscendMeleeEditorLibrary::ConfigureCombatStateVariants(UAnimBlueprint* Blueprint, UBlendSpace* RelaxedBlend, UAnimSequence* RelaxedIdle, UAscendMeleeProfile* Profile)
{
#if WITH_EDITOR
	if (!Blueprint || !RelaxedBlend || !RelaxedIdle || !Profile || Blueprint->TargetSkeleton != RelaxedIdle->GetSkeleton()) { return false; }
	Blueprint->Modify();
	const FName SlotName = Profile->CombatStyle == EAscendCombatProfileStyle::Archer ? TEXT("ArcherLocomotionSlot") : TEXT("SaberLocomotionSlot");
	const FName GroupName = Profile->CombatStyle == EAscendCombatProfileStyle::Archer ? TEXT("ArcherLocomotionGroup") : TEXT("SaberLocomotionGroup");
	const FName GaitGroup = Profile->CombatStyle == EAscendCombatProfileStyle::Archer ? TEXT("ArcherGait") : TEXT("SaberGait");
	TArray<UEdGraph*> Graphs; Blueprint->GetAllGraphs(Graphs);
	bool bConfigured = false;
	ON_SCOPE_EXIT
	{
		if (!bConfigured)
		{
			for (auto* Graph : Graphs)
			{
				for (UEdGraphNode* Node : Graph->Nodes)
				{
					FString Pins;
					for (auto* Pin : Node->Pins) { Pins += FString::Printf(TEXT(" %s:%s[%d](%d)"), *Pin->PinName.ToString(), *Pin->PinType.PinCategory.ToString(), int32(Pin->Direction), Pin->LinkedTo.Num()); }
					UE_LOG(LogTemp, Warning, TEXT("Combat graph setup: %s %s %s"), *Graph->GetName(), *Node->GetClass()->GetName(), *Pins);
				}
			}
		}
	};
	auto Output = [](UEdGraphNode* Node) -> UEdGraphPin*
	{
		for (auto* Pin : Node->Pins) { if (Pin->Direction == EGPD_Output && Pin->PinType.PinCategory == TEXT("struct")) { return Pin; } }
		return nullptr;
	};
	auto ConnectVariable = [](UEdGraph* Graph, UEdGraphPin* Pin, FName Name) -> bool
	{
		if (!Pin) { return false; }
		if (Pin->LinkedTo.Num() == 1)
		{
			if (auto* Existing = Cast<UK2Node_VariableGet>(Pin->LinkedTo[0]->GetOwningNode()); Existing && Existing->VariableReference.GetMemberName() == Name) { return true; }
		}
		Pin->BreakAllPinLinks();
		FGraphNodeCreator<UK2Node_VariableGet> Creator(*Graph);
		auto* Getter = Creator.CreateNode(); Getter->VariableReference.SetSelfMember(Name);
		Getter->NodePosX = Pin->GetOwningNode()->NodePosX - 240; Getter->NodePosY = Pin->GetOwningNode()->NodePosY + 100;
		Creator.Finalize();
		return Graph->GetSchema()->TryCreateConnection(Getter->GetValuePin(), Pin);
	};
	auto BlendVariants = [&](UEdGraph* Graph, UEdGraphNode* Combat, UEdGraphNode* Relaxed) -> bool
	{
		auto* OriginalOutput = Output(Combat); if (!OriginalOutput) { return false; }
		const auto Consumers = OriginalOutput->LinkedTo; OriginalOutput->BreakAllPinLinks();
		FGraphNodeCreator<UAnimGraphNode_BlendListByBool> Creator(*Graph);
		auto* Mix = Creator.CreateNode(); Mix->NodePosX = Combat->NodePosX + 260; Mix->NodePosY = Combat->NodePosY;
		Mix->NodeComment = TEXT("Relaxed / combat pose"); Creator.Finalize();
		if (!Graph->GetSchema()->TryCreateConnection(OriginalOutput, Mix->FindPin(TEXT("BlendPose_0"))) ||
			!Graph->GetSchema()->TryCreateConnection(Output(Relaxed), Mix->FindPin(TEXT("BlendPose_1"))) ||
			!ConnectVariable(Graph, Mix->FindPin(TEXT("bActiveValue")), GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, bSaberCombatPose))) { return false; }
		for (const TCHAR* Name : {TEXT("BlendTime_0"), TEXT("BlendTime_1")})
		{
			if (auto* Pin = Mix->FindPin(Name)) { Graph->GetSchema()->TrySetDefaultValue(*Pin, TEXT("0.12")); }
		}
		for (auto* Consumer : Consumers) { if (!Graph->GetSchema()->TryCreateConnection(Output(Mix), Consumer)) { return false; } }
		Combat->NodeComment = TEXT("SaberCombatVariant"); Relaxed->NodeComment = TEXT("SaberRelaxedVariant");
		return true;
	};
	int32 Pairs = 0, JumpPlayers = 0, Slots = 0;
	for (UEdGraph* Graph : Graphs)
	{
		Graph->Modify(); const auto Nodes = Graph->Nodes;
		for (UEdGraphNode* Node : Nodes)
		{
			if (Node->NodeComment == TEXT("SaberCombatVariant")) { ++Pairs; continue; }
			if (Node->NodeComment == TEXT("SaberRelaxedVariant")) { continue; }
			if (auto* Getter = Cast<UK2Node_VariableGet>(Node); Getter && Getter->VariableReference.GetMemberName() == TEXT("ShouldMove"))
			{
				const auto Consumers = Getter->GetValuePin()->LinkedTo;
				for (auto* Consumer : Consumers)
				{
					if (!ConnectVariable(Graph, Consumer, GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, bSaberShouldMove))) { return false; }
				}
			}
			if (auto* Player = Cast<UAnimGraphNode_BlendSpacePlayer>(Node))
			{
				FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> Creator(*Graph);
				auto* Relaxed = Creator.CreateNode(); Relaxed->Node = Player->Node; Relaxed->ShowPinForProperties = Player->ShowPinForProperties;
				Relaxed->SetAnimationAsset(RelaxedBlend); Relaxed->NodePosX = Player->NodePosX; Relaxed->NodePosY = Player->NodePosY + 300;
				Player->Node.SetGroupName(GaitGroup); Player->Node.SetGroupMethod(EAnimSyncMethod::SyncGroup);
				Relaxed->Node.SetGroupName(GaitGroup); Relaxed->Node.SetGroupMethod(EAnimSyncMethod::SyncGroup);
				Creator.Finalize();
				for (auto* Pin : Player->Pins)
				{
					if (Pin->Direction != EGPD_Input) { continue; }
					if (auto* NewPin = Relaxed->FindPin(Pin->PinName))
					{
						NewPin->DefaultValue = Pin->DefaultValue;
						for (auto* Link : Pin->LinkedTo) { if (!Graph->GetSchema()->TryCreateConnection(Link, NewPin)) { return false; } }
					}
				}
				if (!BlendVariants(Graph, Player, Relaxed)) { return false; } ++Pairs;
			}
			if (auto* Player = Cast<UAnimGraphNode_SequencePlayer>(Node))
			{
				if (Graph->GetFName() == TEXT("Idle") && Player->GetAnimationAsset())
				{
					FGraphNodeCreator<UAnimGraphNode_SequencePlayer> Creator(*Graph);
					auto* Relaxed = Creator.CreateNode(); Relaxed->Node = Player->Node; Relaxed->SetAnimationAsset(RelaxedIdle);
					Relaxed->NodePosX = Player->NodePosX; Relaxed->NodePosY = Player->NodePosY + 250; Creator.Finalize();
					if (!BlendVariants(Graph, Player, Relaxed)) { return false; } ++Pairs;
				}
				FName Variable;
				if (Graph->GetFName() == TEXT("Jump"))
				{
					Variable = GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, SaberJumpStart); Player->SetAnimationAsset(Profile->RelaxedMovement.JumpStart);
				}
				if (Graph->GetFName() == TEXT("Fall Loop"))
				{
					Variable = GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, SaberJumpLoop); Player->SetAnimationAsset(Profile->RelaxedMovement.JumpLoop);
				}
				if (Graph->GetFName() == TEXT("Land"))
				{
					Variable = GET_MEMBER_NAME_CHECKED(UAscendSaberAnimInstance, SaberJumpEnd); Player->SetAnimationAsset(Profile->RelaxedMovement.JumpEnd);
					Output(Player)->BreakAllPinLinks();
					for (UEdGraphNode* Candidate : Nodes)
					{
						if (auto* Result = Cast<UAnimGraphNode_StateResult>(Candidate))
						{
							auto* Input = Result->FindPin(TEXT("Result")); if (!Input) { return false; }
							Input->BreakAllPinLinks();
							if (!Graph->GetSchema()->TryCreateConnection(Output(Player), Input)) { return false; }
						}
					}
				}
				if (!Variable.IsNone())
				{
					for (auto& Pin : Player->ShowPinForProperties) { if (Pin.PropertyName == TEXT("Sequence")) { Pin.bShowPin = true; } }
					Player->ReconstructNode();
					if (!ConnectVariable(Graph, Player->FindPin(TEXT("Sequence")), Variable)) { return false; } ++JumpPlayers;
				}
			}
			if (auto* StateMachine = Cast<UAnimGraphNode_StateMachine>(Node); StateMachine && Graph->GetFName() == TEXT("AnimGraph") &&
				StateMachine->EditorStateMachineGraph && StateMachine->EditorStateMachineGraph->GetFName() == TEXT("Main States"))
			{
				bool bAlreadyAdded = false;
				for (UEdGraphNode* Existing : Nodes) { if (auto* Slot = Cast<UAnimGraphNode_Slot>(Existing); Slot && Slot->Node.SlotName == SlotName) { bAlreadyAdded = true; } }
				if (bAlreadyAdded) { ++Slots; continue; }
				auto* Pose = Output(StateMachine); if (!Pose) { return false; }
				const auto Consumers = Pose->LinkedTo; Pose->BreakAllPinLinks();
				FGraphNodeCreator<UAnimGraphNode_Slot> Creator(*Graph);
				auto* Slot = Creator.CreateNode(); Slot->Node.SlotName = SlotName;
				Slot->NodePosX = StateMachine->NodePosX + 220; Slot->NodePosY = StateMachine->NodePosY; Creator.Finalize();
				if (!Graph->GetSchema()->TryCreateConnection(Pose, Slot->FindPin(TEXT("Source")))) { return false; }
				for (auto* Consumer : Consumers) { if (!Graph->GetSchema()->TryCreateConnection(Output(Slot), Consumer)) { return false; } }
				++Slots;
			}
		}
		if (Graph->GetFName() == TEXT("Land"))
		{
			for (UEdGraphNode* Node : Nodes)
			{
				if (Node->GetClass()->GetFName() == TEXT("AnimGraphNode_ApplyAdditive") || Node->GetClass()->GetFName() == TEXT("AnimGraphNode_UseCachedPose"))
				{
					FBlueprintEditorUtils::RemoveNode(Blueprint, Node, true);
				}
			}
		}
	}
	if (!Pairs || JumpPlayers < 3 || !Slots) { return false; }
	Blueprint->TargetSkeleton->Modify();
	Blueprint->TargetSkeleton->SetSlotGroupName(SlotName, GroupName);
	Blueprint->TargetSkeleton->MarkPackageDirty();
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint); Blueprint->MarkPackageDirty();
	bConfigured = Blueprint->Status != BS_Error;
	return bConfigured;
#else
	return false;
#endif
}

TArray<FAscendWeaponAttachment> UAscendMeleeEditorLibrary::GetPreviewWeaponAttachments(USkeletalMesh* Mesh)
{
	TArray<FAscendWeaponAttachment> Result;
#if WITH_EDITOR
	if (!Mesh || !Mesh->GetSkeleton()) { return Result; }
	auto Read = [&](const FPreviewAssetAttachContainer& Container)
	{
		for (int32 Index = 0; Index < Container.Num(); ++Index)
		{
			const auto& Pair = Container[Index];
			FAscendWeaponAttachment Item;
			Item.StaticMesh = Cast<UStaticMesh>(Pair.GetAttachedObject());
			Item.SkeletalMesh = Cast<USkeletalMesh>(Pair.GetAttachedObject());
			Item.Bone = Pair.AttachedTo;
			if (const USkeletalMeshSocket* Socket = Mesh->FindSocket(Pair.AttachedTo))
			{
				Item.Bone = Socket->BoneName;
				Item.Offset = FTransform(Socket->RelativeRotation, Socket->RelativeLocation, Socket->RelativeScale);
			}
			if (Item.StaticMesh || Item.SkeletalMesh) { Result.Add(Item); }
		}
	};
	Read(Mesh->GetSkeleton()->PreviewAttachedAssetContainer);
	Read(Mesh->GetPreviewAttachedAssetContainer());
#endif
	return Result;
}

bool UAscendMeleeEditorLibrary::EnsureMontageSlot(UAnimBlueprint* Blueprint,FName SlotName)
{
#if WITH_EDITOR
 if (!Blueprint || !Blueprint->TargetSkeleton) { return false; }
 TArray<UEdGraph*> Graphs;
 Blueprint->GetAllGraphs(Graphs);
 for (UEdGraph* Graph : Graphs)
 {
  if (Graph->GetFName()!=TEXT("AnimGraph")) { continue; }
  UAnimGraphNode_Root* Root = nullptr;
  for (UEdGraphNode* Node : Graph->Nodes)
  {
   if (auto* Slot=Cast<UAnimGraphNode_Slot>(Node); Slot && Slot->Node.SlotName==SlotName) { return true; }
   if (auto* Candidate=Cast<UAnimGraphNode_Root>(Node)) { Root=Candidate; }
  }
  if (!Root) { continue; }
  UEdGraphPin* Input = nullptr;
  for (UEdGraphPin* Pin : Root->Pins) { if (Pin->Direction==EGPD_Input && Pin->LinkedTo.Num()) { Input=Pin; break; } }
  if (!Input) { return false; }
  UEdGraphPin* Previous = Input->LinkedTo[0];
  Blueprint->Modify(); Graph->Modify(); Root->Modify();
  FGraphNodeCreator<UAnimGraphNode_Slot> Creator(*Graph);
  UAnimGraphNode_Slot* Slot=Creator.CreateNode();
  Slot->Node.SlotName=SlotName; Slot->NodePosX=Root->NodePosX-220; Slot->NodePosY=Root->NodePosY;
  Creator.Finalize();
  UEdGraphPin* SlotInput=nullptr; UEdGraphPin* SlotOutput=nullptr;
  for (UEdGraphPin* Pin : Slot->Pins) { if (Pin->Direction==EGPD_Input) { SlotInput=Pin; } else { SlotOutput=Pin; } }
  if (!SlotInput || !SlotOutput) { return false; }
  Input->BreakAllPinLinks();
  const UEdGraphSchema* Schema=Graph->GetSchema();
  if (!Schema->TryCreateConnection(Previous,SlotInput) || !Schema->TryCreateConnection(SlotOutput,Input)) { return false; }
  Blueprint->TargetSkeleton->RegisterSlotNode(SlotName);
  Blueprint->TargetSkeleton->MarkPackageDirty();
  FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
  FKismetEditorUtilities::CompileBlueprint(Blueprint);
  Blueprint->MarkPackageDirty();
  return true;
 }
 return false;
#else
 return false;
#endif
}
bool UAscendMeleeEditorLibrary::SetMontageSlot(UAnimMontage* Montage,FName SlotName)
{
 if (!Montage || SlotName.IsNone()) { return false; }
#if WITH_EDITOR
 Montage->Modify();
 for (auto& Track : Montage->SlotAnimTracks) { Track.SlotName=SlotName; }
 if (Montage->GetSkeleton()) { Montage->GetSkeleton()->RegisterSlotNode(SlotName); Montage->GetSkeleton()->MarkPackageDirty(); }
 Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
 return false;
#endif
}
FName UAscendMeleeEditorLibrary::GetMontageSlot(const UAnimMontage* Montage)
{ return Montage && Montage->SlotAnimTracks.Num() ? Montage->SlotAnimTracks[0].SlotName : NAME_None; }
int32 UAscendMeleeEditorLibrary::GetMeleeWindowCount(const UAnimMontage* Montage)
{
 int32 Count=0;
#if WITH_EDITOR
 if (Montage) { for (const auto& Event : Montage->Notifies) { if (Event.NotifyStateClass && Event.NotifyStateClass->IsA<UAscendMeleeWindow>() && Event.GetDuration()>0) { ++Count; } } }
#endif
 return Count;
}
bool UAscendMeleeEditorLibrary::SetMeleeWindow(UAnimMontage* Montage,float StartTime,float Duration)
{
#if WITH_EDITOR
 if (!Montage || StartTime<0 || Duration<=0 || StartTime+Duration>Montage->GetPlayLength()) { return false; }
 Montage->Modify();
 Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E){ return E.NotifyStateClass && E.NotifyStateClass->IsA<UAscendMeleeWindow>(); });
 TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
 if (!Tracks.Contains(TEXT("MeleeCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("MeleeCombat")); }
 auto* State=UAnimationBlueprintLibrary::AddAnimationNotifyStateEvent(Montage,TEXT("MeleeCombat"),StartTime,Duration,UAscendMeleeWindow::StaticClass());
 Montage->PostEditChange(); Montage->MarkPackageDirty(); return State!=nullptr;
#else
 return false;
#endif
}
bool UAscendMeleeEditorLibrary::SetRangedTiming(UAnimMontage* Montage,float ReleaseTime,float ComboOpenTime,float ComboCloseTime,float BlendTime)
{
#if WITH_EDITOR
 if (!Montage || ReleaseTime<=0 || ComboOpenTime<=ReleaseTime || ComboCloseTime<=ComboOpenTime || ComboCloseTime>=Montage->GetPlayLength() || BlendTime<=0) { return false; }
 Montage->Modify();
 Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E){ return E.Notify && E.Notify->IsA<UAscendRangedNotify>(); });
 TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
 if (!Tracks.Contains(TEXT("RangedCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("RangedCombat")); }
 const float Times[]={ReleaseTime,ComboOpenTime,ComboCloseTime};
 for (int32 Index=0;Index<3;++Index)
 {
  auto* Notify=Cast<UAscendRangedNotify>(UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage,TEXT("RangedCombat"),Times[Index],UAscendRangedNotify::StaticClass()));
  if (!Notify) { return false; } Notify->Event=static_cast<EAscendRangedEvent>(Index);
 }
 Montage->BlendIn.SetBlendTime(BlendTime); Montage->BlendOut.SetBlendTime(BlendTime);
 Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
 return false;
#endif
}
FVector UAscendMeleeEditorLibrary::GetRangedTiming(const UAnimMontage* Montage)
{
 FVector Times(-1,-1,-1);
 if (Montage) { for (const auto& E : Montage->Notifies) { if (const auto* N=Cast<UAscendRangedNotify>(E.Notify)) { Times[static_cast<int32>(N->Event)]=E.GetTime(); } } }
 return Times;
}
bool UAscendMeleeEditorLibrary::SetRangedReleaseTime(UAnimMontage* Montage,float Time)
{
#if WITH_EDITOR
 if (!Montage || Time<=0 || Time>=Montage->GetPlayLength()) { return false; }
 Montage->Modify();
 Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E){ return E.Notify && E.Notify->IsA<UAscendRangedNotify>(); });
 TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
 if (!Tracks.Contains(TEXT("RangedCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("RangedCombat")); }
 auto* N=Cast<UAscendRangedNotify>(UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage,TEXT("RangedCombat"),Time,UAscendRangedNotify::StaticClass()));
 if (!N) { return false; } N->Event=EAscendRangedEvent::Release;
 Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
 return false;
#endif
}
bool UAscendMeleeEditorLibrary::SetImpactFXTiming(UAnimMontage* Montage,float VFXTime,float DecalTime)
{
#if WITH_EDITOR
 if (!Montage || VFXTime<=0 || DecalTime<=0 || FMath::Max(VFXTime,DecalTime)>=Montage->GetPlayLength()) { return false; }
 Montage->Modify();
 Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E){ return E.Notify && E.Notify->IsA<UAscendImpactFXNotify>(); });
 TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
 if (!Tracks.Contains(TEXT("ImpactFX"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("ImpactFX")); }
 for (int32 Index=0;Index<2;++Index)
 {
  auto* N=Cast<UAscendImpactFXNotify>(UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage,TEXT("ImpactFX"),Index==0?VFXTime:DecalTime,UAscendImpactFXNotify::StaticClass()));
  if (!N) { return false; } N->bSpawnVFX=Index==0; N->bSpawnDecal=Index==1;
 }
 Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
 return false;
#endif
}
bool UAscendMeleeEditorLibrary::BakePelvisRootMotion(UAnimSequence* Sequence)
{
#if WITH_EDITOR
 if (!Sequence || !Sequence->GetSkeleton()) { return false; }
 const IAnimationDataModel* Model=Sequence->GetDataModel();
 TArray<FTransform> Roots,Pelvis;
 Model->GetBoneTrackTransforms(TEXT("root"),Roots); Model->GetBoneTrackTransforms(TEXT("pelvis"),Pelvis);
 if (Roots.IsEmpty() || Pelvis.Num()<2) { return false; }
 for (const FTransform& Root : Roots) { if (!Root.GetTranslation().Equals(Roots[0].GetTranslation(),.01f)) { return true; } }
 while (Roots.Num()<Pelvis.Num()) { Roots.Add(Roots[0]); }
 if (Roots.Num()!=Pelvis.Num()) { return false; }
 FVector Initial=Roots[0].TransformPosition(Pelvis[0].GetTranslation()); Initial.Z=0;
 TArray<FTransform> NewRoots=Roots;
 for (int32 I=0;I<Roots.Num();++I) { FVector Delta=Roots[I].TransformPosition(Pelvis[I].GetTranslation())-Initial; Delta.Z=0; NewRoots[I].AddToTranslation(Delta); }
 IAnimationDataController& Controller=Sequence->GetController();
 Controller.OpenBracket(FText::FromString(TEXT("Bake horizontal pelvis motion to root")),false);
 auto WriteTrack=[&](FName Name,const TArray<FTransform>& Keys)
 {
  TArray<FVector3f> Positions,Scales; TArray<FQuat4f> Rotations;
  for (const auto& Key : Keys) { Positions.Add(FVector3f(Key.GetTranslation())); Scales.Add(FVector3f(Key.GetScale3D())); Rotations.Add(FQuat4f(Key.GetRotation())); }
  return Controller.SetBoneTrackKeys(Name,Positions,Rotations,Scales,false);
 };
 TArray<FName> Names; Model->GetBoneTrackNames(Names);
 const FReferenceSkeleton& Skeleton=Sequence->GetSkeleton()->GetReferenceSkeleton();
 const int32 RootIndex=Skeleton.FindBoneIndex(TEXT("root")); bool Success=true;
 for (FName Name : Names)
 {
  const int32 Bone=Skeleton.FindBoneIndex(Name);
  if (Bone==INDEX_NONE || Skeleton.GetParentIndex(Bone)!=RootIndex) { continue; }
  TArray<FTransform> Keys; Model->GetBoneTrackTransforms(Name,Keys); if (Keys.IsEmpty()) { continue; }
  while (Keys.Num()<Roots.Num()) { Keys.Add(Keys[0]); }
  if (Keys.Num()!=Roots.Num()) { Success=false; break; }
  for (int32 I=0;I<Keys.Num();++I) { const FVector Original=Roots[I].TransformPosition(Keys[I].GetTranslation()); Keys[I].SetTranslation(NewRoots[I].InverseTransformPosition(Original-Initial)); }
  Success &= WriteTrack(Name,Keys);
 }
 Success &= WriteTrack(TEXT("root"),NewRoots); Controller.CloseBracket(false);
 Sequence->bEnableRootMotion=true; Sequence->bForceRootLock=true; Sequence->RootMotionRootLock=ERootMotionRootLock::AnimFirstFrame;
 Sequence->PostEditChange(); Sequence->MarkPackageDirty(); return Success;
#else
 return false;
#endif
}
bool UAscendMeleeEditorLibrary::EnsureNiagaraDirectionParameter(UNiagaraSystem* System,FName Name)
{
#if WITH_EDITOR
 if (!System || !Name.ToString().StartsWith(TEXT("User."))) { return false; }
 System->Modify(); FNiagaraVariable Variable(FNiagaraTypeDefinition::GetVec3Def(),Name);
 System->GetExposedParameters().AddParameter(Variable);
 System->GetExposedParameters().SetParameterValue(FVector3f(1,0,0),Variable);
 System->PostEditChange(); System->MarkPackageDirty(); return true;
#else
 return false;
#endif
}
TArray<FName> UAscendMeleeEditorLibrary::GetNiagaraUserParameterNames(UNiagaraSystem* System)
{
 TArray<FName> Names;
 if (System) { for (const auto& Variable : System->GetExposedParameters().ReadParameterVariables()) { Names.Add(Variable.GetName()); } }
 return Names;
}
