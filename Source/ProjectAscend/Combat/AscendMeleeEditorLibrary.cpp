#include "Combat/AscendMeleeEditorLibrary.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Combat/AscendRangedNotify.h"
#include "Combat/AscendImpactFXNotify.h"
#include "Combat/AscendBlinkBehindTargetNotify.h"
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
#include "AnimGraphNode_RigidBody.h"
#include "AnimationGraphSchema.h"
#include "AnimGraphNode_LocalRefPose.h"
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
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/SphylElem.h"
#include "PhysicsAssetUtils.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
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

bool UAscendMeleeEditorLibrary::ExtendAirborneCastHold(UAnimMontage* Montage, float HoldStart, float HoldEnd, float ExtraTime)
{
#if WITH_EDITOR
    if (!Montage || Montage->SlotAnimTracks.Num() != 1 || Montage->CompositeSections.Num() != 1 ||
        Montage->Notifies.Num() != 1 || Montage->Notifies[0].GetTime() <= HoldEnd ||
        !(HoldStart > 0.f && HoldEnd > HoldStart && ExtraTime > 0.f)) return false;
    auto& Segments = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments;
    if (Segments.Num() != 1) return false;
    const FAnimSegment Original = Segments[0];
    if (Original.AnimStartTime != 0.f || Original.AnimPlayRate != 1.f || Original.LoopingCount != 1 ||
        HoldEnd >= Original.AnimEndTime) return false;
    const float ReleaseTime = Montage->Notifies[0].GetTime() + ExtraTime;
    Montage->Modify();
    Segments[0].AnimEndTime = HoldStart;
    FAnimSegment Hold = Original;
    Hold.StartPos = Hold.AnimStartTime = HoldStart;
    Hold.AnimEndTime = HoldEnd;
    Hold.AnimPlayRate = (HoldEnd - HoldStart) / (HoldEnd - HoldStart + ExtraTime);
    Segments.Add(Hold);
    FAnimSegment Recovery = Original;
    Recovery.StartPos = HoldEnd + ExtraTime;
    Recovery.AnimStartTime = HoldEnd;
    Segments.Add(Recovery);
    Montage->SetCompositeLength(Recovery.StartPos + Recovery.GetLength());
    Montage->Notifies[0].Link(Montage, ReleaseTime);
    Montage->PostEditChange();
    Montage->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}

bool UAscendMeleeEditorLibrary::ConfigureBowDrawLoop(UAnimMontage* Montage, UAnimSequence* Loop)
{
#if WITH_EDITOR
    if (!Montage || !Loop || Montage->GetSkeleton() != Loop->GetSkeleton() || Montage->SlotAnimTracks.Num()!=1 ||
        Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num()!=1 || Montage->CompositeSections.Num()!=1) { return false; }
    Montage->Modify();
    auto& Segments = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments;
    const float Start = Montage->GetPlayLength();
    FAnimSegment Hold;
    Hold.SetAnimReference(Loop);
    Hold.StartPos = Start;
    Hold.AnimEndTime = Loop->GetPlayLength();
    Segments.Add(Hold);
    Montage->SetCompositeLength(Start + Hold.GetLength());
    const int32 Section = Montage->AddAnimCompositeSection(TEXT("Hold"), Start);
    if (Section == INDEX_NONE) { return false; }
    Montage->CompositeSections[0].NextSectionName = TEXT("Hold");
    Montage->CompositeSections[Section].NextSectionName = TEXT("Hold");
    Montage->PostEditChange();
    Montage->MarkPackageDirty();
    return true;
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
  for (UEdGraphPin* Pin : Root->Pins) { if (Pin->Direction==EGPD_Input) { Input=Pin; break; } }
  if (!Input) { return false; }
  UEdGraphPin* Previous = Input->LinkedTo.IsEmpty() ? nullptr : Input->LinkedTo[0];
  Blueprint->Modify(); Graph->Modify(); Root->Modify();
  // A newly created animation blueprint has an unconnected output. Give a
  // stationary prop its reference pose as the slot's source pose.
  if (!Previous)
  {
   FGraphNodeCreator<UAnimGraphNode_LocalRefPose> RefCreator(*Graph);
   UAnimGraphNode_LocalRefPose* RefPose=RefCreator.CreateNode();
   RefPose->NodePosX=Root->NodePosX-440; RefPose->NodePosY=Root->NodePosY;
   RefCreator.Finalize();
   for (UEdGraphPin* Pin : RefPose->Pins) { if (Pin->Direction==EGPD_Output) { Previous=Pin; break; } }
   if (!Previous) { return false; }
  }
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

bool UAscendMeleeEditorLibrary::ConfigureChaosTailSimulation(UAnimBlueprint* Blueprint, USkeletalMesh* Mesh,
	UPhysicsAsset* SourcePhysicsAsset, FName TailRoot, int32 TailBoneCount)
{
#if WITH_EDITOR
	if (!Blueprint || !Mesh || !SourcePhysicsAsset || !Blueprint->TargetSkeleton || TailBoneCount < 2 || TailBoneCount > 12 ||
		Mesh->GetSkeleton() != Blueprint->TargetSkeleton || SourcePhysicsAsset->GetPreviewMesh() != Mesh) { return false; }

	const FString Folder = FPackageName::GetLongPackagePath(Mesh->GetOutermost()->GetName());
	const FString AssetName = Mesh->GetName() == TEXT("SK_MuscularHornedGirl_Fighter")
		? FString(TEXT("PA_MuscularHornedGirl_Tail_Chaos"))
		: TEXT("PA_") + Mesh->GetName().RightChop(3) + TEXT("_Tail_Chaos");
	const FString PackagePath = Folder / AssetName;
	const FString ObjectPath = PackagePath + TEXT(".") + AssetName;
	UPhysicsAsset* TailPhysicsAsset = LoadObject<UPhysicsAsset>(nullptr, *ObjectPath);
	if (!TailPhysicsAsset)
	{
		UPackage* Package = CreatePackage(*PackagePath);
		if (!Package) { return false; }
		TailPhysicsAsset = DuplicateObject<UPhysicsAsset>(SourcePhysicsAsset, Package, FName(*AssetName));
		if (!TailPhysicsAsset) { return false; }
		FAssetRegistryModule::AssetCreated(TailPhysicsAsset);
	}

	TailPhysicsAsset->Modify();
	for (USkeletalBodySetup* Body : TailPhysicsAsset->SkeletalBodySetups)
	{
		if (Body) { Body->Modify(); Body->PhysicsType = EPhysicsType::PhysType_Kinematic; }
	}
	const FReferenceSkeleton& RefSkeleton = Mesh->GetRefSkeleton();
	TArray<FName> Chain;
	Chain.Reserve(TailBoneCount);
	Chain.Add(TailRoot);
	for (int32 Index = 1; Index < TailBoneCount; ++Index)
	{
		Chain.Add(FName(*FString::Printf(TEXT("%s_%03d"), *TailRoot.ToString(), Index)));
	}
	for (int32 Index = 0; Index < Chain.Num(); ++Index)
	{
		const int32 BoneIndex = RefSkeleton.FindBoneIndex(Chain[Index]);
		if (BoneIndex == INDEX_NONE) { UE_LOG(LogTemp, Error, TEXT("TailChaos missing expected bone %s"), *Chain[Index].ToString()); return false; }
		const int32 ExpectedParent = Index == 0 ? RefSkeleton.FindBoneIndex(TEXT("pelvis")) : RefSkeleton.FindBoneIndex(Chain[Index - 1]);
		// Some skins parent the first tail segment to root. Its physical anchor is still the moving pelvis.
		const bool bRootBranch = Index == 0 && RefSkeleton.GetParentIndex(BoneIndex) == RefSkeleton.FindBoneIndex(TEXT("root"));
		if (ExpectedParent == INDEX_NONE || (!bRootBranch && RefSkeleton.GetParentIndex(BoneIndex) != ExpectedParent))
		{
			UE_LOG(LogTemp, Error, TEXT("TailChaos parent mismatch bone=%s expected=%s actual=%s"), *Chain[Index].ToString(),
				ExpectedParent != INDEX_NONE ? *RefSkeleton.GetBoneName(ExpectedParent).ToString() : TEXT("<missing>"),
				RefSkeleton.GetParentIndex(BoneIndex) >= 0 ? *RefSkeleton.GetBoneName(RefSkeleton.GetParentIndex(BoneIndex)).ToString() : TEXT("<root>"));
			return false;
		}
	}

	FPhysAssetCreateParams CreateParams;
	int32 ParentBodyIndex = TailPhysicsAsset->FindBodyIndex(TEXT("pelvis"));
	if (ParentBodyIndex == INDEX_NONE)
	{
		ParentBodyIndex = FPhysicsAssetUtils::CreateNewBody(TailPhysicsAsset, TEXT("pelvis"), CreateParams);
		if (ParentBodyIndex == INDEX_NONE) { return false; }
		USkeletalBodySetup* PelvisBody = TailPhysicsAsset->SkeletalBodySetups[ParentBodyIndex];
		PelvisBody->PhysicsType = EPhysicsType::PhysType_Kinematic;
		FKBoxElem& Anchor = PelvisBody->AggGeom.BoxElems.AddDefaulted_GetRef();
		Anchor.X = 18.f; Anchor.Y = 14.f; Anchor.Z = 12.f;
	}

	for (int32 Index = 0; Index < Chain.Num(); ++Index)
	{
		const FName BoneName = Chain[Index];
		int32 BodyIndex = TailPhysicsAsset->FindBodyIndex(BoneName);
		if (BodyIndex == INDEX_NONE)
		{
			BodyIndex = FPhysicsAssetUtils::CreateNewBody(TailPhysicsAsset, BoneName, CreateParams);
			if (BodyIndex == INDEX_NONE) { return false; }
		}
		USkeletalBodySetup* Body = TailPhysicsAsset->SkeletalBodySetups[BodyIndex];
		Body->Modify();
		Body->PhysicsType = EPhysicsType::PhysType_Simulated;
		Body->DefaultInstance.LinearDamping = 2.5f;
		Body->DefaultInstance.AngularDamping = 5.f;
		if (Body->AggGeom.SphylElems.IsEmpty())
		{
			const int32 ThisBoneIndex = RefSkeleton.FindBoneIndex(BoneName);
			FVector SegmentVector(0.f, 0.f, 0.f);
			if (Index + 1 < Chain.Num())
			{
				const int32 ChildBone = RefSkeleton.FindBoneIndex(Chain[Index + 1]);
				SegmentVector = RefSkeleton.GetRefBonePose()[ChildBone].GetTranslation();
			}
			else if (Index > 0)
			{
				const int32 ParentBone = RefSkeleton.FindBoneIndex(Chain[Index - 1]);
				SegmentVector = -RefSkeleton.GetRefBonePose()[ThisBoneIndex].GetTranslation();
				if (SegmentVector.IsNearlyZero()) { SegmentVector = RefSkeleton.GetRefBonePose()[ParentBone].GetTranslation(); }
			}
			float SegmentLength = SegmentVector.Size();
			if (SegmentLength < 4.f) { SegmentLength = 12.f; SegmentVector = FVector(0.f, SegmentLength, 0.f); }
			const FVector Direction = SegmentVector.GetSafeNormal();
			const float Radius = FMath::Clamp(SegmentLength * .22f, 2.5f, 6.f);
			FKSphylElem& Capsule = Body->AggGeom.SphylElems.AddDefaulted_GetRef();
			Capsule.Radius = Radius;
			Capsule.Length = FMath::Max(2.f, SegmentLength - Radius * 2.f);
			Capsule.Center = Direction * SegmentLength * .5f;
			Capsule.Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Direction).Rotator();
		}
		int32 ConstraintIndex = TailPhysicsAsset->FindConstraintIndex(BoneName);
		if (ConstraintIndex == INDEX_NONE)
		{
			ConstraintIndex = FPhysicsAssetUtils::CreateNewConstraint(TailPhysicsAsset, BoneName);
			if (ConstraintIndex == INDEX_NONE) { return false; }
		}
		UPhysicsConstraintTemplate* Constraint = TailPhysicsAsset->ConstraintSetup[ConstraintIndex];
		if (!Constraint) { return false; }
		Constraint->Modify();
		FConstraintInstance& Instance = Constraint->DefaultInstance;
		Instance.ConstraintBone1 = BoneName;
		Instance.ConstraintBone2 = Index == 0 ? TEXT("pelvis") : Chain[Index - 1];
		Instance.SetRefFrame(EConstraintFrame::Frame1, FTransform::Identity);
		const FTransform ChildRef = RefSkeleton.GetBoneAbsoluteTransform(RefSkeleton.FindBoneIndex(BoneName)).GetRelativeTransform(
			RefSkeleton.GetBoneAbsoluteTransform(RefSkeleton.FindBoneIndex(Instance.ConstraintBone2)));
		Instance.SetRefFrame(EConstraintFrame::Frame2, ChildRef);
		Instance.SetLinearXMotion(LCM_Locked); Instance.SetLinearYMotion(LCM_Locked); Instance.SetLinearZMotion(LCM_Locked);
		Instance.SetAngularSwing1Motion(ACM_Limited); Instance.SetAngularSwing1Limit(ACM_Limited, 32.f);
		Instance.SetAngularSwing2Motion(ACM_Limited); Instance.SetAngularSwing2Limit(ACM_Limited, 32.f);
		Instance.SetAngularTwistMotion(ACM_Limited); Instance.SetAngularTwistLimit(ACM_Limited, 22.f);
		Instance.SetAngularDriveMode(EAngularDriveMode::SLERP);
		Instance.SetOrientationDriveSLERP(true);
		Instance.SetAngularVelocityDriveSLERP(true);
		Instance.SetAngularDriveParams(500.f, 60.f, 0.f);
		Instance.SetAngularOrientationTarget(FQuat::Identity);
		Instance.SetAngularVelocityTarget(FVector::ZeroVector);
		Constraint->SetDefaultProfile(Instance);
		TailPhysicsAsset->DisableCollision(BodyIndex, ParentBodyIndex);
		ParentBodyIndex = BodyIndex;
	}
	TailPhysicsAsset->UpdateBodySetupIndexMap();
	TailPhysicsAsset->UpdateBoundsBodiesArray();
	TailPhysicsAsset->InvalidateAllPhysicsMeshes();
	TailPhysicsAsset->PostEditChange();
	TailPhysicsAsset->MarkPackageDirty();

	UEdGraph* AnimGraph = nullptr;
	for (UEdGraph* Graph : Blueprint->UbergraphPages)
	{
		if (Graph && Graph->GetFName() == TEXT("AnimGraph")) { AnimGraph = Graph; break; }
	}
	if (!AnimGraph)
	{
		TArray<UEdGraph*> Graphs; Blueprint->GetAllGraphs(Graphs);
		for (UEdGraph* Graph : Graphs) { if (Graph && Graph->GetFName() == TEXT("AnimGraph")) { AnimGraph = Graph; break; } }
	}
	if (!AnimGraph) { return false; }
	UAnimGraphNode_Root* Root = nullptr;
	UAnimGraphNode_RigidBody* RigidBodyNode = nullptr;
	for (UEdGraphNode* Node : AnimGraph->Nodes)
	{
		if (auto* Candidate = Cast<UAnimGraphNode_Root>(Node)) { Root = Candidate; }
		if (auto* Existing = Cast<UAnimGraphNode_RigidBody>(Node); Existing && Existing->Node.OverridePhysicsAsset == TailPhysicsAsset) { RigidBodyNode = Existing; }
	}
	if (!Root) { UE_LOG(LogTemp, Error, TEXT("TailChaos could not find AnimGraph root")); return false; }
	UEdGraphPin* RootInput = nullptr;
	for (UEdGraphPin* Pin : Root->Pins) { if (Pin && Pin->Direction == EGPD_Input && Pin->PinName == TEXT("Result")) { RootInput = Pin; break; } }
	if (!RootInput) { return false; }
	Blueprint->Modify(); AnimGraph->Modify();
	if (!RigidBodyNode)
	{
		FGraphNodeCreator<UAnimGraphNode_RigidBody> Creator(*AnimGraph);
		RigidBodyNode = Creator.CreateNode();
		RigidBodyNode->NodePosX = Root->NodePosX - 240; RigidBodyNode->NodePosY = Root->NodePosY;
		Creator.Finalize();
	}
	RigidBodyNode->Modify();
	RigidBodyNode->Node.OverridePhysicsAsset = TailPhysicsAsset;
	RigidBodyNode->Node.bDefaultToSkeletalMeshPhysicsAsset = false;
	RigidBodyNode->Node.bUseDefaultAsSimulated = false;
	RigidBodyNode->Node.bTransferBoneVelocities = true;
	// Use world-space motion transfer so actor movement and turns create tail inertia.
	RigidBodyNode->Node.SimulationSpace = ESimulationSpace::WorldSpace;
	RigidBodyNode->Node.SimSpaceSettings.WorldAlpha = 0.65f;
	RigidBodyNode->Node.bOverrideWorldGravity = true;
	RigidBodyNode->Node.OverrideWorldGravity = FVector::ZeroVector;
	UEdGraphPin* RigidInput = nullptr; UEdGraphPin* RigidOutput = nullptr;
	for (UEdGraphPin* Pin : RigidBodyNode->Pins)
	{
		if (!Pin) { continue; }
		if (Pin->PinName == TEXT("ComponentPose") && Pin->Direction == EGPD_Input) { RigidInput = Pin; }
		if (Pin->PinName == TEXT("Pose") && Pin->Direction == EGPD_Output) { RigidOutput = Pin; }
	}
	if (!RigidInput || !RigidOutput) { return false; }
	UEdGraphPin* PreviousOutput = RootInput->LinkedTo.IsEmpty() ? nullptr : RootInput->LinkedTo[0];
	if (PreviousOutput && PreviousOutput->GetOwningNode() == RigidBodyNode) { return true; }
	if (!PreviousOutput && !RigidInput->LinkedTo.IsEmpty()) { PreviousOutput = RigidInput->LinkedTo[0]; }
	if (!PreviousOutput)
	{
		int32 BestX = MIN_int32;
		for (UEdGraphNode* Node : AnimGraph->Nodes)
		{
			if (!Node || Node == Root || Node == RigidBodyNode || Node->NodePosX >= Root->NodePosX) { continue; }
			for (UEdGraphPin* Pin : Node->Pins)
			{
				if (Pin && Pin->Direction == EGPD_Output && Pin->PinType.PinCategory == UAnimationGraphSchema::PC_Struct && Node->NodePosX > BestX)
				{
					BestX = Node->NodePosX; PreviousOutput = Pin;
				}
			}
		}
	}
	if (!PreviousOutput) { UE_LOG(LogTemp, Error, TEXT("TailChaos could not recover the AnimGraph source pose")); return false; }
	const UEdGraphSchema* Schema = AnimGraph->GetSchema();
	if (RigidInput->LinkedTo.IsEmpty() && !Schema->TryCreateConnection(PreviousOutput, RigidInput))
	{
		UE_LOG(LogTemp, Error, TEXT("TailChaos failed source pose connection: %s.%s -> %s.%s"),
			*PreviousOutput->GetOwningNode()->GetName(), *PreviousOutput->PinName.ToString(), *RigidBodyNode->GetName(), *RigidInput->PinName.ToString());
		return false;
	}
	if (!RootInput->LinkedTo.IsEmpty()) { RootInput->BreakAllPinLinks(); }
	if (!Schema->TryCreateConnection(RigidOutput, RootInput))
	{
		UE_LOG(LogTemp, Error, TEXT("TailChaos failed output pose connection: %s.%s -> %s.%s"),
			*RigidBodyNode->GetName(), *RigidOutput->PinName.ToString(), *Root->GetName(), *RootInput->PinName.ToString());
		return false;
	}
	if (RootInput->LinkedTo.IsEmpty() || RigidOutput->LinkedTo.IsEmpty()) { return false; }
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Blueprint->Status != BS_Error;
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
int32 UAscendMeleeEditorLibrary::GetMeleeBlinkNotifyCount(const UAnimMontage* Montage)
{
	int32 Count = 0;
	if (Montage) { for (const FAnimNotifyEvent& Event : Montage->Notifies) { if (Event.Notify && Event.Notify->IsA<UAscendBlinkBehindTargetNotify>()) { ++Count; } } }
	return Count;
}
bool UAscendMeleeEditorLibrary::SetMeleeBlinkTime(UAnimMontage* Montage, float Time, bool bBranchingPoint)
{
#if WITH_EDITOR
	if (!Montage || Time <= 0.f || Time >= Montage->GetPlayLength()) { return false; }
	Montage->Modify();
	Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& Event) { return Event.Notify && Event.Notify->IsA<UAscendBlinkBehindTargetNotify>(); });
	TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage, Tracks);
	if (!Tracks.Contains(TEXT("MeleeReposition"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage, TEXT("MeleeReposition")); }
	UAnimNotify* Notify = UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage, TEXT("MeleeReposition"), Time, UAscendBlinkBehindTargetNotify::StaticClass());
	for (FAnimNotifyEvent& Event : Montage->Notifies)
	{
		if (Event.Notify==Notify) { Event.MontageTickType=bBranchingPoint ? EMontageNotifyTickType::BranchingPoint : EMontageNotifyTickType::Queued; }
	}
	Montage->PostEditChange(); Montage->MarkPackageDirty(); return Notify != nullptr;
#else
	return false;
#endif
}
bool UAscendMeleeEditorLibrary::SetRangedTiming(UAnimMontage* Montage,float ReleaseTime,float ComboOpenTime,float ComboCloseTime,float BlendTime)
{
 return SetRangedComboTiming(Montage,{ReleaseTime},ComboOpenTime,ComboCloseTime,BlendTime);
}
bool UAscendMeleeEditorLibrary::SetRangedComboTiming(UAnimMontage* Montage,const TArray<float>& ReleaseTimes,float ComboOpenTime,float ComboCloseTime,float BlendTime)
{
#if WITH_EDITOR
 if (!Montage || ReleaseTimes.IsEmpty() || ComboCloseTime<=ComboOpenTime || ComboCloseTime>=Montage->GetPlayLength() || BlendTime<=0) { return false; }
 float Previous=0.f;
 for (float Time : ReleaseTimes) { if (Time<=Previous || Time>=ComboOpenTime) { return false; } Previous=Time; }
 Montage->Modify();
 Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E){ return E.Notify && E.Notify->IsA<UAscendRangedNotify>(); });
 TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
 if (!Tracks.Contains(TEXT("RangedCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("RangedCombat")); }
 TArray<float> Times=ReleaseTimes; Times.Add(ComboOpenTime); Times.Add(ComboCloseTime);
 for (int32 Index=0;Index<Times.Num();++Index)
 {
  auto* Notify=Cast<UAscendRangedNotify>(UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage,TEXT("RangedCombat"),Times[Index],UAscendRangedNotify::StaticClass()));
  if (!Notify) { return false; }
  Notify->Event=Index<ReleaseTimes.Num() ? EAscendRangedEvent::Release : (Index==ReleaseTimes.Num() ? EAscendRangedEvent::ComboOpen : EAscendRangedEvent::ComboClose);
  Notify->ShotIndex=Index<ReleaseTimes.Num() ? Index : 0;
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
 if (Montage) { for (const auto& E : Montage->Notifies) { if (const auto* N=Cast<UAscendRangedNotify>(E.Notify)) { auto& Time=Times[static_cast<int32>(N->Event)]; Time=Time<0 ? E.GetTime() : FMath::Min(Time,static_cast<double>(E.GetTime())); } } }
 return Times;
}
TArray<float> UAscendMeleeEditorLibrary::GetRangedReleaseTimes(const UAnimMontage* Montage)
{
 TArray<float> Times;
 if (Montage) { for (const auto& E : Montage->Notifies) { if (const auto* N=Cast<UAscendRangedNotify>(E.Notify); N && N->Event==EAscendRangedEvent::Release) { Times.Add(E.GetTime()); } } }
 Times.Sort(); return Times;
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

TArray<FVector2D> UAscendMeleeEditorLibrary::GetMeleeWindows(const UAnimMontage* Montage)
{
    TArray<FVector2D> Result;
#if WITH_EDITOR
    if (Montage)
        for (const auto& Event : Montage->Notifies)
            if (Cast<UAscendMeleeWindow>(Event.NotifyStateClass))
                Result.Add(FVector2D(Event.GetTime(), Event.GetTime() + Event.GetDuration()));
#endif
    return Result;
}
