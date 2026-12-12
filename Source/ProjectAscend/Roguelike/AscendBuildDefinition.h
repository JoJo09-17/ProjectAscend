#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/AscendMeleeProfile.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "Roguelike/AscendBuildTypes.h"
#include "AscendBuildDefinition.generated.h"

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendBuildUpgrade : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade") FName UpgradeId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade", meta=(MultiLine="true")) FText Description;
    /** Concrete total effect at each rank. Missing or empty entries use Description. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade", meta=(MultiLine="true")) TArray<FText> RankDescriptions;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade") FName Branch;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade", meta=(ClampMin="1", ClampMax="2", EditCondition="!bCapstone")) int32 MaxRank = 2;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade") bool bCapstone = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade", meta=(ClampMin="0")) int32 RequiredBranchRanks = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade") TArray<FAscendBuildPrerequisite> Prerequisites;
    /** X is the total effect at rank one; Y is the total effect at rank two, not an extra increment. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Upgrade") TMap<FName, FVector2D> Parameters;

    UFUNCTION(BlueprintPure, Category="Build") int32 GetEffectiveMaxRank() const { return bCapstone ? 1 : MaxRank; }
    UFUNCTION(BlueprintPure, Category="Build") float GetParamValue(FName Key, int32 Rank) const;
    UFUNCTION(BlueprintPure, Category="Build") FText GetRankDescription(int32 Rank) const;
};

/** BuildId is the identity; multiple builds may share both a profession and an element. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendBuildDefinition : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build") FName BuildId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build", meta=(MultiLine="true")) FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build") EAscendCombatProfileStyle CombatStyle = EAscendCombatProfileStyle::Saber;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build") EAscendElement Element = EAscendElement::Fire;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build") TSubclassOf<UAscendBuildRuntime> RuntimeClass;
    /** Opt-in scene-resource rules; independent of BuildId and RuntimeClass. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build|Scene Elements") TObjectPtr<class UAscendElementResourceProfile> SceneResourceProfile;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build") TArray<TObjectPtr<UAscendBuildUpgrade>> Upgrades;

    UFUNCTION(BlueprintPure, Category="Build") bool IsValidDefinition() const;
    UFUNCTION(BlueprintPure, Category="Build") bool IsEligibleFor(AActor* Actor) const;
    UFUNCTION(BlueprintPure, Category="Build") UAscendBuildUpgrade* FindUpgrade(FName UpgradeId) const;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendBuildCatalog : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build") TArray<TObjectPtr<UAscendBuildDefinition>> Builds;
    UFUNCTION(BlueprintPure, Category="Build") TArray<UAscendBuildDefinition*> GetEligibleBuilds(AActor* Actor) const;
};
