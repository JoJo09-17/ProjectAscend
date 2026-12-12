#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "AscendFlyingBladeProfile.generated.h"

/** Source weapon-bone motion relative to its caught grip, sampled in montage seconds. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendFlyingBladeProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0")) float ReleaseTime = .1f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0")) float CatchTime = 1.1f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="1")) float SampleRate = 120.f;
	/** Samples begin at animation time zero, in source hand space after grip normalization. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight") TArray<FTransform> GripRelativeSamples;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0")) float GripBlendTime = .04f;
	/** Per-target interval in montage seconds: attack speed scales flight and damage together. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0.02")) float DamageInterval = .1f;
	/** Multiplies both stage bonus damage and its source-attribute contribution per tick. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0")) float TickDamageScale = .2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="1")) float HitHalfWidth = 16.f;
	/** Grounded outward push on confirmed damage. Repeated hits refresh, never add velocity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Knockback", meta=(ClampMin="0")) float KnockbackSpeed = 220.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Knockback", meta=(ClampMin="0")) float KnockbackDuration = .15f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Feedback") FAscendFeedbackImpulse ContactFeedback;
	FTransform Sample(float MontageTime) const;
	bool IsValidFlight() const;
};
