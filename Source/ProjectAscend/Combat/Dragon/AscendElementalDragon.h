#pragma once
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/Dragon/AscendDragonProfile.h"
#include "Combat/Dragon/AscendDragonNotify.h"
#include "AscendElementalDragon.generated.h"

struct FOnAttributeChangeData;

/** Ground/air dragon with a server-owned state machine and authored combat notifies. */
UCLASS()
class PROJECTASCEND_API AAscendElementalDragon : public AAscendEnemyCharacter
{
	GENERATED_BODY()
public:
	AAscendElementalDragon();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SpawnDefaultController() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual UAnimMontage* SelectHitReaction(const FVector& SourceLocation) const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dragon") TObjectPtr<UAscendDragonProfile> DragonProfile;
	/** Uses the same WBP_WorldHealthBar and ASC binding as the existing enemy UI. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat|UI") TObjectPtr<class UWidgetComponent> WorldHealthBar;
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category="Dragon") EAscendDragonState DragonState = EAscendDragonState::Idle;
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category="Dragon") TObjectPtr<APawn> DragonTarget;
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category="Dragon") bool bAirborne = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dragon|Debug") bool bDrawCombatDebug = false;
	UFUNCTION(BlueprintCallable, Category="Dragon") void CancelDragonAction();
	void HandleCombatNotify(UAnimSequenceBase* Animation, int32 InstanceID, EAscendDragonEvent Event);
	int32 SelectAttack(float Distance, float Angle, double Now) const;
protected:
	virtual void InitializeGAS() override;
	virtual void HandleDeathStarted() override;
	virtual void HandleDeathFinished() override;
private:
	friend class FAscendDragonCombatTest;
	friend class FAscendDragonFlightTest;
	friend class FAscendDragonElementsTest;
	void ReleaseRoar();
	void StartTakeOffSkill();
	void UpdateTakeOffSkill();
	void CancelTakeOffSkill();
	bool SpawnSkillHazard(UAscendDragonSkillProfile* Skill, const FVector& Center, const FVector& Direction);
	UPROPERTY(Transient) TObjectPtr<UAscendDragonSkillProfile> CastingSkill;
	int32 SkillWave = 0;
	int32 SkillTargetCursor = 0;
	double NextSkillWave = 0.;
	double NextRoarTime = 0.;
	const UAscendDragonProfile& Settings() const;
	void SetState(EAscendDragonState State);
	void UpdateBrain(float DeltaSeconds);
	void OnDragonHealthChanged(const FOnAttributeChangeData& Data);
	void FindTarget();
	bool IsTargetAlive() const;
	bool CanSee(const AActor* Target) const;
	void FaceLocation(const FVector& Location, float DeltaSeconds, float Rate);
	void MoveToward(const FVector& Location, float Speed, float Acceptance);
	void StopMoving();
	bool BeginAttack(int32 Index);
	void FinishAction(UAnimMontage* Montage, bool bInterrupted, int32 Serial);
	void TraceMelee();
	FVector HitLocation() const;
	void ReleaseProjectile();
	void BeginReturn();
	bool BeginTakeOff();
	void UpdateFlight(float DeltaSeconds);
	bool FindLandingSpot(FVector& OutLocation) const;
	bool IsFlightPathClear(const FVector& Start, const FVector& End) const;
	void SteerFlight(const FVector& Goal, float Speed, float DeltaSeconds);
	void BeginLanding(bool bReturnHome);
	void FinishLanding();
	void FinishAirDeath();
	UFUNCTION(NetMulticast, Reliable) void MulticastFlightMode(bool bFlying);
	UFUNCTION(NetMulticast, Reliable) void MulticastPlayAction(UAnimMontage* Montage, float Rate, int32 AttackIndex, EAscendDragonState State);
	UFUNCTION(NetMulticast, Reliable) void MulticastCancelAction();
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> ActionMontage;
	FDelegateHandle HealthHandle;
	TArray<double> AttackReadyTimes;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	FVector HomeLocation = FVector::ZeroVector;
	FVector LastSeenLocation = FVector::ZeroVector;
	FVector RepositionGoal = FVector::ZeroVector;
	FVector PreviousHitLocation = FVector::ZeroVector;
	FVector LockedAimLocation = FVector::ZeroVector;
	FVector TakeOffOrigin = FVector::ZeroVector;
	FVector LandingLocation = FVector::ZeroVector;
	double FlightUntil = 0.;
	double NextFlightTime = 0.;
	double FlightRecoveryUntil = 0.;
	double FlightBlockedSince = 0.;
	double LandingRetryTime = 0.;
	bool bWantsLanding = false;
	bool bReturnAfterLanding = false;
	bool bLandingTouchdown = false;
	bool bLandingAnimationStarted = false;
	int32 ActionInstance = INDEX_NONE;
	int32 ActionSerial = 0;
	int32 ActiveAttack = INDEX_NONE;
	int32 LastAttack = INDEX_NONE;
	double StateUntil = 0.;
	double LastSeenTime = 0.;
	double NextPerceptionTime = 0.;
	double NextMoveTime = 0.;
	double NextIdleTime = 0.;
	bool bInitializedHealth = false;
	bool bDamageOpen = false;
	bool bReleased = false;
	bool bAimLocked = false;
};
