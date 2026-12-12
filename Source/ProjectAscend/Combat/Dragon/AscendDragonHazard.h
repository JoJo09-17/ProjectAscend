#pragma once
#include "GameFramework/Actor.h"
#include "Combat/Dragon/AscendDragonSkillProfile.h"
#include "AscendDragonHazard.generated.h"

/** Replicated simple geometry; server alone resolves travel, hits and damage. */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendDragonHazard : public AActor
{
	GENERATED_BODY()
public:
	AAscendDragonHazard();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	void Initialize(UAscendDragonSkillProfile* Profile, const FVector& Point, const FVector& Direction);
	static int32 CountMeteors(UWorld* World);
	UPROPERTY(ReplicatedUsing=ApplyVisuals, BlueprintReadOnly) TObjectPtr<UAscendDragonSkillProfile> Skill;
	UPROPERTY(ReplicatedUsing=ApplyVisuals, BlueprintReadOnly) FVector TargetPoint;
	UPROPERTY(ReplicatedUsing=ApplyVisuals) bool bActivated = false;
	UPROPERTY(ReplicatedUsing=ApplyVisuals) float CurrentWaveRadius = 0.f;
private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Ball;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Warning;
	FVector TravelDirection;
	float Age = 0.f;
	float PreviousWaveRadius = 0.f;
	bool bImpacted = false;
	TSet<TWeakObjectPtr<AActor>> Victims;
	UFUNCTION() void ApplyVisuals();
	void Impact(const FVector& Point, float InnerRadius = 0.f, float OuterRadius = -1.f);
	UFUNCTION(NetMulticast, Unreliable) void MulticastImpactFeedback(class AAscendCharacterBase* Victim, FVector Direction);
};
