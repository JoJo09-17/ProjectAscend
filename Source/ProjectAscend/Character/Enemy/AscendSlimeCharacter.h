#pragma once

#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Engine/TimerHandle.h"
#include "AscendSlimeCharacter.generated.h"

class UAscendSlimeProfile;
class USlimeSimulationComponent;
class UProceduralMeshComponent;

/** Slime enemy: CharacterMovement collision and GAS damage, with a PBF body instead of a skeleton. */
UCLASS(Blueprintable, meta=(DisplayName="slime"))
class PROJECTASCEND_API AAscendSlimeCharacter : public AAscendEnemyCharacter
{
	GENERATED_BODY()
public:
	AAscendSlimeCharacter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual UAscendCharacterProfile* GetResolvedCharacterProfile() const override;
	virtual bool ApplyCharacterProfile() override;
	virtual void HandleDamageReaction(AActor* DamageSource, const FHitResult* Hit = nullptr) override;
	virtual float GetReceivedHitFeedbackScale() const override;
	virtual void HandleOutOfHealth(const FAscendAttributeSetExecutionData& ExecutionData) override;
	virtual void InterruptCombatForStagger() override;
	virtual bool IsHitReacting() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category="Slime") const UAscendSlimeProfile* GetSlimeProfile() const;
	UFUNCTION(BlueprintCallable, Category="Slime|Combat") bool StartSlimeAttack(AActor* Target);
	UFUNCTION(BlueprintCallable, Category="Slime|Combat") void CancelSlimeAttack();
	UFUNCTION(BlueprintPure, Category="Slime|Combat") bool IsSlimeAttacking() const { return bAttackActive; }

	void UpdateSlimeHop(AActor* Target);
	void CancelSlimeHop();
	UFUNCTION(BlueprintPure, Category="Slime|Movement") bool IsSlimeHopAirborne() const { return bHopInFlight; }
	UFUNCTION(BlueprintPure, Category="Slime|Movement") bool IsSlimeHopWindingUp() const { return bHopWindup; }

	/** Authority only. The lower object ID survives; either participant may initiate the request. */
	UFUNCTION(BlueprintCallable, Category="Slime|Fusion") bool TryFuseWith(AAscendSlimeCharacter* Other);
	UFUNCTION(BlueprintPure, Category="Slime|Fusion") float GetFusionBodyScale() const { return FusionBodyScale; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Slime") TObjectPtr<USlimeSimulationComponent> SlimeSimulation;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Slime") TObjectPtr<UProceduralMeshComponent> SlimeSurface;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Slime|Collision") TObjectPtr<class UCapsuleComponent> SlimeHurtbox;
	/** World-space query volumes follow the visible body and each detached fragment. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Slime|Collision") TArray<TObjectPtr<class UBoxComponent>> BodyHitProxies;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat|UI") TObjectPtr<class UWidgetComponent> WorldHealthBar;

protected:
	virtual UAscendMaterialController* GetHitReactionMaterial() const override;
	virtual void InitializeGAS() override;
	virtual void HandleDeathStarted() override;
	virtual void HandleDeathFinished() override;

private:
	void BindSlimeHitMaterial();
	TWeakObjectPtr<class UMeshComponent> MaterialSurface;
	friend class FAscendSlimeCombatTest;
	friend class FAscendSlimeFusionCombatTest;
	friend class FAscendSlimeHitRoutingTest;
	void ConfigureHurtbox();
	void RefreshSlimeHitProxies();
	void DisableSlimeHitProxies();
	void UpdateSlimeFusion();
	void CancelActionsForFusion();
	UFUNCTION() void OnRep_FusionBodyScale();
	UFUNCTION(NetMulticast, Reliable) void MulticastSlimeFusion(AAscendSlimeCharacter* Other, float BodyScale, float Health, float MaxHealth);
	void UpdateSlimeAttack();
	void ResolveSlimeHit();
	void PlaySlimeHitImpact(AActor* DamageSource, const FHitResult* Hit);
	void StopDeathSimulation();
	UFUNCTION(NetMulticast, Reliable) void MulticastSlimePose(bool bWindup);
	UFUNCTION(NetMulticast, Reliable) void MulticastSlimeHopPose(bool bWindup);
	UFUNCTION(NetMulticast, Reliable) void MulticastSlimeHit(FVector Point, FVector Direction, bool bBladeHit);
	UFUNCTION(NetMulticast, Reliable) void MulticastSlimeDeath();
	TWeakObjectPtr<AActor> AttackTarget;
	FTimerHandle DeathImpactTimer;
	UPROPERTY(ReplicatedUsing=OnRep_FusionBodyScale) float FusionBodyScale = 1.f;
	double NextFusionScanAt = 0.;
	bool bFusionInProgress = false;
	bool bFusionConsumed = false;
	double NextHopAt = 0.;
	double HopLaunchAt = 0.;
	bool bHopWindup = false;
	bool bHopInFlight = false;
	double HitAt = 0.;
	double RecoveryAt = 0.;
	double NextAttackAt = 0.;
	double HitReactUntil = 0.;
	FVector LastVelocity = FVector::ZeroVector;
	bool bAttackActive = false;
	bool bHitResolved = false;
	bool bSlimeAttributesInitialized = false;
};
