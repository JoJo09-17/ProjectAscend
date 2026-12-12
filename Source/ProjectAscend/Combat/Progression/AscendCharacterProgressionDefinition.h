#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendCharacterProgressionDefinition.generated.h"

UENUM(BlueprintType)
enum class EAscendProgressionRewardKind : uint8 { Normal, Elite, Boss };

/** Permanent character experience and scroll drop tuning, independent of dungeon-run upgrades. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendCharacterProgressionDefinition : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="1", ClampMax="1000")) int32 MaxLevel = 20;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="1", ClampMax="1000000")) int32 BaseExperienceToLevel = 100;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="0", ClampMax="1000000")) int32 ExperiencePerLevel = 50;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rewards", meta=(ClampMin="0", ClampMax="1000000")) int32 NormalExperience = 20;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rewards", meta=(ClampMin="0", ClampMax="1000000")) int32 EliteExperience = 60;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rewards", meta=(ClampMin="0", ClampMax="1000000")) int32 BossExperience = 200;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drops", meta=(ClampMin="0", ClampMax="1")) float NormalDropChance = .08f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drops", meta=(ClampMin="0", ClampMax="1")) float EliteDropChance = .25f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drops", meta=(ClampMin="0", ClampMax="1")) float BossDropChance = .75f;

    UFUNCTION(BlueprintPure, Category="Progression") bool IsValidDefinition() const;
    UFUNCTION(BlueprintPure, Category="Progression") int32 GetLevelForExperience(int64 Experience) const;
    /** Cumulative experience needed to enter this level; requested levels clamp to 1..MaxLevel. */
    UFUNCTION(BlueprintPure, Category="Progression") int64 GetExperienceForLevel(int32 Level) const;
    /** Experience required for this level's bar, or zero at the level cap / for an invalid level. */
    UFUNCTION(BlueprintPure, Category="Progression") int64 GetExperienceToNextLevel(int32 Level) const;
    UFUNCTION(BlueprintPure, Category="Progression") int64 GetRewardExperience(EAscendProgressionRewardKind Kind) const;
    UFUNCTION(BlueprintPure, Category="Progression") float GetDropChance(EAscendProgressionRewardKind Kind) const;
};
