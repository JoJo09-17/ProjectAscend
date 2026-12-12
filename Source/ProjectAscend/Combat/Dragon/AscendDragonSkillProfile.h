#pragma once
#include "Engine/DataAsset.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "AscendDragonSkillProfile.generated.h"

UENUM(BlueprintType)
enum class EAscendDragonSkillPattern : uint8 { MeteorRain, WindFan, ThunderField, TidalWave, EarthLine };

/** One replaceable takeoff skill. Gameplay and placeholder visuals share the same geometry. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendDragonSkillProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EAscendDragonSkillPattern Pattern = EAscendDragonSkillPattern::MeteorRain;
	/** Optional derived actor for a future authored skill; null uses the native placeholder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSubclassOf<class AAscendDragonHazard> HazardClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1",ClampMax="32")) int32 Waves = 16;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float Interval = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1",ClampMax="8")) int32 MaxActiveMeteors = 8;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float ScatterMin = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float ScatterMax = 550.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float WarningSeconds = .8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="100")) float SpawnHeight = 1000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="100")) float Speed = 1300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float Radius = 75.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float ImpactRadius = 210.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Damage = 28.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0",ClampMax="10")) float StaggerSeconds = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Knockback = 320.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Knockup = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1",ClampMax="12")) int32 FanCount = 5;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0",ClampMax="180")) float FanAngle = 65.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="100")) float WaveRadius = 1200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="50")) float LineSpacing = 230.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bCancelOnCasterHit = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<class UMaterialInterface> Material;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FAscendFeedbackImpulse ImpactFeedback;
};

USTRUCT(BlueprintType)
struct FAscendDragonRoar
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float KnockbackRadius = 700.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Knockback = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float Knockup = 200.f;
	/** All living players stagger, even outside the knockback radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0",ClampMax="10")) float StaggerSeconds = .85f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float Cooldown = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<class UAnimMontage> PlayerReaction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FAscendFeedbackImpulse Feedback;
};
