#pragma once

#include "Combat/CharacterConfig/AscendCharacterProfile.h"
#include "AscendSlimeProfile.generated.h"

/** A complete enemy configuration for the procedural, skeleton-free slime. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendSlimeProfile : public UAscendEnemyCharacterProfile
{
	GENERATED_BODY()
public:
	UAscendSlimeProfile() { MaxWalkSpeed = 220.f; MaxAcceleration = 900.f; }

	// Fluid settings are copied to the simulation before BeginPlay initializes particles.
	/** Initial particles per Slime. Applies on spawn; fewer particles reduce volume and detail. Fusion preserves the combined particle count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Quality", meta=(ClampMin="128", ClampMax="8192")) int32 ParticleCount = 2048;
	/** Use GPU simulation and surface reconstruction when supported. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Quality") bool bUseGPU = true;
	/** World centimeters per simulation unit. Increase to enlarge a lower-particle body. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Shape", meta=(ClampMin="1", ClampMax="100")) float SimScale = 12.f;
	/** Simulation gravity; negative pulls down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="-10", ClampMax="10")) float Gravity = -5.f;
	/** Resistance to relative particle motion; higher values make the fluid more viscous. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0", ClampMax="100")) float ViscosityStrength = 12.f;
	/** Cohesion pulling the body together; higher values resist spreading. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0.1", ClampMax="100")) float Concentration = 32.f;
	/** Resting dome height in simulation units, scaled with particle volume. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Shape", meta=(ClampMin="0.5", ClampMax="10")) float RestHeight = 3.2f;
	/** Vertical restoring force that helps the body regain its dome. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0", ClampMax="50")) float UpwardRestore = 14.f;
	/** Fraction of particles belonging to the body core. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0.05", ClampMax="0.9")) float CoreFraction = .35f;
	/** How strongly the core resists attack impulses. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0", ClampMax="1")) float CoreImpulseResistance = .05f;
	/** Tangential friction against terrain and solid colliders. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Collision", meta=(ClampMin="0", ClampMax="1")) float ColliderFriction = .3f;
	/** Soft ceiling above the moving capsule, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Shape", meta=(ClampMin="50", ClampMax="500")) float MaxBodyHeightWorld = 200.f;
	/** Additional splash per unit of landing impact speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0", ClampMax="2")) float LandingSquashStrength = .06f;
	/** Seconds of soft recovery after a landing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0", ClampMax="6")) float LandingSettleDuration = 2.8f;
	/** Cohesion while the attack pose deliberately spreads the body. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0", ClampMax="100")) float SpreadConcentration = 4.f;
	/** Seconds to reform after spreading. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Dynamics", meta=(ClampMin="0.2", ClampMax="4")) float SpreadRecoverDuration = 1.4f;
	/** Density isovalue for the rendered surface. Also affects fragment connectivity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Surface", meta=(ClampMin="0.05", ClampMax="5")) float Threshold = 1.f;
	/** Use anisotropic reconstruction to smooth stretched fluid shapes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Surface") bool bUseAnisotropic = true;
	/** Minimum density-cell count for a controlled fragment; tune lower for low-particle bodies. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Surface", meta=(ClampMin="1", ClampMax="1024")) int32 MinFragmentCells = 40;
	/** Cooldown for cuts that do not explicitly ignore cooldown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Split", meta=(ClampMin="0", ClampMax="10")) float SplitCooldown = 1.f;
	/** Width of the blade separation region in world centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fluid|Split", meta=(ClampMin="1", ClampMax="200")) float CutPlaneWidth = 40.f;

	/** Fallback health when no ability-set initializer or default attribute effect is authored. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Stats", meta=(ClampMin="1")) float MaxHealth = 80.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|AI", meta=(ClampMin="100")) float AwarenessRadius = 1800.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fusion") bool bEnableFusion = true;
	/** Maximum three-dimensional distance between the two actor centers. Both profiles must allow it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Fusion", meta=(ClampMin="0", Units="cm")) float FusionRadius = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Hop", meta=(ClampMin="0.05", Units="s")) float HopRestDuration = .45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Hop", meta=(ClampMin="0.01", Units="s")) float HopWindupDuration = .18f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Hop", meta=(ClampMin="1", Units="cm/s")) float HopHorizontalSpeed = 280.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Hop", meta=(ClampMin="1", Units="cm/s")) float HopVerticalSpeed = 360.f;
	/** Query-only combat volume; movement keeps its compact collision capsule. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Collision", meta=(ClampMin="1")) float HurtboxRadius = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Collision", meta=(ClampMin="1")) float HurtboxHalfHeight = 90.f;
	/** Small margin around each visible fragment, without spanning the empty space between fragments. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Collision", meta=(ClampMin="0", Units="cm")) float HitProxyPadding = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Attack", meta=(ClampMin="1")) float AttackDistance = 170.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Attack", meta=(ClampMin="0")) float AttackDamage = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Attack", meta=(ClampMin="0.01")) float AttackWindup = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Attack", meta=(ClampMin="0.01")) float AttackRecovery = .4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Attack", meta=(ClampMin="0.1")) float AttackCooldown = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Attack", meta=(ClampMin="1")) float HitRadius = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Attack", meta=(ClampMin="0")) float HitForwardOffset = 75.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Reaction", meta=(ClampMin="0")) float HitStunDuration = .25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Reaction", meta=(ClampMin="1")) float HitSplitRadius = 100.f;
	/** Physical velocity added on every hit, including while splitting is on cooldown (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Reaction", meta=(ClampMin="0", Units="cm/s")) float HitImpulseSpeed = 180.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Reaction", meta=(ClampMin="0")) float HitSplitStrength = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Reaction") bool bCutOnBladeHits = true;
	/** Each confirmed blade strike may cut; ordinary impact impulses always remain independent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Reaction") bool bBladeCutsIgnoreCooldown = true;
	/** Maximum horizontal separation of the damage capsule from the controlled soft-body center. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Simulation", meta=(ClampMin="10")) float MaxAnchorDistance = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Presentation") TObjectPtr<class UMaterialInterface> SlimeMaterial;
	/** Same timed material-controller layer used by other enemies; applied to the visible fluid surface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Presentation") TObjectPtr<class UAscendMaterialController> HitReactionMaterial;
	/** Multiplies the attacker's existing confirmed-hit rumble and camera impulse, without adding a second impulse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Presentation", meta=(ClampMin="0", ClampMax="3")) float HitFeedbackScale = 1.25f;
	/** Keep the visual body simulating briefly after combat/collision stop, so the fatal impact remains visible. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Presentation", meta=(ClampMin="0", Units="s")) float DeathImpactDuration = .4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Slime|Presentation", meta=(ClampMin="0.1")) float DeathLifetime = 3.f;
};
