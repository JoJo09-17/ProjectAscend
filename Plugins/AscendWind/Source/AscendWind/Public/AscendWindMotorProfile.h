#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendWindTypes.h"
#include "Curves/CurveFloat.h"
#include "AscendWindMotorProfile.generated.h"

class UCurveFloat;

/** VFX teams can tune motor behavior independently of placed or attached components. */
UCLASS(BlueprintType)
class ASCENDWIND_API UAscendWindMotorProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UAscendWindMotorProfile();
    virtual void PostLoad() override;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind") EAscendWindMotorType MotorType = EAscendWindMotorType::Directional;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind") EAscendWindMotorShape Shape = EAscendWindMotorShape::Sphere;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind", meta=(ClampMin="1")) float Radius = 300.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind") FVector BoxExtent = FVector(300.f);
    /** Fixed acceleration for authored static motors; motion sources use measured velocity. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind") float Strength = 500.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind", meta=(ClampMin="0", ClampMax="1")) float EdgeFalloff = .2f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind") bool bAddAttachmentVelocity = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind", meta=(ClampMin="0")) float AttachmentVelocityScale = 1.f;
    /** Seconds per cycle; zero keeps injecting until explicitly stopped. Curve time uses seconds. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Lifetime", meta=(ClampMin="0")) float Duration = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Lifetime") EAscendWindPlayback Playback = EAscendWindPlayback::Loop;
    /** Smooth release after an animation notify ends; zero disables the tail. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Lifetime", meta=(ClampMin="0", ClampMax="2", Units="s")) float NotifyReleaseSeconds = .4f;
    /** Inline keyframe curve: X = seconds in the cycle, Y = strength multiplier. Empty means 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Lifetime", meta=(DisplayName="Strength Curve")) FRuntimeFloatCurve StrengthOverLife;
    /** Serialized compatibility for the old external curve property. */
    UPROPERTY() TObjectPtr<UCurveFloat> StrengthCurve_DEPRECATED;

    /** Smooth triangle gusts, migrated from Ultra grass WPO into the shared volume. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Wave", meta=(ClampMin="50", Units="cm")) float WaveLength = 1024.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Wave", meta=(ClampMin="50", Units="cm")) float WaveDetailLength = 600.f;
    /** Phase cycles per second. Positive values travel along the motor X axis. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Wave") float WaveSpeed = .5f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Wave", meta=(ClampMin="0", ClampMax="2")) float WaveDetailWeight = .35f;
    /** Rate at which the air follows the moving gust; wave Strength is target cm/s. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Wave", meta=(ClampMin="0", ClampMax="30")) float WaveResponse = 6.f;

    /** Used by animation motion sources; static Strength is ignored for these sources. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="0")) float MotionVelocityScale = 1.f;
    /** Air velocity approaches sampled motion at this rate (1/s). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="0")) float MotionResponse = 8.f;
};
