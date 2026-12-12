#include "Combat/AscendMeleeEditorLibrary.h"
#include "Combat/AscendFighterSkillWindow.h"
#include "Combat/AscendSkillTransitionNotify.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#if WITH_EDITOR
#include "AnimationBlueprintLibrary.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#endif

bool UAscendMeleeEditorLibrary::RestoreAuthoredRootMotion(UAnimSequence* Sequence,UAnimSequence* Source)
{
#if WITH_EDITOR
    if (!Sequence || !Source || !Sequence->GetSkeleton() || !Sequence->GetDataModel() || !Source->GetDataModel() ||
        !FMath::IsNearlyEqual(Sequence->GetPlayLength(),Source->GetPlayLength(),.001f)) { return false; }
    const auto* Model=Sequence->GetDataModel(); const auto* SourceModel=Source->GetDataModel();
    const auto& Skeleton=Sequence->GetSkeleton()->GetReferenceSkeleton();
    const int32 Root=Skeleton.FindBoneIndex(TEXT("root")),Count=Model->GetNumberOfKeys();
    if (Root==INDEX_NONE || !Model->IsValidBoneTrackName(TEXT("root")) || !SourceModel->IsValidBoneTrackName(TEXT("root"))) { return false; }
    TArray<FTransform> OldRoots,NewRoots;
    for (int32 I=0;I<Count;++I)
    {
        OldRoots.Add(Model->EvaluateBoneTrackTransform(TEXT("root"),FFrameTime(I),EAnimInterpolationType::Linear));
        const double SourceFrame=I*SourceModel->GetFrameRate().AsDecimal()/Model->GetFrameRate().AsDecimal();
        NewRoots.Add(SourceModel->EvaluateBoneTrackTransform(TEXT("root"),FFrameTime::FromDecimal(SourceFrame),EAnimInterpolationType::Linear));
    }
    TArray<FName> Names;Model->GetBoneTrackNames(Names);
    Sequence->Modify();auto& Controller=Sequence->GetController();
    Controller.OpenBracket(FText::FromString(TEXT("Restore authored root trajectory after retarget")),false);
    auto Write=[&](FName Name,const TArray<FTransform>& Keys)
    {
        TArray<FVector3f> P,S;TArray<FQuat4f> Q;
        for (const auto& Key:Keys) { P.Add(FVector3f(Key.GetTranslation()));Q.Add(FQuat4f(Key.GetRotation()));S.Add(FVector3f(Key.GetScale3D())); }
        return Controller.SetBoneTrackKeys(Name,P,Q,S,false);
    };
    bool Success=true;
    for (FName Name:Names)
    {
        const int32 Bone=Skeleton.FindBoneIndex(Name);
        if (Bone==INDEX_NONE || Skeleton.GetParentIndex(Bone)!=Root) { continue; }
        TArray<FTransform> Keys;
        for (int32 I=0;I<Count;++I)
        {
            const FTransform CS=Model->EvaluateBoneTrackTransform(Name,FFrameTime(I),EAnimInterpolationType::Linear)*OldRoots[I];
            Keys.Add(CS.GetRelativeTransform(NewRoots[I]));
        }
        Success &= Write(Name,Keys);
    }
    Success &= Write(TEXT("root"),NewRoots);
    Controller.NotifyPopulated();Controller.CloseBracket(false);
    Sequence->PostEditChange();Sequence->MarkPackageDirty();
    return Success && SyncFootIKTracks(Sequence);
#else
    return false;
#endif
}

bool UAscendMeleeEditorLibrary::SetSkillTransitionTime(UAnimMontage* Montage,float Time)
{
#if WITH_EDITOR
    if (!Montage || Time<=0 || Time>=Montage->GetPlayLength()) { return false; }
    Montage->Modify();
    Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E){ return E.Notify && E.Notify->IsA<UAscendSkillTransitionNotify>(); });
    TArray<FName> Tracks;UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
    if (!Tracks.Contains(TEXT("MeleeCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("MeleeCombat")); }
    if (!UAnimationBlueprintLibrary::AddAnimationNotifyEvent(Montage,TEXT("MeleeCombat"),Time,UAscendSkillTransitionNotify::StaticClass())) { return false; }
    Montage->BlendOutTriggerTime=0.f; // Never auto-blend before a short entry's transition notify.
    Montage->PostEditChange();Montage->MarkPackageDirty();return true;
#else
    return false;
#endif
}

bool UAscendMeleeEditorLibrary::SetFighterSkillWindows(UAnimMontage* Montage,const TArray<FVector2D>& Windows)
{
#if WITH_EDITOR
    if (!Montage || Windows.IsEmpty()) { return false; }
    double LastEnd=-1;
    for (const FVector2D& Window:Windows)
    {
        if (Window.X<0 || Window.Y<=0 || Window.X<=LastEnd || Window.X+Window.Y>=Montage->GetPlayLength()) { return false; }
        LastEnd=Window.X+Window.Y;
    }
    Montage->Modify();
    Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& E){return E.NotifyStateClass && E.NotifyStateClass->IsA<UAscendMeleeWindow>();});
    TArray<FName> Tracks; UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
    if (!Tracks.Contains(TEXT("MeleeCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("MeleeCombat")); }
    for (const FVector2D& Window:Windows)
    {
        if (!UAnimationBlueprintLibrary::AddAnimationNotifyStateEvent(Montage,TEXT("MeleeCombat"),Window.X,Window.Y,UAscendFighterSkillWindow::StaticClass())) { return false; }
    }
    Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
    return false;
#endif
}

bool UAscendMeleeEditorLibrary::RefineFighterSkillFootIK(UAnimSequence* Sequence,int32 SampleRate)
{
#if WITH_EDITOR
    if (!Sequence || !Sequence->GetDataModel() || SampleRate<30 || SampleRate>240) { return false; }
    const auto* Model=Sequence->GetDataModel();
    const FFrameRate OriginalRate=Model->GetFrameRate(), NewRate(SampleRate,1);
    if (OriginalRate==NewRate)
    {
        Sequence->GetController().NotifyPopulated(); // Align the compressed sampling rate too.
        return SyncFootIKTracks(Sequence);
    }
    const double Ratio=NewRate.AsDecimal()/OriginalRate.AsDecimal();
    if (Ratio<1 || !FMath::IsNearlyEqual(Ratio,FMath::RoundToDouble(Ratio))) { return false; }
    const int32 Count=FMath::RoundToInt(Model->GetNumberOfFrames()*NewRate.AsDecimal()/OriginalRate.AsDecimal())+1;
    TArray<FName> Names; Model->GetBoneTrackNames(Names);
    TArray<TArray<FTransform>> Keys; Keys.SetNum(Names.Num());
    for (int32 Track=0;Track<Names.Num();++Track)
    {
        Keys[Track].Reserve(Count);
        for (int32 I=0;I<Count;++I)
        {
            const FFrameTime Time=FFrameTime::FromDecimal(I*OriginalRate.AsDecimal()/NewRate.AsDecimal());
            Keys[Track].Add(Model->EvaluateBoneTrackTransform(Names[Track],Time,EAnimInterpolationType::Linear));
        }
    }
    Sequence->Modify();
    auto& Controller=Sequence->GetController();
    Controller.OpenBracket(FText::FromString(TEXT("Refine rapid fighter motion for foot IK")),false);
    Controller.SetFrameRate(NewRate,false);
    bool Written=true;
    for (int32 Track=0;Track<Names.Num();++Track)
    {
        TArray<FVector3f> Positions,Scales; TArray<FQuat4f> Rotations;
        for (const FTransform& Key:Keys[Track])
        { Positions.Add(FVector3f(Key.GetTranslation())); Rotations.Add(FQuat4f(Key.GetRotation())); Scales.Add(FVector3f(Key.GetScale3D())); }
        Written &= Controller.SetBoneTrackKeys(Names[Track],Positions,Rotations,Scales,false);
    }
    Controller.NotifyPopulated();
    Controller.CloseBracket(false);
    return Written && SyncFootIKTracks(Sequence);
#else
    return false;
#endif
}

bool UAscendMeleeEditorLibrary::SetFighterRushSections(UAnimMontage* Montage,float LoopStart,float LoopEnd)
{
#if WITH_EDITOR
    if (!Montage || LoopStart<0 || LoopEnd<=LoopStart || LoopEnd>Montage->GetPlayLength()) { return false; }
    Montage->Modify(); Montage->CompositeSections.Reset();
    const int32 Intro=LoopStart>0 ? Montage->AddAnimCompositeSection(TEXT("Intro"),0) : INDEX_NONE;
    const int32 Loop=Montage->AddAnimCompositeSection(TEXT("RushLoop"),LoopStart);
    if (LoopEnd<Montage->GetPlayLength()) { Montage->AddAnimCompositeSection(TEXT("Recovery"),LoopEnd); }
    if (Intro!=INDEX_NONE) { Montage->CompositeSections[Intro].NextSectionName=TEXT("RushLoop"); }
    Montage->CompositeSections[Loop].NextSectionName=LoopEnd<Montage->GetPlayLength() ? FName(TEXT("Recovery")) : NAME_None;
    Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
#else
    return false;
#endif
}
