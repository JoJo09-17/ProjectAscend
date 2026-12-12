#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendDevRoleStation.generated.h"

UCLASS()
class PROJECTASCEND_API AAscendDevRoleStation : public AActor
{
    GENERATED_BODY()
public:
    AAscendDevRoleStation();
    UPROPERTY(EditInstanceOnly, Category="Character") TSubclassOf<class AAscendPlayerCharacter> Character;
    UPROPERTY(EditInstanceOnly, Category="Character") FText Label;
    virtual void OnConstruction(const FTransform& Transform) override;
    bool SelectCharacter(APlayerController* Controller) const;
    static bool TryInteract(APlayerController* Controller);
private:
    UPROPERTY() TObjectPtr<class UTextRenderComponent> Sign;
};
