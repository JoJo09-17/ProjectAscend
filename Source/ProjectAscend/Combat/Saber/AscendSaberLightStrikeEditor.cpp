#include "Combat/AscendMeleeEditorLibrary.h"
#include "Combat/AscendMeleeWindow.h"
#include "Combat/AscendWindOutputNotifyState.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "AnimationBlueprintLibrary.h"

bool UAscendMeleeEditorLibrary::ConfigureSaberLightStrikeSlice(UAnimMontage* Montage, float SourceStart, float SourceEnd,
	float HitStart, float HitDuration)
{
#if WITH_EDITOR
	if (!Montage || !FMath::IsFinite(SourceStart) || !FMath::IsFinite(SourceEnd) ||
		SourceStart < 0.f || SourceEnd - SourceStart < .17f || HitStart < 0.f || HitDuration <= 0.f ||
		HitStart + HitDuration >= SourceEnd - SourceStart || Montage->SlotAnimTracks.Num() != 1 ||
		Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() != 1 || Montage->Notifies.Num() != 2)
	{ return false; }
	FAnimSegment& Segment = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
	if (!Cast<UAnimSequence>(Segment.GetAnimReference()) || SourceEnd > Segment.GetAnimReference()->GetPlayLength() ||
		!FMath::IsNearlyEqual(Segment.AnimPlayRate, 1.f)) { return false; }
	UAscendWindMotorProfile* WindProfile = nullptr;
	int32 HitCount = 0, WindCount = 0;
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		if (Cast<UAscendMeleeWindow>(Event.NotifyStateClass)) { ++HitCount; }
		else if (auto* Wind = Cast<UAscendWindOutputNotifyState>(Event.NotifyStateClass))
		{ WindProfile = Wind->MotorProfile; ++WindCount; }
		else { return false; }
	}
	if (HitCount != 1 || WindCount != 1) { return false; }
	Montage->Modify();
	Segment.AnimStartTime = SourceStart;
	Segment.AnimEndTime = SourceEnd;
	Segment.StartPos = 0.f;
	Montage->SetCompositeLength(SourceEnd - SourceStart);
	Montage->Notifies.Empty();
	TArray<FName> Tracks;
	UAnimationBlueprintLibrary::GetAnimationNotifyTrackNames(Montage, Tracks);
	if (!Tracks.Contains(TEXT("MeleeCombat"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage, TEXT("MeleeCombat")); }
	if (!Tracks.Contains(TEXT("1"))) { UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage, TEXT("1")); }
	if (!UAnimationBlueprintLibrary::AddAnimationNotifyStateEvent(Montage, TEXT("MeleeCombat"), HitStart, HitDuration, UAscendMeleeWindow::StaticClass()))
	{ return false; }
	auto* Wind = Cast<UAscendWindOutputNotifyState>(UAnimationBlueprintLibrary::AddAnimationNotifyStateEvent(
		Montage, TEXT("1"), HitStart, HitDuration, UAscendWindOutputNotifyState::StaticClass()));
	if (!Wind) { return false; }
	Wind->MotorProfile = WindProfile;
	Montage->UpdateLinkableElements();
	Montage->RefreshCacheData();
	Montage->PostEditChange();
	Montage->MarkPackageDirty();
	return FMath::IsNearlyEqual(Montage->GetPlayLength(), SourceEnd - SourceStart, .001f);
#else
	return false;
#endif
}
