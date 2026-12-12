#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AscendEnergyComponent.generated.h"

class AAscendEnergyOrb;
class UAscendEnergyProfile;

/** Fired after a set of orbs was absorbed, with the total gained and the Mana value afterwards. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAscendEnergyAbsorbedSignature, float, EnergyGained, float, ManaAfter);
/** Fired after a kill dropped orbs, with the orb count and the energy they carry in total. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAscendEnergyDroppedSignature, int32, OrbCount, float, TotalEnergy);

/**
 * Elemental energy on a character. Enemies use it to drop orbs when they die, the player uses it to
 * pull nearby orbs in while the absorb input is held. Both sides read the same profile so one data
 * asset retunes the whole loop.
 */
UCLASS(ClassGroup=(Energy), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendEnergyComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UAscendEnergyComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Energy") TObjectPtr<UAscendEnergyProfile> EnergyProfile;
	/** Enemies set this: a kill spawns the profile's orbs at the corpse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Energy") bool bDropsEnergyOnDeath = false;
	/** Players set this: holding the absorb input pulls orbs inside the profile's radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Energy") bool bCanAbsorbEnergy = false;

	UPROPERTY(BlueprintAssignable, Category="Energy") FAscendEnergyAbsorbedSignature OnEnergyAbsorbed;
	UPROPERTY(BlueprintAssignable, Category="Energy") FAscendEnergyDroppedSignature OnEnergyDropped;

	/** Spawns one pickup at the owner, settled on the floor. Returns its logical orb count, or 0 on failure. */
	UFUNCTION(BlueprintCallable, Category="Energy") int32 DropEnergy();
	/** One threshold reward, with the same DA visuals and absorption as a normal drop. */
	UFUNCTION(BlueprintCallable, Category="Energy") bool DropSingleEnergyOrb();
	/**
	 * Drops orbs in front of the owner for inspection, bypassing the death path.
	 *
	 * Backs the `ascend.Energy.SpawnOrb` console command: an absorbed orb is gone before it can be
	 * looked at, and killing an enemy to see one pickup is a slow loop while tuning the effect.
	 */
	void DebugSpawnOrbAhead(float Distance, int32 Count = 1);
	/** Held absorb input. Pulling happens in the component tick while this is true. */
	UFUNCTION(BlueprintCallable, Category="Energy") void SetAbsorbing(bool bNewAbsorbing);
	UFUNCTION(BlueprintPure, Category="Energy") bool IsAbsorbing() const { return bAbsorbing; }
	/** Orbs absorbed by this component so far; handy for tests and HUD counters. */
	UFUNCTION(BlueprintPure, Category="Energy") int32 GetAbsorbedOrbCount() const { return AbsorbedOrbCount; }
	/** Absorb radius currently in use, or 0 when the owner cannot absorb. */
	UFUNCTION(BlueprintPure, Category="Energy") float GetAbsorbRadius() const;
	/** World position orbs fly into. */
	UFUNCTION(BlueprintPure, Category="Energy") FVector GetAbsorbAnchor() const;

	/** Absorbs one orb's worth of energy into the Mana attribute (the blue bar). False when no
	 *  ability system could be reached, so the caller can leave the orb in the world. */
	bool GrantEnergy(float Amount);
	/** Pulls every orb inside the radius one tick closer; absorbs the ones that arrive. */
	void PullOrbs(float DeltaTime);
	/** Draws the absorb radius and the orbs it currently reaches when ascend.Energy.Debug is on. */
	void DrawEnergyDebug() const;
	/** Resolves the profile, falling back to the project default asset so bare test actors work. */
	const UAscendEnergyProfile* ResolveProfile() const;
private:
	int32 SpawnEnergyPickup(int32 OrbCount);
	bool bAbsorbing = false;
	int32 AbsorbedOrbCount = 0;
	/** Cached default asset lookup for the case where no blueprint wired a profile. */
	UPROPERTY(Transient) mutable TObjectPtr<UAscendEnergyProfile> FallbackProfile;
};
