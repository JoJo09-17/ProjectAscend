#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AscendCombatFeedbackComponent.generated.h"

class APlayerCameraManager;
class APlayerController;

/**
 * One impact impulse. Camera shake and gamepad rumble are authored together so a hit
 * never shakes without a matching motor response.
 */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendFeedbackImpulse
{
	GENERATED_BODY()

	/** Impulse length in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0")) float ShakeDuration = 0.16f;
	/** Noise offset in cm, camera-local. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0")) float ShakeLocationAmplitude = 1.8f;
	/** Noise offset in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0")) float ShakeRotationAmplitude = 0.5f;
	/** Noise frequency in Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0.1")) float ShakeFrequency = 24.f;
	/** Falloff exponent; higher front-loads the impulse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0.1")) float ShakeFalloff = 2.5f;
	/** Directional punch along the hit direction, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float KickAmplitude = 1.4f;
	/** Directional tilt in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float KickRotation = 0.2f;

	/** Gamepad motor intensity, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rumble", meta=(ClampMin="0", ClampMax="1")) float RumbleIntensity = 0.3f;
	/** Gamepad rumble length in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rumble", meta=(ClampMin="0")) float RumbleDuration = 0.1f;
	/** Weak/strong motor selection per hand. Small motors read as fine texture, large as weight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rumble") bool bRumbleLeftLarge = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rumble") bool bRumbleLeftSmall = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rumble") bool bRumbleRightLarge = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rumble") bool bRumbleRightSmall = true;
};

/**
 * Camera shake and gamepad rumble for one locally controlled character.
 * Cosmetic only: impulses are played on the local player's controller, so this
 * component never participates in damage or state authority.
 */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendCombatFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UAscendCombatFeedbackComponent();

	/** Impulse for a landed hit; WorldDirection points from the attacker to the victim. */
	UFUNCTION(BlueprintCallable, Category="Combat|Feedback") void PlayHitLanded(const FVector& WorldDirection, float Scale = 1.f);
	/** Impulse for the final combo stage connecting, in place of the normal landed hit. */
	UFUNCTION(BlueprintCallable, Category="Combat|Feedback") void PlayFinisherHitLanded(const FVector& WorldDirection, float Scale = 1.f);
	/** Impulse for taking damage; WorldDirection points from the attacker to this character. */
	UFUNCTION(BlueprintCallable, Category="Combat|Feedback") void PlayDamageTaken(const FVector& WorldDirection, float Scale = 1.f);
	/** Impulse for dying. */
	UFUNCTION(BlueprintCallable, Category="Combat|Feedback") void PlayDeath();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback|HitLanded") FAscendFeedbackImpulse HitLanded;
	/** Plays instead of HitLanded for the last light attack stage, once per damage window. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback|HitLanded") FAscendFeedbackImpulse FinisherHitLanded;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback|DamageTaken") FAscendFeedbackImpulse DamageTaken;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback|Death") FAscendFeedbackImpulse Death;

	/** Scales the camera shake only, for players who want the rumble without a moving camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback", meta=(ClampMin="0")) float CameraShakeScale = 1.f;
	/** Scales the gamepad rumble only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback", meta=(ClampMin="0")) float RumbleScale = 1.f;

	/** Number of impulses actually played; diagnostics and tests. */
	UFUNCTION(BlueprintPure, Category="Combat|Feedback") int32 GetPlayedImpulseCount() const { return PlayedImpulseCount; }
	/** Handle of the gamepad rumble currently playing, or 0. */
	UFUNCTION(BlueprintPure, Category="Combat|Feedback") int64 GetActiveRumbleHandle() const { return static_cast<int64>(ActiveRumbleHandle); }
	/** The local player controller impulses are played on, or null when this character is not locally controlled. */
	UFUNCTION(BlueprintPure, Category="Combat|Feedback") APlayerController* GetImpulseController() const;
	/** The shake instance started by the last impulse; diagnostics and tests. */
	UFUNCTION(BlueprintPure, Category="Combat|Feedback") class UAscendCombatCameraShake* GetActiveShake() const { return ActiveShake.Get(); }

	/** Plays one impulse; every public entry point funnels through here. */
	void PlayImpulse(const FAscendFeedbackImpulse& Impulse, const FVector& WorldDirection, float Scale, FName Kind = NAME_None);
	/** Stops only the named source if it still owns the latest impulse. */
	void StopImpulse(FName Kind);
	/** Continuous contact owns separate handles and never restarts the camera noise phase. */
	void SetSustainedContact(bool bContact, const FAscendFeedbackImpulse& Settings);
	void StopSustainedContact();
	/** Brief local impact pause, restored by world time and explicitly cancelled on dodge/death. */
	void PlayLocalHitStop(float Seconds);
	void StopLocalHitStop();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UFUNCTION(BlueprintPure, Category="Combat|Feedback") bool IsSustainedContactActive() const { return SustainedController.IsValid(); }
	UFUNCTION(BlueprintPure, Category="Combat|Feedback") int64 GetSustainedRumbleHandle() const { return static_cast<int64>(SustainedRumbleHandle); }

private:
	FTimerHandle HitStopTimer;
	float PreviousHitStopDilation = 1.f;
	bool bHitStopActive = false;
	TWeakObjectPtr<APlayerController> SustainedController;
	TWeakObjectPtr<class UAscendCombatCameraShake> SustainedShake;
	uint64 SustainedRumbleHandle = 0;
	void PlayShake(APlayerController* Controller, const FAscendFeedbackImpulse& Impulse, const FVector& WorldDirection, float Scale);
	void PlayRumble(APlayerController* Controller, const FAscendFeedbackImpulse& Impulse, float Scale);
	/** Converts a world direction into camera-local space for the shake kick. */
	static FVector ToCameraLocalDirection(const APlayerCameraManager* CameraManager, const FVector& WorldDirection);

	uint64 ActiveRumbleHandle = 0;
	FName ActiveImpulseKind = NAME_None;
	int32 PlayedImpulseCount = 0;
	TWeakObjectPtr<UAscendCombatCameraShake> ActiveShake;
};
