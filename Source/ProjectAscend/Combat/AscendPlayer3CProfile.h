#pragma once

#include "Engine/DataAsset.h"
#include "AscendPlayer3CProfile.generated.h"

/** Shared player camera and hold-to-sprint tuning. Does not change attack montage rates. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendPlayer3CProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint") bool bEnableSprint = true;
	/** B still dodges on press. Sprint begins after this delay AND the dodge displacement ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint", meta=(ClampMin="0")) float SprintHoldDelay = .28f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint", meta=(ClampMin="1", UIMax="2")) float SprintSpeedMultiplier = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint", meta=(ClampMin="0.01", ClampMax="1")) float SprintMinimumStick = .25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint", meta=(ClampMin="0")) float DodgeToSprintBlendTime = .12f;
	/** Run blend spaces are authored to this speed; only locomotion accelerates beyond it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint", meta=(ClampMin="1")) float LocomotionReferenceSpeed = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Follow") bool bEnableAdaptiveFollow = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Follow", meta=(ClampMin="0.1")) float MovementFollowSpeed = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Follow", meta=(ClampMin="0.1")) float FastActionFollowSpeed = 24.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Follow", meta=(ClampMin="1")) float MovementMaxLag = 120.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Follow", meta=(ClampMin="1")) float FastActionMaxLag = 65.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Follow", meta=(ClampMin="1")) float FastActionSpeed = 1200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Follow", meta=(ClampMin="0.1")) float FollowResponse = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Combat") bool bEnableCombatFraming = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Combat", meta=(ClampMin="0", ClampMax="0.5")) float TargetWeight = .28f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Combat", meta=(ClampMin="0")) float MaximumTargetOffset = 160.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Combat", meta=(ClampMin="1")) float FramingTargetRange = 1100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Combat", meta=(ClampMin="0")) float FramingHeightTolerance = 180.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Combat", meta=(ClampMin="0.1")) float CompositionResponse = 5.f;

	/** Added to the camera's authored FOV, weighted by actual sprint speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Sprint", meta=(ClampMin="0", ClampMax="30")) float SprintFOVIncrease = 9.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Sprint", meta=(ClampMin="0.1")) float FOVResponse = 5.f;
};
