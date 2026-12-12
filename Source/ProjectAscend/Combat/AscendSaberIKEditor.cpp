#include "Combat/AscendMeleeEditorLibrary.h"
#if WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraRibbonRendererProperties.h"
#endif

bool UAscendMeleeEditorLibrary::SyncHandIKTracks(UAnimSequence* Sequence)
{
#if WITH_EDITOR
    if (!Sequence || !Sequence->GetSkeleton() || !Sequence->GetDataModel()) return false;
    const auto* Model = Sequence->GetDataModel();
    const auto& Skeleton = Sequence->GetSkeleton()->GetReferenceSkeleton();
    const int32 Count = Model->GetNumberOfKeys();
    const FName Targets[] = {TEXT("ik_hand_gun"), TEXT("ik_hand_r"), TEXT("ik_hand_l")};
    const FName Sources[] = {TEXT("hand_r"), TEXT("hand_r"), TEXT("hand_l")};
    int32 TargetIndices[3], SourceIndices[3];
    for (int32 I=0; I<3; ++I)
    {
        TargetIndices[I]=Skeleton.FindBoneIndex(Targets[I]); SourceIndices[I]=Skeleton.FindBoneIndex(Sources[I]);
        if (TargetIndices[I]==INDEX_NONE || SourceIndices[I]==INDEX_NONE) return false;
    }
    if (Count<1) return false;
    TArray<FName> Names; Model->GetBoneTrackNames(Names);
    TArray<TArray<FTransform>> Tracks; Tracks.SetNum(Skeleton.GetNum());
    for (FName Name:Names)
    {
        const int32 Index=Skeleton.FindBoneIndex(Name);
        if (Index!=INDEX_NONE) Model->GetBoneTrackTransforms(Name,Tracks[Index]);
    }
    TArray<FTransform> Keys[3], Pose; Pose.SetNum(Skeleton.GetNum());
    for (int32 Frame=0; Frame<Count; ++Frame)
    {
        for (int32 Bone=0; Bone<Skeleton.GetNum(); ++Bone)
        {
            const auto& Track=Tracks[Bone];
            const FTransform Local=Track.IsEmpty()?Skeleton.GetRefBonePose()[Bone]:Track[FMath::Min(Frame,Track.Num()-1)];
            const int32 Parent=Skeleton.GetParentIndex(Bone);
            Pose[Bone]=Parent==INDEX_NONE?Local:Local*Pose[Parent];
        }
        // Resolve all desired component-space targets first. Hand IK is parented
        // under ik_hand_gun, so using its OLD pose would apply the movement twice.
        for (int32 I=0; I<3; ++I) Pose[TargetIndices[I]]=Pose[SourceIndices[I]];
        for (int32 I=0; I<3; ++I)
        {
            const int32 Parent=Skeleton.GetParentIndex(TargetIndices[I]);
            Keys[I].Add(Parent==INDEX_NONE?Pose[TargetIndices[I]]:Pose[TargetIndices[I]].GetRelativeTransform(Pose[Parent]));
        }
    }
    Sequence->Modify(); auto& Controller=Sequence->GetController();
    Controller.OpenBracket(FText::FromString(TEXT("Sync hand IK to animated hands")),false);
    bool Success=true;
    for (int32 I=0; I<3; ++I)
    {
        if (!Names.Contains(Targets[I]) && !Controller.AddBoneCurve(Targets[I],false)) {Success=false;continue;}
        TArray<FVector3f> Positions,Scales; TArray<FQuat4f> Rotations;
        for (const auto& Key:Keys[I])
        {Positions.Add(FVector3f(Key.GetTranslation())); Scales.Add(FVector3f(Key.GetScale3D())); Rotations.Add(FQuat4f(Key.GetRotation()));}
        Success &= Controller.SetBoneTrackKeys(Targets[I],Positions,Rotations,Scales,false);
    }
    Controller.CloseBracket(false); Sequence->PostEditChange(); Sequence->MarkPackageDirty();
    return Success;
#else
    return false;
#endif
}

int32 UAscendMeleeEditorLibrary::FixBladeRibbonFacing(UNiagaraSystem* System)
{
#if WITH_EDITOR
    if (!System) return 0;
    int32 Count=0;
    for (auto& Handle:System->GetEmitterHandles())
    {
        if (auto* Data=Handle.GetEmitterData())
        {
            for (UNiagaraRendererProperties* Renderer:Data->GetRenderers())
            {
                if (auto* Ribbon=Cast<UNiagaraRibbonRendererProperties>(Renderer))
                {
                    Ribbon->Modify(); Ribbon->FacingMode=ENiagaraRibbonFacingMode::CustomSideVector;
                    Ribbon->PostEditChange(); ++Count;
                }
            }
        }
    }
    if (Count) {System->RequestCompile(false); System->WaitForCompilationComplete(); System->MarkPackageDirty();}
    return Count;
#else
    return 0;
#endif
}
