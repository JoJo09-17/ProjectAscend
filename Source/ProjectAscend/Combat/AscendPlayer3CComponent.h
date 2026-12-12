#pragma once

#include "Components/ActorComponent.h"
#include "AscendPlayer3CComponent.generated.h"

class UAscendPlayer3CProfile;
class AAscendPlayerCharacter;

/** Local player camera composition and sprint intent; movement remains collision driven. */
UCLASS(ClassGroup=(Ascend), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendPlayer3CComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UAscendPlayer3CComponent();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ascend|3C") TSoftObjectPtr<UAscendPlayer3CProfile> Profile;
	UFUNCTION(BlueprintPure, Category="Ascend|3C") bool IsSprinting() const;
	const UAscendPlayer3CProfile& GetSettings() const;
	float GetSprintSpeedMultiplier() const;
	/** Returns true only for the first press, so repeated events cannot restart dodge/hold timing. */
	bool SetDodgeButtonHeld(bool bHeld);
	void SetMoveInput(float Strength) { MoveInputStrength = Strength; }
	void ResetSprintInput();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
protected:
	virtual void BeginPlay() override;
private:
	TWeakObjectPtr<AAscendPlayerCharacter> Player;
	UPROPERTY(Transient) TObjectPtr<UAscendPlayer3CProfile> LoadedProfile;
	bool bDodgeHeld = false;
	bool bWasSprinting = false;
	double DodgePressedAt = 0.;
	float MoveInputStrength = 0.f;
	float BaseFOV = 90.f;
	FVector BaseTargetOffset = FVector::ZeroVector;
	FVector CombatOffset = FVector::ZeroVector;
	void BlendDodgeIntoSprint();
};
