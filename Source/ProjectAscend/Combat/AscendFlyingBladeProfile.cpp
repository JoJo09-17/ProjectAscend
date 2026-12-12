#include "Combat/AscendFlyingBladeProfile.h"

bool UAscendFlyingBladeProfile::IsValidFlight() const
{
	return ReleaseTime >= 0.f && CatchTime > ReleaseTime && SampleRate > 0.f &&
		GripRelativeSamples.Num() >= 2 && (GripRelativeSamples.Num()-1)/SampleRate + KINDA_SMALL_NUMBER >= CatchTime;
}

FTransform UAscendFlyingBladeProfile::Sample(float Time) const
{
	if (!IsValidFlight() || Time <= ReleaseTime || Time >= CatchTime) { return FTransform::Identity; }
	const float Frame = FMath::Clamp(Time*SampleRate, 0.f, float(GripRelativeSamples.Num()-1));
	const int32 Index = FMath::FloorToInt(Frame);
	FTransform Pose;
	Pose.Blend(GripRelativeSamples[Index], GripRelativeSamples[FMath::Min(Index+1,GripRelativeSamples.Num()-1)], Frame-Index);
	const float Blend = GripBlendTime > 0.f ? FMath::Clamp(FMath::Min(Time-ReleaseTime,CatchTime-Time)/GripBlendTime,0.f,1.f) : 1.f;
	FTransform Result;
	Result.Blend(FTransform::Identity, Pose, FMath::SmoothStep(0.f,1.f,Blend));
	return Result;
}
