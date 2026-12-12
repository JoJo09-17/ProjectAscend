#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "AscendWindTypes.h"
#include "Curves/CurveFloat.h"
#include "AscendWindMotorComponent.generated.h"

class UAscendWindMotorProfile;

/** Local wind authoring point. Axis X is the directional wind / vortex axis. */
UCLASS(ClassGroup=(Wind), meta=(BlueprintSpawnableComponent))
class ASCENDWIND_API UAscendWindMotorComponent : public USceneComponent
{
    GENERATED_BODY()
public:
    UAscendWindMotorComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") TObjectPtr<UAscendWindMotorProfile> Profile;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") EAscendWindMotorType MotorType = EAscendWindMotorType::Directional;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") EAscendWindMotorShape Shape = EAscendWindMotorShape::Sphere;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind", meta=(ClampMin="1")) float Radius = 300.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") FVector BoxExtent = FVector(300.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") float Strength = 500.f;
    /** Per-instance output scale; a character can reuse a shared motor DA at its own strength. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind", meta=(ClampMin="0")) float StrengthScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind", meta=(ClampMin="0", ClampMax="1")) float EdgeFalloff = .2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") bool bEnabled = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") bool bAddAttachmentVelocity = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind", meta=(ClampMin="0")) float AttachmentVelocityScale = 1.f;
    /** Seconds per cycle; zero keeps injecting until explicitly stopped. Curve time uses seconds. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Lifetime", meta=(ClampMin="0", EditCondition="Profile == nullptr || bOverrideProfilePlayback")) float Duration = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Lifetime", meta=(EditCondition="Profile == nullptr || bOverrideProfilePlayback")) EAscendWindPlayback Playback = EAscendWindPlayback::Loop;
    /** Inline keyframe curve: X = seconds in the cycle, Y = strength multiplier. Empty means 1. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Lifetime", meta=(DisplayName="Strength Curve", EditCondition="Profile == nullptr || bOverrideProfilePlayback")) FRuntimeFloatCurve StrengthOverLife;
    /** Serialized compatibility for the old external curve property. */
    UPROPERTY() TObjectPtr<UCurveFloat> StrengthCurve_DEPRECATED;


    /** Smooth triangle gusts, migrated from Ultra grass WPO into the shared volume. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Wave", meta=(ClampMin="50", Units="cm")) float WaveLength = 1024.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Wave", meta=(ClampMin="50", Units="cm")) float WaveDetailLength = 600.f;
    /** Phase cycles per second. Positive values travel along the motor X axis. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Wave") float WaveSpeed = .5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Wave", meta=(ClampMin="0", ClampMax="2")) float WaveDetailWeight = .35f;
    /** Rate at which the air follows the moving gust; wave Strength is target cm/s. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Wave", meta=(ClampMin="0", ClampMax="30")) float WaveResponse = 6.f;

    /** Use the component lifetime/curve instead of its shared DA. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Lifetime", meta=(EditCondition="Profile != nullptr")) bool bOverrideProfilePlayback = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Wind|Lifetime") float PlaybackTime = 0.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Wind|Lifetime") bool bPlaybackFinished = false;
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Wind|Lifetime") void RestartMotor();
    UFUNCTION(BlueprintCallable, Category="Wind|Lifetime") void SetMotorEnabled(bool bNewEnabled);
    virtual void PostLoad() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    bool BuildGPUData(FAscendWindMotorGPU& Out, float TimeSeconds, float DeltaSeconds);
    /** Continuous motion input, sampled after pose evaluation. No fixed force is emitted. */
    void SetMotionSample(const FVector& PreviousWorldPosition, const FVector& WorldVelocity);
    float MotionRadiusScale = 1.f;
    /** Fade coupling as well as target velocity when a motion source releases. */
    float MotionResponseScale = 1.f;
    EAscendWindMotorType GetEffectiveType() const;
    float GetConservativeRadius() const;
    /** Reserve a fast source's flight corridor once, so consumers keep the same volume while it passes. */
    float BoundsPredictionSeconds = 0.f;
    FBox GetManagedFieldBounds();

    virtual void OnRegister() override;
    virtual void OnUnregister() override;
#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif
private:
    bool UpdatePlayback(float TimeSeconds);
    float SampleStrengthCurve() const;
    FBox PredictedPath = FBox(ForceInit);
    bool bMotionDriven = false;
    FVector MotionPreviousPosition = FVector::ZeroVector;
    FVector MotionVelocity = FVector::ZeroVector;
    FVector LastPosition = FVector::ZeroVector;
    FVector LastAttachmentVelocity = FVector::ZeroVector;
    float LastVelocitySampleTimeSeconds = 0.f;
    bool bHasLastPosition = false;
    float ActivationTimeSeconds = 0.f;
    bool bHasActivationTime = false;
};
