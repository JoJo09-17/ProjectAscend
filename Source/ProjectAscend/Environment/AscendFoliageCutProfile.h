#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendFoliageCutProfile.generated.h"

/** Physical blade contact tuning. Visual debris never carries gameplay elements. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendFoliageCutProfile : public UDataAsset
{
 GENERATED_BODY()
public:
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cut", meta=(ClampMin="0.05",ClampMax="0.95")) float RemainingHeightFraction=.25f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="0")) float MaximumFeetGroundDistance=55.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="1")) float MaximumBladeGroundHeight=220.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="1")) float MaximumReach=350.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="1")) float MaximumGroundHeightDifference=125.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="1")) float GroundContactTolerance=22.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="1")) float OcclusionHeight=25.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="1")) float MaximumSweepTravel=500.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="1")) float SweepSampleSpacing=8.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Performance", meta=(ClampMin="50")) float SpatialCellSize=150.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Performance", meta=(ClampMin="0.1")) float DiscoveryInterval=1.f;
};
