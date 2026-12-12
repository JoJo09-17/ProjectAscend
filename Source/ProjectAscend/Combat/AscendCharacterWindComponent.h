#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AscendCharacterWindComponent.generated.h"

class UAnimNotifyState;
class UAnimSequenceBase;
class UAscendCharacterWindProfile;
class UAscendWindMotorComponent;
class UAscendWindMotorProfile;

USTRUCT()
struct FAscendActiveWindOutput
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UAscendWindMotorProfile> Profile;
	const UAnimNotifyState* NotifyToken = nullptr;
	int32 MontageInstanceID = INDEX_NONE;
};

USTRUCT()
struct FAscendWindMotionState
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UAscendWindMotorComponent> Motor;
	FVector PreviousPosition = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	bool bHasPreviousPosition = false;
};

USTRUCT()
struct FAscendDirectionalWindState
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UAscendWindMotorComponent> Motor;
	const UAnimNotifyState* NotifyToken = nullptr;
	int32 MontageInstanceID = INDEX_NONE;
	FVector Direction = FVector::ForwardVector;
	FVector Offset = FVector::ZeroVector;
	bool bWorldSpaceDirection = false;
};

USTRUCT()
struct FAscendWindReleaseState
{
 GENERATED_BODY()
 UPROPERTY(Transient) TObjectPtr<UAscendWindMotorComponent> Motor;
 float Age=0, Duration=0, InitialStrength=1;
};

/** Samples completed skeletal poses continuously, without changing combat or movement. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendCharacterWindComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UAscendCharacterWindComponent();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind") TObjectPtr<UAscendCharacterWindProfile> Profile;
	bool BeginWind(const UAnimNotifyState* Token, const UAnimSequenceBase* Animation,
		int32 MontageInstanceID, UAscendWindMotorProfile* MotorOverride);
	void EndWind(const UAnimNotifyState* Token, int32 MontageInstanceID);
	bool BeginDirectionalWind(const UAnimNotifyState* Token, const UAnimSequenceBase* Animation,
		int32 MontageInstanceID, UAscendWindMotorProfile* MotorProfile, FVector Direction, FVector Offset, bool bWorldSpaceDirection);
	void EndDirectionalWind(const UAnimNotifyState* Token, int32 MontageInstanceID);
	UFUNCTION(BlueprintPure, Category="Directional Wind") int32 GetActiveDirectionalWindCount() const { return DirectionalOutputs.Num(); }
	/** Clear skill overrides and reset motion history on cancellation/repositioning. */
	UFUNCTION(BlueprintCallable, Category="Wind") void StopAllWind();
	/** Remove old notify sources on a continuous combo transition without resetting sampled velocity. */
	void ClearWindWindows();
	UFUNCTION(BlueprintPure, Category="Wind") int32 GetActiveWindCount() const { return ActiveOutputs.Num(); }
	UFUNCTION(BlueprintPure, Category="Wind") int32 GetMotionSourceCount() const { return MotionStates.Num(); }
	UFUNCTION(BlueprintPure, Category="Wind") FVector GetMotionSampleVelocity(int32 Index) const;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void ApplyWindElements(float DeltaTime);
	void DestroyMotionSources();
	void RemoveDirectionalWind(int32 Index, bool bRelease = false);
	void TickReleasedWinds(float DeltaTime);
	UPROPERTY(Transient) TArray<FAscendWindReleaseState> ReleasedWinds;
	void UpdateDirectionalWinds();
	UPROPERTY(Transient) TArray<FAscendDirectionalWindState> DirectionalOutputs;
	UPROPERTY(Transient) TArray<FAscendActiveWindOutput> ActiveOutputs;
	UPROPERTY(Transient) TArray<FAscendWindMotionState> MotionStates;
	UPROPERTY(Transient) TObjectPtr<UAscendCharacterWindProfile> SampledProfile;
	FVector PreviousOwnerPosition = FVector::ZeroVector;
	bool bHasOwnerPosition = false;
};
