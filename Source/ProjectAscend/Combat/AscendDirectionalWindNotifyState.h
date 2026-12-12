#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AscendDirectionalWindNotifyState.generated.h"

class UAscendWindMotorProfile;

/** A reusable authored force window, independent of attacks and skeletal motion sampling. */
UCLASS(meta=(DisplayName="Directional Wind"))
class PROJECTASCEND_API UAscendDirectionalWindNotifyState : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UAscendDirectionalWindNotifyState();
    /** A Directional motor DA supplies strength, shape, extent and falloff. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Directional Wind") TObjectPtr<UAscendWindMotorProfile> MotorProfile;
    /** Unit direction is calculated automatically; the box's local X axis follows this vector. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Directional Wind") FVector Direction=FVector::ForwardVector;
    /** Origin relative to the actor, in cm. Follows actor position and rotation throughout the window. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Directional Wind") FVector Offset=FVector::ZeroVector;
    /** True: fixed world direction, e.g. (0,0,-1) always points down. False: actor-local direction. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Directional Wind") bool bWorldSpaceDirection=false;
    virtual FString GetNotifyName_Implementation() const override { return TEXT("Directional Wind"); }
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
    virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
};
