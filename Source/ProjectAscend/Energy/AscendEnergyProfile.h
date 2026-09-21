#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendEnergyProfile.generated.h"

class AAscendEnergyOrb;
class UMaterialInterface;
class UNiagaraSystem;

/**
 * Elemental energy tuning: what a kill drops, how the pickup looks and how far a held absorb
 * reaches. One data asset drives both sides (dropper and absorber) so a single edit retunes the
 * whole loop, and anything can still be overridden per blueprint.
 */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendEnergyProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	/** Orb actor to spawn; empty uses AAscendEnergyOrb. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop") TSubclassOf<AAscendEnergyOrb> OrbClass;
	/** Niagara User.spawncount per kill. One actor carries all particles; 0 disables the drop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta=(ClampMin="0")) int32 OrbsPerKill = 1;
	/** Energy per orb particle; the pickup grants OrbsPerKill * EnergyPerOrb to Mana. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta=(ClampMin="0")) float EnergyPerOrb = 10.f;
	/** Legacy actor scatter radius; particle placement is now authored in Niagara. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta=(ClampMin="0")) float DropScatterRadius = 70.f;
	/** Seconds before an unabsorbed orb disappears; 0 keeps it until it is absorbed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta=(ClampMin="0")) float OrbLifetime = 0.f;
	/** Visual radius of the orb in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual", meta=(ClampMin="1")) float OrbRadius = 18.f;
	/** Emissive tint handed to the orb material's Color parameter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual") FLinearColor OrbColor = FLinearColor(0.15f, 0.65f, 1.f, 1.f);
	/** Optional material override; the orb uses its own self-lit material when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual") TObjectPtr<UMaterialInterface> OrbMaterial;
	/**
	 * Niagara effect used for the orb. When set, the pickup is drawn as this effect instead of the
	 * self-lit sphere; leave it empty to keep the plain sphere.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual") TObjectPtr<UNiagaraSystem> OrbNiagaraSystem;
	/** Emissive multiplier handed to the effect's material, and to the sphere material when used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual", meta=(ClampMin="0")) float OrbGlow = 6.f;
	/** Seconds the absorb effect lives after the pickup is consumed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual", meta=(ClampMin="0")) float AbsorbEffectDuration = 0.35f;
	/** Orbs inside this radius are pulled while the absorb input is held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Absorb", meta=(ClampMin="0", UIMax="3000")) float AbsorbRadius = 800.f;
	/** Pull speed in cm/s; the orb covers the gap over time instead of teleporting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Absorb", meta=(ClampMin="1")) float AbsorbPullSpeed = 1600.f;
	/** An orb this close to the anchor counts as absorbed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Absorb", meta=(ClampMin="1")) float AbsorbArriveDistance = 70.f;
	/** Anchor offset from the character origin that orbs fly into (roughly the chest). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Absorb") FVector AbsorbAnchorOffset = FVector(0.f, 0.f, 40.f);
};
