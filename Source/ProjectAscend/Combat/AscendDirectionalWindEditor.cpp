#include "Combat/AscendMeleeEditorLibrary.h"
#include "Combat/AscendDirectionalWindNotifyState.h"
#include "AscendWindMotorProfile.h"
#include "Animation/AnimMontage.h"
#if WITH_EDITOR
#include "AnimationBlueprintLibrary.h"
#endif

bool UAscendMeleeEditorLibrary::SetDirectionalWindWindow(UAnimMontage* Montage,float StartTime,float Duration,
    UAscendWindMotorProfile* MotorProfile,FVector Direction,FVector Offset,bool bWorldSpaceDirection)
{
#if WITH_EDITOR
    if (!Montage || !MotorProfile || MotorProfile->MotorType!=EAscendWindMotorType::Directional ||
        !FMath::IsFinite(StartTime) || !FMath::IsFinite(Duration) || StartTime<0 || Duration<=0 ||
        StartTime+Duration>=Montage->GetPlayLength() || Direction.ContainsNaN() || Direction.IsNearlyZero() || Offset.ContainsNaN()) { return false; }
    Montage->Modify();
    Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& Event)
    { return Event.NotifyStateClass && Event.NotifyStateClass->IsA<UAscendDirectionalWindNotifyState>(); });
    TArray<FName> Tracks;UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage,Tracks);
    if (!Tracks.Contains(TEXT("Directional Wind"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage,TEXT("Directional Wind")); }
    auto* Notify=Cast<UAscendDirectionalWindNotifyState>(UAnimationBlueprintLibrary::AddAnimationNotifyStateEvent(
        Montage,TEXT("Directional Wind"),StartTime,Duration,UAscendDirectionalWindNotifyState::StaticClass()));
    if (!Notify) { return false; }
    Notify->MotorProfile=MotorProfile;Notify->Direction=Direction.GetSafeNormal();Notify->Offset=Offset;Notify->bWorldSpaceDirection=bWorldSpaceDirection;
    Montage->PostEditChange();Montage->MarkPackageDirty();return true;
#else
    return false;
#endif
}
