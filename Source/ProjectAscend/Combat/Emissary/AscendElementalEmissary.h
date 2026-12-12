#pragma once
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/Emissary/AscendEmissaryProfile.h"
#include "Combat/Emissary/AscendEmissaryNotify.h"
#include "AscendElementalEmissary.generated.h"

/** Grounded navigation with the source mesh's hovering locomotion. */
UCLASS()
class PROJECTASCEND_API AAscendElementalEmissary : public AAscendEnemyCharacter
{
	GENERATED_BODY()
public:
	AAscendElementalEmissary();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Dt) override;
	virtual void SpawnDefaultController() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Emissary") TObjectPtr<UAscendEmissaryProfile> EmissaryProfile;
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Combat|UI") TObjectPtr<class UWidgetComponent> WorldHealthBar;
	UPROPERTY(Replicated,VisibleInstanceOnly,BlueprintReadOnly,Category="Emissary") EAscendEmissaryState State = EAscendEmissaryState::Idle;
	UPROPERTY(Replicated,VisibleInstanceOnly,BlueprintReadOnly,Category="Emissary") TObjectPtr<APawn> Target;
	UFUNCTION(BlueprintCallable,Category="Emissary") void CancelAction();
	void HandleCombatNotify(UAnimSequenceBase* Animation,int32 InstanceID,EAscendEmissaryEvent Event,int32 ReleaseIndex);
	int32 SelectAttack(float Distance,float Angle,double Now) const;
protected:
	virtual void InitializeGAS() override;
	virtual void HandleDeathStarted() override;
	virtual void HandleDeathFinished() override;
private:
	friend class FAscendEmissaryTest;
	const UAscendEmissaryProfile& Settings() const;
	bool IsTargetAlive() const;
	bool CanSee(const AActor* Actor) const;
	void FindTarget();
	void UpdateBrain(float Dt);
	void Face(const FVector& Point,float Dt,float Rate);
	void MoveTo(const FVector& Point,float Speed,float Acceptance);
	void StopMoving();
	void BeginReturn();
	bool BeginAttack(int32 Index);
	void FinishAction(UAnimMontage* Montage,bool bInterrupted,int32 Serial);
	void SweepMelee();
	FVector HitLocation() const;
	void ReleaseSpell(int32 Index);
	UFUNCTION(NetMulticast,Reliable) void MulticastAction(UAnimMontage* Montage,float Rate,int32 Index,EAscendEmissaryState NewState);
	UFUNCTION(NetMulticast,Reliable) void MulticastCancel();
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> Action;
	int32 ActionInstance = INDEX_NONE;
	int32 Serial = 0;
	int32 ActiveAttack = INDEX_NONE;
	int32 LastAttack = INDEX_NONE;
	TArray<double> ReadyTimes;
	TSet<int32> Released;
	TSet<int32> ExpectedReleases;
	TSet<TWeakObjectPtr<AActor>> Victims;
	FVector Home,LastSeen,Aim,PreviousHit,RepositionGoal;
	double NextPerception=0.,LastSeenTime=0.,NextMove=0.,StateUntil=0.,NextIdle=0.;
	bool bDamageOpen=false,bAimLocked=false;
};
