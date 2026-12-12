#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendEnergyOrb.generated.h"

class UAscendEnergyProfile;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UStaticMeshComponent;
class UAscendNinjaCanvasBindingComponent;

/**
 * A dropped elemental energy orb. It carries an amount of energy and nothing else: it does not
 * float or auto-collect. A holder (the energy component) pulls it toward its owner while the
 * absorb input is held, and consumes it on arrival.
 *
 * The look is either a self-lit sphere or a Niagara effect; the profile picks which. Both are driven
 * by the same dynamic material instance, so `OrbColor` and `OrbGlow` retint the pickup either way.
 */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendEnergyOrb : public AActor
{
	GENERATED_BODY()
public:
	AAscendEnergyOrb();
	virtual void Tick(float DeltaSeconds) override;
	/** Applies the profile's looks and amount. Call right after spawning. */
	void InitializeOrb(float InEnergy, const UAscendEnergyProfile* Profile, int32 SpawnCountOverride = INDEX_NONE);
	/** True when the orb is drawn by Niagara rather than by the sphere mesh. */
	UFUNCTION(BlueprintPure, Category="Energy") bool UsesNiagaraVisual() const;
	/**
	 * True once the orb has granted its energy. A consumed orb can outlive the absorb by the length
	 * of its effect tail, so anything that iterates orbs has to skip it instead of draining it twice.
	 */
	UFUNCTION(BlueprintPure, Category="Energy") bool IsConsumed() const { return bConsumed; }
	UFUNCTION(BlueprintPure, Category="Energy") float GetEnergy() const { return Energy; }
	/**
	 * Steps the orb toward TargetLocation by at most MaxStep (cm) and returns the distance left.
	 * Swept so a pull cannot drag an orb through a wall.
	 */
	float PullToward(const FVector& TargetLocation, float MaxStep);
	/**
	 * Plays the absorb effect, then destroys the actor once the particles are done.
	 *
	 * A consumed orb must not simply vanish: the effect is sprites the actor does not own, so the
	 * component is deactivated first and the actor is torn down after the tail has played out.
	 */
	UFUNCTION(BlueprintCallable, Category="Energy") void FinishAbsorb();
protected:
	void UpdateNinjaCanvas();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Energy") TObjectPtr<UAscendNinjaCanvasBindingComponent> CanvasBinding;
	bool bUsesNinjaCanvas = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Energy") TObjectPtr<UStaticMeshComponent> OrbMesh;
	/** Lives on the mesh so the effect follows the orb as it is pulled in. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Energy") TObjectPtr<UNiagaraComponent> OrbFX;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> OrbMaterialInstance;
	/** Energy granted to whoever absorbs it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Energy", meta=(ClampMin="0")) float Energy = 10.f;
	/** Visual radius in cm, kept so the effect can be sized against the profile's radius. */
	UPROPERTY(Transient) float VisualRadius = 18.f;
	/** Seconds the absorb effect is given before the actor is torn down. */
	UPROPERTY(Transient) float EffectTailSeconds = 0.35f;
	/** Set the moment the orb pays out, so a tail-length actor is never absorbed twice. */
	bool bConsumed = false;
	/** Sphere scale of the fallback look, reused to size the Niagara effect. */
	static constexpr float SphereAssetRadius = 50.f;
};
