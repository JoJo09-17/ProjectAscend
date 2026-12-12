#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "AscendCameraShake.generated.h"

/**
 * Hit impulse for the camera: decaying perlin noise plus a one-shot kick along a
 * camera-local direction. Parameters are configured per impulse at runtime, so a
 * single shake class serves light hits, damage taken and death.
 */
UCLASS(EditInlineNew, BlueprintType, meta=(AutoExpandCategories="Shake"))
class PROJECTASCEND_API UAscendCameraShakePattern : public UCameraShakePattern
{
	GENERATED_BODY()
public:
	/** How long the impulse lasts, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Timing", meta=(ClampMin="0.01")) float Duration = 0.2f;
	/** Sustained contact keeps a continuous noise phase until explicitly stopped. */
	bool bSustained = false;
	/** Manager blend-out. The impulse also fades to zero on its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Timing", meta=(ClampMin="0")) float BlendOutTime = 0.08f;
	/** Noise offset in cm, applied in camera-local space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Noise", meta=(ClampMin="0")) float LocationAmplitude = 2.5f;
	/** Noise offset in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Noise", meta=(ClampMin="0")) float RotationAmplitude = 0.7f;
	/** Noise frequency in Hz; higher reads as a sharper, grittier shake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Noise", meta=(ClampMin="0.1")) float Frequency = 22.f;
	/** Falloff exponent. 1 is linear, higher values front-load the impulse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Noise", meta=(ClampMin="0.1")) float Falloff = 2.5f;
	/** Kick offset in cm along KickDirection; reads as the impact punching the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Kick") float KickAmplitude = 2.f;
	/** Pitch/yaw kick in degrees, taken from the kick direction's vertical and lateral parts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Kick") float KickRotation = 0.25f;
	/** Camera-local kick direction: X forward, Y right, Z up. Default is a downward punch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shake|Kick") FVector KickDirection = FVector(0, 0, -1);

protected:
	// UCameraShakePattern interface
	virtual void GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const override;
	virtual void StartShakePatternImpl(const FCameraShakePatternStartParams& Params) override;
	virtual void UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult) override;
	virtual bool IsFinishedImpl() const override;

private:
	float Elapsed = 0.f;
	/** Per-instance noise offsets so repeated impulses do not look identical. */
	FVector NoiseOffset = FVector::ZeroVector;
};

/** Camera shake that owns an Ascend impulse pattern. */
UCLASS()
class PROJECTASCEND_API UAscendCombatCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()
public:
	UAscendCombatCameraShake(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** The configured impulse pattern, or null when the shake was created without one. */
	UFUNCTION(BlueprintPure, Category="Shake") UAscendCameraShakePattern* GetImpulsePattern() const;
};

/** A separate class keeps contact feedback independent of normal impact impulses. */
UCLASS()
class PROJECTASCEND_API UAscendSustainedCombatCameraShake : public UAscendCombatCameraShake
{
	GENERATED_BODY()
};
