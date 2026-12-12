#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "Combat/Progression/AscendCharacterProgressionDefinition.h"
#include "AscendCharacterProfile.generated.h"

/** Shared combatant data only. Player and enemy authoring use distinct derived asset types. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendCharacterProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="01 Base") TObjectPtr<class UAscendAbilitySet> AbilitySet;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="01 Base") TSubclassOf<class UGameplayEffect> DefaultAttributes;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="01 Base") FGameplayTag DeathAbilityTag;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="02 Combat", meta=(GetDisallowedClasses="GetDisallowedCombatClasses")) TObjectPtr<class UAscendMeleeProfile> CombatProfile;
    /** The player asset picker excludes AI-only combat implementations. */
    UFUNCTION() TArray<UClass*> GetDisallowedCombatClasses() const;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="03 Elements") TObjectPtr<class UAscendElementProfile> ElementProfile;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="03 Elements") EAscendElement InitialElement = EAscendElement::None;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="03 Elements") TObjectPtr<class UAscendEnergyProfile> EnergyProfile;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="03 Elements") bool bCanAbsorbEnergy = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="03 Elements") bool bDropsEnergyOnDeath = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="04 Presentation") TObjectPtr<class UAscendCharacterWindProfile> WindProfile;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="04 Presentation") FAscendFeedbackImpulse HitLanded;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="04 Presentation") FAscendFeedbackImpulse FinisherHitLanded;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="04 Presentation") FAscendFeedbackImpulse DamageTaken;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="04 Presentation") FAscendFeedbackImpulse Death;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="04 Presentation") float CameraShakeScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="04 Presentation") float RumbleScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="05 Movement") float MaxWalkSpeed = 600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="05 Movement") float MaxAcceleration = 2048.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="05 Movement") float BrakingDecelerationWalking = 2048.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="05 Movement") float GroundFriction = 8.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="05 Movement") float JumpZVelocity = 420.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="05 Movement") float AirControl = .05f;

};


/** Player professions: Saber, Archer and Fighter. No monster-specific settings. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendPlayerCharacterProfile : public UAscendCharacterProfile
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="06 Player") TSoftObjectPtr<class UAscendPlayer3CProfile> Player3CProfile;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="06 Player") TObjectPtr<class UInputMappingContext> InputMapping;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="06 Player") bool bSmoothCameraFollow = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="06 Player") bool bCameraCollision = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="06 Player") float CameraFollowSpeed = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="06 Player") float CameraFollowMaxDistance = 150.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="06 Player") float CameraArmLength = 800.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="06 Player") float CameraFOV = 90.f;
};

/** AI combatants, including dummy, dragon and elemental emissary. No player input/camera settings. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendEnemyCharacterProfile : public UAscendCharacterProfile
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="07 Rewards") bool bGrantsCharacterRewards = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="07 Rewards") EAscendProgressionRewardKind CharacterRewardKind = EAscendProgressionRewardKind::Normal;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="02 Combat") TObjectPtr<class UAscendDragonProfile> DragonProfile;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="02 Combat") TObjectPtr<class UAscendEmissaryProfile> EmissaryProfile;
};
