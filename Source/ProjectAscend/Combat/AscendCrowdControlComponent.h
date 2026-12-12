#pragma once
#include "Components/ActorComponent.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "AscendCrowdControlComponent.generated.h"

/** Independent, server-owned stagger. Never borrows the attack movement lock. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendCrowdControlComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UAscendCrowdControlComponent();
	UFUNCTION(BlueprintPure, Category="Combat") bool IsStaggered() const { return bStaggered; }
	void ApplyStagger(float Duration, FVector LaunchVelocity, class UAnimMontage* Montage = nullptr);
    void ApplyWaterBubble(float Seconds, float Height, class UMaterialInterface* Material);
    void ClearWaterBubble();
    void ApplyMirageSlow(float Scale, float Duration);
    float GetMirageSpeedScale() const;
private:
    float MirageScale = 1.f;
    double MirageSlowUntil = 0.;
public:
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> WaterBubble;
    double BubbleExpiresAt = 0.;
    void ClearStagger();
	UFUNCTION(NetMulticast, Reliable) void MulticastFeedback(FAscendFeedbackImpulse Impulse, FVector Direction);
	virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
	UPROPERTY(ReplicatedUsing=OnRepStaggered) bool bStaggered = false;
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> Reaction;
	double ExpiresAt = 0.;
	int32 ReactionInstance = INDEX_NONE;
	bool bLocallyApplied = false;
	UFUNCTION() void OnRepStaggered();
	UFUNCTION(NetMulticast, Reliable) void MulticastStagger(FVector Velocity, UAnimMontage* Montage);
};
