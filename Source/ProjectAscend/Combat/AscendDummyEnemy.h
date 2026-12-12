#pragma once

#include "CoreMinimal.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Engine/DataAsset.h"
#include "AscendDummyEnemy.generated.h"

struct FOnAttributeChangeData;

/** Training settings only; reactions and effects keep using the existing combat/energy DAs. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendDummyProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dummy", meta=(ClampMin="1"))
	float MaxHealth = 99999.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dummy", meta=(ClampMin="1"))
	float DamagePerOrb = 100.f;
	/** Reaction for the dummy's own skeleton; falls back to the shared enemy profile if unset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dummy")
	TObjectPtr<UAnimMontage> HitMontage;
};

/** Passive enemy using normal GAS damage, directional reactions, FX, targeting and death. */
UCLASS()
class PROJECTASCEND_API AAscendDummyEnemy : public AAscendEnemyCharacter
{
	GENERATED_BODY()
public:
	AAscendDummyEnemy();
	virtual bool CanGrantCharacterRewards() const override { return false; }
	virtual void SpawnDefaultController() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual UAnimMontage* SelectHitReaction(const FVector& SourceLocation) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dummy")
	TObjectPtr<UAscendDummyProfile> DummyProfile;
	UFUNCTION(BlueprintPure, Category="Dummy") double GetDamageTowardNextOrb() const { return DamageTowardNextOrb; }
	UFUNCTION(BlueprintPure, Category="Dummy") int32 GetDroppedOrbCount() const { return DroppedOrbCount; }

protected:
	virtual void InitializeGAS() override;

private:
	friend class FAscendDummyEnemyTest;
	void OnDummyHealthChanged(const FOnAttributeChangeData& Data);
	FDelegateHandle HealthChangedHandle;
	bool bDummyInitialized = false;
	double DamageTowardNextOrb = 0.;
	int32 DroppedOrbCount = 0;
};
