#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendCharacterWindProfile.generated.h"

class UAscendWindMotorProfile;

/** A point whose actual animated world motion displaces surrounding air. */
USTRUCT(BlueprintType)
struct FAscendWindMotionSource
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Bone = TEXT("hand_r");
	/** Sample the equipped melee weapon mesh instead of a bone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bUseWeaponTransform = false;
	/** Bone-space point; blade midpoint/tip offsets include rotational motion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector LocalOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float VelocityScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.01")) float RadiusScale = 1.f;
};

/** Continuous motion sampling; notify windows only override the response DA. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendCharacterWindProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind") bool bEnabled = true;
	/** Only sample motion during attacks, skills or authored wind windows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion") bool bCombatOnly = false;
	/** Exponential velocity smoothing rate (1/s); zero keeps raw sampling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="0")) float VelocitySmoothingRate = 8.f;
	/** Exponential decay rate (1/s) when motion stops or the combat gate closes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="0.1")) float VelocityReleaseRate = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind") TObjectPtr<UAscendWindMotorProfile> DefaultMotor;
	/** Multiplies measured velocity rather than emitting a constant force. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind", meta=(ClampMin="0")) float StrengthScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion") TArray<FAscendWindMotionSource> MotionSources;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="0")) float MinimumSpeed = 30.f;
	/** Smoothly fade motion in above MinimumSpeed instead of a hard velocity step (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="0")) float MinimumSpeedBlendRange = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="1")) float MaximumSpeed = 6000.f;
	/** Reset history on teleport-sized actor displacement (cm per frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="1")) float TeleportResetDistance = 250.f;
	/** Reset after a pause/hitch instead of sweeping stale samples. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wind|Motion", meta=(ClampMin="0.01")) float MaximumSampleDeltaTime = .25f;
};
