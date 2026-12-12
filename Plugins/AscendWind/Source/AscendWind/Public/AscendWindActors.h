#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendWindActors.generated.h"

class UAscendWindFieldComponent;
class UAscendWindMotorComponent;

/** Place one near the local view. The component follows the first local player by default. */
UCLASS(BlueprintType, Blueprintable)
class ASCENDWIND_API AAscendWindFieldActor : public AActor
{
    GENERATED_BODY()
public:
    AAscendWindFieldActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wind") TObjectPtr<UAscendWindFieldComponent> Field;
};

/** Place or attach a motor; its local X axis is the directional / vortex axis. */
UCLASS(BlueprintType, Blueprintable)
class ASCENDWIND_API AAscendWindMotorActor : public AActor
{
    GENERATED_BODY()
public:
    AAscendWindMotorActor();
    virtual void BeginPlay() override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wind") TObjectPtr<UAscendWindMotorComponent> Motor;
};
