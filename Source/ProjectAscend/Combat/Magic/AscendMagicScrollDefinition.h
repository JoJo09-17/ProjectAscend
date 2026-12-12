#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "Combat/Magic/AscendScrollProfession.h"
#include "AscendMagicScrollDefinition.generated.h"

class UTexture2D;
class UAscendProjectileProfile;
class UNiagaraSystem;
class UMaterialInterface;
class UAscendCharacterProgressionDefinition;

UENUM(BlueprintType)
enum class EAscendScrollExecution : uint8 { Projectile, Pulse, Heal, Passive, WeaponAttack, HeavyImpactField, WaterMirage, RainArrow, WaterCurtain, BlastStep, FireThread };

/** Percent fields use percentage points: 5 means 5%. AttackSpeed is additive to the base 1.0. */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendScrollPassiveBonuses
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float MaxHealth = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float MaxMana = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Damage = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float AttackSpeed = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SpellPowerPercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SpellCostPercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SpellCooldownPercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float ProjectileSpeedPercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SpellRangePercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float SpellRadiusPercent = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float HealingPercent = 0.f;
    bool IsValid() const;
    bool HasAttributeBonuses() const;
    bool Equals(const FAscendScrollPassiveBonuses& Other) const;
    void Add(const FAscendScrollPassiveBonuses& Other);
};

/** A scroll teaches one permanent spell. All casting and presentation tuning lives here. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendMagicScrollDefinition : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scroll") FName SpellId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scroll", meta=(ClampMin="1", ClampMax="5")) int32 MaxRank = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Passive") bool bArrowMechanic = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scroll") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scroll", meta=(MultiLine=true)) FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scroll", meta=(MultiLine=true)) FText Inscription;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scroll") EAscendElement Element = EAscendElement::Wind;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scroll") EAscendScrollProfession Profession = EAscendScrollProfession::Common;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scroll") int32 ProfessionRevision = 0;
    bool SupportsProfession(EAscendScrollProfession Value) const { return Profession == EAscendScrollProfession::Common || Profession == Value; }
    /** WeaponAttack resolves this stage against the current role's retargeted combat profile. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon") bool bWeaponHeavy = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="0",ClampMax="3")) int32 WeaponStage = 0;
    /** Bonus per preceding normal combo stage; consumes the chain when the skill starts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="0",ClampMax="100")) float ComboPowerPercent = 0.f;
    /** Per confirmed contact. SingleAttack skills never pay the ordinary Rush's per-punch cost. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="0",ClampMax="4")) float HitFeedbackScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="0",ClampMax="0.1")) float HitStopSeconds = 0.f;
    /** Repeated fist contacts inside the authored damage window, in montage time. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="1",ClampMax="4")) int32 ContactPulses = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon", meta=(ClampMin="0.1")) float ContactInterval = .15f;
    /** Archer rewards maintaining distance at impact; no bonus through cover. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Archery", meta=(ClampMin="0")) float LongRangeThreshold = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Archery", meta=(ClampMin="0",ClampMax="100")) float LongRangePowerPercent = 0.f;
    /** A minimum eligibility level; reaching it never grants this scroll by itself. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Progression", meta=(ClampMin="1")) int32 RequiredLevel = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Progression", meta=(ClampMin="0")) float DropWeight = 1.f;
    bool SupportsElement(EAscendElement Value) const { return bArrowMechanic || Element == Value; }
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TSoftObjectPtr<UTexture2D> Icon;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell") EAscendScrollExecution Execution = EAscendScrollExecution::Projectile;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Passive") FAscendScrollPassiveBonuses PassiveBonuses;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="0.01")) float EnergyCost = 15.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="0.05")) float CooldownSeconds = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="0.05")) float GlobalCooldownSeconds = .2f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="0.01")) float Power = 30.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="1")) float Range = 1600.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="1")) float Radius = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="1")) float ProjectileSpeed = 1800.f;
    /** Each projectile deals Power; the entire fan pays EnergyCost and cooldown once. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Projectile", meta=(ClampMin="1", ClampMax="7")) int32 ProjectileCount = 1;
    /** Total horizontal fan angle. One projectile always follows the central aim. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Projectile", meta=(ClampMin="0", ClampMax="90")) float ProjectileSpreadDegrees = 0.f;
    bool UsesGroundArrow() const { return Execution == EAscendScrollExecution::WaterMirage || Execution == EAscendScrollExecution::RainArrow || Execution == EAscendScrollExecution::WaterCurtain || Execution == EAscendScrollExecution::BlastStep || Execution == EAscendScrollExecution::FireThread; }
    UPROPERTY(EditAnywhere, Category="Spell|Fire Arrow") bool bKindling = false;
    UPROPERTY(EditAnywhere, Category="Spell|Fire Arrow") float FireSeconds = 5.f;
    UPROPERTY(EditAnywhere, Category="Spell|Fire Arrow") float BurnPower = 4.f;
    UPROPERTY(EditAnywhere, Category="Spell|Fire Arrow") float SpreadInterval = 1.f;
    UPROPERTY(EditAnywhere, Category="Spell|Fire Arrow", meta=(ClampMin="1",ClampMax="6")) int32 SeedLimit = 3;
    UPROPERTY(EditAnywhere, Category="Spell|Fire Arrow") TObjectPtr<UNiagaraSystem> FireWriter;
    UPROPERTY(EditAnywhere, Category="Spell|Fire Arrow") TObjectPtr<UNiagaraSystem> IgnitionFX;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step", meta=(ClampMin="1")) float RetreatSpeed = 640.f;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step", meta=(ClampMin="1")) float RetreatLift = 385.f;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step") TObjectPtr<UNiagaraSystem> BlastImpactFX;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step") TObjectPtr<UNiagaraSystem> RetreatTrailFX;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step", meta=(ClampMin="0.01")) float BlastImpactScale = 1.6f;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step", meta=(ClampMin="0.05", Units="s")) float BlastImpactDuration = .62f;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step") float TrailHeight = 18.f;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step", meta=(ClampMin="1")) float VolleyRadius = 24.f;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step", meta=(ClampMin="0.01")) float VolleyPowerScale = .65f;
    UPROPERTY(EditAnywhere, Category="Spell|Blast Step", meta=(ClampMin="1")) float VolleyAimDistance = 650.f;
    UPROPERTY(EditAnywhere, Category="Spell|Rain") float RainSpeedScale = .6f;
    UPROPERTY(EditAnywhere, Category="Spell|Curtain") float CurtainHeight = 220.f;
    UPROPERTY(EditAnywhere, Category="Spell|Curtain") float CurtainSeconds = 4.f;
    UPROPERTY(EditAnywhere, Category="Spell|Curtain") float WaveSpeed = 850.f;
    UPROPERTY(EditAnywhere, Category="Spell|Curtain") float WaveDistance = 650.f;
    UPROPERTY(EditAnywhere, Category="Spell|Mirage", meta=(ClampMin="0.1")) float MirageLifetime = 4.f;
    UPROPERTY(EditAnywhere, Category="Spell|Mirage", meta=(ClampMin="1")) float LureRadius = 800.f;
    UPROPERTY(EditAnywhere, Category="Spell|Mirage", meta=(ClampMin="0.05",ClampMax="1")) float MirageSpeedScale = .55f;
    UPROPERTY(EditAnywhere, Category="Spell|Mirage", meta=(ClampMin="0.1")) float MirageSlowSeconds = 2.f;
    /** Physical water-arrow ricochets. Independent of instantaneous spell chaining. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Wave Skip", meta=(ClampMin="0",ClampMax="6")) int32 WaveSkips = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Wave Skip", meta=(ClampMin="0.1",ClampMax="2")) float BubbleSeconds = 1.2f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Wave Skip", meta=(ClampMin="1")) float BubbleLiftCm = 85.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Wave Skip") TObjectPtr<UMaterialInterface> BubbleMaterial;
    /** Zero preserves the self-centered pulse. Positive offsets require a reachable ground point within Range. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Pulse", meta=(ClampMin="0")) float PulseForwardOffset = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell") bool bPierceEnemies = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell") bool bReturnsToCaster = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="0")) float ArcWidth = 180.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell") bool bCanInterruptLightAttack = true;
    /** Generator migration version; later editor tuning is preserved. */
    UPROPERTY(EditDefaultsOnly, Category="Spell", AdvancedDisplay) int32 MechanicsRevision = 0;
    /** Fixed ground field: Power is damage per pulse; zero damage is selected explicitly. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Field", meta=(ClampMin="1", ClampMax="12")) int32 PulseCount = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Field", meta=(ClampMin="0.1")) float PulseInterval = .75f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Field", meta=(ClampMin="0")) float InitialDelay = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Field") bool bAreaDealsDamage = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Field", meta=(ClampMin="0")) float AreaHealing = 0.f;
    /** Signed horizontal velocity: negative pulls toward the impact/field center. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Impact") float RadialVelocity = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Impact", meta=(ClampMin="0", ClampMax="2")) float StaggerSeconds = 0.f;
    /** Healing uses actual health removed, so shields/overkill cannot generate extra healing. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Impact", meta=(ClampMin="0", ClampMax="1")) float DrainFraction = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Chain", meta=(ClampMin="0", ClampMax="6")) int32 ChainTargets = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Chain", meta=(ClampMin="1")) float ChainRadius = 450.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell|Chain", meta=(ClampMin="0.1", ClampMax="1")) float ChainFalloff = .75f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<UAscendProjectileProfile> ProjectileProfile;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<UNiagaraSystem> CastNiagara;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation")
    TSubclassOf<class AAscendBakedVolumeSmoke> ImpactVolumeClass;

    UPROPERTY(EditAnywhere, Category="Heavy Impact Field", meta=(ClampMin="1")) int32 PullUnlockRank = 1;
    UPROPERTY(EditAnywhere, Category="Heavy Impact Field", meta=(ClampMin="0")) float FinalExplosionPower = 0.f;
    UPROPERTY(EditAnywhere, Category="Heavy Impact Field") TObjectPtr<UNiagaraSystem> FinalExplosionFX;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<UNiagaraSystem> FieldNiagara;

    UPROPERTY(EditAnywhere, Category="Presentation") TObjectPtr<class UAnimMontage> FieldCastMontage;

    // World scale per centimetre of gameplay radius, calibrated against FireVortexPreview.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation")
    FVector ImpactVolumeScalePerRadius = FVector(.025, .025, .0175);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<UMaterialInterface> SpellMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") FLinearColor Tint = FLinearColor(.35f, .85f, .65f);
    UFUNCTION(BlueprintPure, Category="Scroll") bool IsValidDefinition() const;
    UFUNCTION(BlueprintPure, Category="Scroll") bool IsPassive() const { return Execution == EAscendScrollExecution::Passive || Execution == EAscendScrollExecution::HeavyImpactField; }
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendScrollRewardBundle
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FName> ScrollIds;
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendScrollCompletionReward
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) int32 RequiredCompletions = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FName> ScrollIds;
};

/** Authored, cooked collection. The progression mode assigns every scroll one unlock condition. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendMagicScrollCatalog : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolls") TArray<TObjectPtr<UAscendMagicScrollDefinition>> Scrolls;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolls") TArray<FName> StarterSpells;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolls") TArray<FName> StarterSlots;
    /** When enabled, legacy discoveries/libraries cannot bypass these completion requirements. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Progression") bool bUnlockByDungeonCompletions = false;
    /** Mutually exclusive with completion unlocks. Only actual drops grant non-starter scrolls. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Progression") bool bUnlockByLevelDrops = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Progression") TObjectPtr<UAscendCharacterProgressionDefinition> ProgressionProfile;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Progression") TArray<FAscendScrollCompletionReward> CompletionRewards;
    /** Fixed Journey record/repair/dungeon IDs -> guaranteed discoveries. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolls") TMap<FName, FName> DiscoveryRewards;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolls") TMap<FName, FAscendScrollRewardBundle> DiscoveryBundles;
    UFUNCTION(BlueprintPure, Category="Scrolls") UAscendMagicScrollDefinition* FindScroll(FName SpellId) const;
    /** Zero for starters, a positive threshold for completion rewards, INDEX_NONE for unassigned/unknown IDs. */
    UFUNCTION(BlueprintPure, Category="Progression") int32 GetRequiredCompletions(FName SpellId) const;
    UFUNCTION(BlueprintPure, Category="Progression") int32 GetRequiredLevel(FName SpellId) const;
    UFUNCTION(BlueprintPure, Category="Progression") bool IsStarterScroll(FName SpellId) const;
    UFUNCTION(BlueprintPure, Category="Scrolls") bool IsValidCatalog() const;
};
