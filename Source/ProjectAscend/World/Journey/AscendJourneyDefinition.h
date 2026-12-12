#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendJourneyDefinition.generated.h"

class UWorld;

UENUM(BlueprintType)
enum class EAscendJourneyPointKind : uint8 { Camp, Repair, Dungeon, Descent, Record, Return };

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyPoint
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName PointId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EAscendJourneyPointKind Kind = EAscendJourneyPointKind::Record;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Title;
    /** Chapter-local position; the terrain actor resolves its final ground Z. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Location = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Description;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="50",ClampMax="1000")) float Radius = 250.f;
};

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyDungeon
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName DungeonId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UWorld> Map;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName EntrancePointId;
};

/** One stable chapter. A later region can supply another definition without changing saved IDs. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendJourneyDefinition : public UDataAsset
{
    GENERATED_BODY()
public:
    UAscendJourneyDefinition();
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName ChapterId = TEXT("Tianqiong");
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName RegionId = TEXT("Wind");
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UWorld> WorldMap;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UWorld> DescentMap;
    /** Local to DescentMap, not part of the main chapter's Points array. Also hosts its return interaction. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FAscendJourneyPoint DescentArrivalPoint;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName DescentReturnPointId = TEXT("Gate.MirrorTide");
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName DefaultCampId = TEXT("Camp.WindwayStation");
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> RequiredRepairIds;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> RequiredDungeonIds;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FAscendJourneyPoint> Points;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FAscendJourneyDungeon> Dungeons;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0",ClampMax="1")) float FallDamageFraction = .1f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="100")) float FallRecoveryDepth = 700.f;
    UFUNCTION(BlueprintPure, Category="Journey") bool Validate(FText& OutError) const;
    UFUNCTION(BlueprintPure, Category="Journey") bool FindPoint(FName PointId, FAscendJourneyPoint& OutPoint) const;
    UFUNCTION(BlueprintPure, Category="Journey") bool FindDungeon(FName DungeonId, FAscendJourneyDungeon& OutDungeon) const;
    const FAscendJourneyPoint* GetPoint(FName PointId) const;
    const FAscendJourneyDungeon* GetDungeon(FName DungeonId) const;
};
