#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendRangedProjectile.generated.h"

USTRUCT()
struct FAscendArrowPath
{
    GENERATED_BODY()
    UPROPERTY() FGuid Group;
    UPROPERTY() FVector Origin = FVector::ZeroVector;
    UPROPERTY() FVector Forward = FVector::ForwardVector;
    UPROPERTY() FVector Peak = FVector::ZeroVector;
    UPROPERTY() float Distance = 1.f;
    UPROPERTY() float Speed = 0.f;
};

class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;
class UAscendProjectileProfile;
class UNiagaraComponent;

/**
 * Lightweight, code-only projectile used by the starter ranged attacks.
 * It deliberately has no gameplay-effect asset dependency, so combat can be
 * tested before the final GAS ability definitions and VFX are authored.
 */
UCLASS()
class PROJECTASCEND_API AAscendRangedProjectile : public AActor
{
	GENERATED_BODY()

public:
	AAscendRangedProjectile();

	/** Sets the projectile values before its first collision. */
	UFUNCTION(BlueprintCallable, Category="Projectile")
	void InitializeProjectile(const FVector& Direction, float InDamage, float InSpeed, float InRadius, bool bInPierceEnemies = false);
    static int32 EquippedArrowRank(AActor* Hero, FName ScrollId);
    void SetArrowPassives(bool bInLightShot, bool bInBurst) { bLightShot=bInLightShot; bBurst=bInBurst; OnRepPierceEnemies(); }
    static AAscendRangedProjectile* SpawnGuided(AActor* Shooter, FVector Origin, FVector Direction, float Power, bool bCompanion, AActor* Target, class AAscendMagicField* Delivery = nullptr);
    void CaptureHeavyImpactField();
    void QueueCompanionAttack(AActor* Target);
    virtual void Tick(float DeltaSeconds) override;
    void ConfigureBezier(FGuid Group, FVector Origin, FVector Direction, FVector Peak, float Distance, float Speed);
	void SetProjectileProfile(UAscendProjectileProfile* InProfile, class UNiagaraSystem* InFlightOverride = nullptr);

virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnProjectileHit(
		UPrimitiveComponent* HitComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		FVector NormalImpulse,
		const FHitResult& Hit);

private:
	friend class FAscendMeleeSweepTest;
    friend class UAscendArrowMovement;
    UPROPERTY(ReplicatedUsing=OnRepArrowPath) FAscendArrowPath ArrowPath;
    UFUNCTION() void OnRepArrowPath();
	UFUNCTION() void OnProjectileOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
	UFUNCTION() void OnRepPierceEnemies();
	UFUNCTION() void OnRepProjectileProfile();
	UPROPERTY(ReplicatedUsing=OnRepProjectileProfile) TObjectPtr<UAscendProjectileProfile> ProjectileProfile;
	UPROPERTY(ReplicatedUsing=OnRepProjectileProfile) TObjectPtr<class UNiagaraSystem> FlightOverride;
    UPROPERTY(ReplicatedUsing=OnRepProjectileProfile) TObjectPtr<class UNiagaraSystem> WorldTrailSystem;
    UPROPERTY(ReplicatedUsing=OnRepProjectileProfile) TObjectPtr<class UFluidNinjaPresetAsset> TrailPreset;
    UPROPERTY(ReplicatedUsing=OnRepProjectileProfile) TObjectPtr<UMaterialInterface> TrailMaterial;
    UPROPERTY(Transient) TObjectPtr<class UAscendWindMotorComponent> TrailWindMotor;
    TWeakObjectPtr<class AAscendArrowFluidTrail> FluidTrail;
    UPROPERTY() TObjectPtr<UNiagaraComponent> FlightFX;
	UPROPERTY(ReplicatedUsing=OnRepPierceEnemies) bool bPierceEnemies = false;
	TSet<TWeakObjectPtr<AActor>> PiercedActors;
	UPROPERTY() TObjectPtr<class UStaticMesh> ArrowMesh;

	void ApplyDamageTo(AActor* Target,const FHitResult* Impact = nullptr);

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> CollisionComponent;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(VisibleInstanceOnly, Category = "Projectile")
	float Damage = 10.0f;

    bool bLightShot=false;
    UPROPERTY(ReplicatedUsing=OnRepPierceEnemies) bool bBurst=false;
    UPROPERTY(ReplicatedUsing=OnRepProjectileProfile) bool bGuided=false;
    UFUNCTION(NetMulticast, Reliable) void MulticastStopBurstPresentation();
    UPROPERTY(Transient) TObjectPtr<class AAscendMagicField> PendingDelivery;
    bool bReturningCompanion=false;
    FVector CurveStart, CurveControl;
    FVector PierceEnd, PierceControl2;
    bool bFlyingPastHit = false;
    bool bCurvedApproach = false;
    FVector ApproachControlOffset;
    float TravelTime=0.f, FlightSeconds=.5f;
    TWeakObjectPtr<AActor> ChaseTarget;
    UPROPERTY() TObjectPtr<class UAscendMagicScrollDefinition> HeavyImpactField;
    int32 HeavyImpactRank = 1;
    void SpawnHeavyImpactField(const FHitResult& Hit, UPrimitiveComponent* TargetBody);
    void Chase(AActor* Target, bool bFromPierce = false);
    void BeginPierceExit();
    void SelectNextCompanionTarget(bool bFromPierce = false);
    TArray<TWeakObjectPtr<AActor>> PendingCompanionTargets;
    TSet<TWeakObjectPtr<AActor>> ChainVictims;
    int32 RemainingHits = 0;
    void BurstAt(AActor* Victim);
    bool CanChase(AActor* Target) const;
	bool bHasImpacted = false;
	EAscendElement EnvironmentElement = EAscendElement::None;
};
