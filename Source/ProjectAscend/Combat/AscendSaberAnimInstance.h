#pragma once
#include "Animation/AnimInstance.h"
#include "AscendSaberAnimInstance.generated.h"

class UAnimSequence;
class UAscendMeleeProfile;

/** Directional sword locomotion data, sampled on the game thread. */
UCLASS(Blueprintable)
class PROJECTASCEND_API UAscendSaberAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	UPROPERTY(BlueprintReadOnly, Category="Saber|Locomotion") float SaberLocomotionPlayRate = 1.f;
	UPROPERTY(BlueprintReadOnly, Category="Saber|Locomotion") float SaberCombatPoseBlendTime = .12f;
	UPROPERTY(BlueprintReadOnly, Category="Saber|Locomotion") float SaberMovementDirection = 0.f;
	UPROPERTY(BlueprintReadOnly, Category="Saber|Locomotion") bool bSaberShouldMove = false;
	UPROPERTY(BlueprintReadOnly, Category="Saber|Locomotion") bool bSaberCombatPose = false;
	UPROPERTY(BlueprintReadOnly, Category="Saber|Locomotion") TObjectPtr<UAnimSequence> SaberJumpStart;
	UPROPERTY(BlueprintReadOnly, Category="Saber|Locomotion") TObjectPtr<UAnimSequence> SaberJumpLoop;
	UPROPERTY(BlueprintReadOnly, Category="Saber|Locomotion") TObjectPtr<UAnimSequence> SaberJumpEnd;
	/** Hold combat pose for targeting; releasing resumes the automatic combat timeout. */
	UFUNCTION(BlueprintCallable, Category="Saber|Locomotion") void SetCombatPose(bool bEnabled) { bHoldCombatPose = bEnabled; }
	static float CalculateMovementDirection(const FVector& Velocity, const FRotator& Facing);
private:
	void StopLocomotionTransition(float BlendTime);
	void PlayLocomotionTransition(UAnimSequence* Sequence, const UAscendMeleeProfile* Profile);
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> LocomotionMontage;
	bool bHoldCombatPose = false;
	bool bHasMovementSample = false;
	bool bWasFalling = false;
	bool bAirCombatPose = false;
	bool bTransitionWasMoving = false;
	bool bTransitionWasRunning = false;
	bool bTransitionIsModeChange = false;
	bool bMovementWasRunning = false;
	float TransitionDirection = 0.f;
	double CombatPoseUntil = -100.0;
	double AirPoseUntil = -100.0;
};
