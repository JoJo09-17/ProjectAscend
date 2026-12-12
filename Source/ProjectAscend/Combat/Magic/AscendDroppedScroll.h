#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendDroppedScroll.generated.h"

class UAscendSpellbookSubsystem;
class UAscendMagicScrollDefinition;

/** Ground loot: ownership is committed only by explicit interaction. */
UCLASS()
class PROJECTASCEND_API AAscendDroppedScroll : public AActor
{
    GENERATED_BODY()
public:
    AAscendDroppedScroll();
    void InitializeScroll(UAscendSpellbookSubsystem* InBook, UAscendMagicScrollDefinition* InScroll);
    UPROPERTY(EditAnywhere, Category="Scroll Pickup", meta=(ClampMin="50")) float PickupRadius = 220.f;
    UFUNCTION(BlueprintPure, Category="Scroll Pickup") UAscendMagicScrollDefinition* GetScroll() const { return Scroll; }
    UFUNCTION(BlueprintCallable, Category="Scroll Pickup") bool TryCollect(APawn* Player);
    static AAscendDroppedScroll* FindFocused(const UObject* Context);
    static bool TryInteract(const UObject* Context);
private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<class USceneComponent> Scene;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Parchment;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> TopRoll;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> BottomRoll;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UTextRenderComponent> Label;
    UPROPERTY(Transient) TObjectPtr<UAscendSpellbookSubsystem> Book;
    UPROPERTY(Transient) TObjectPtr<UAscendMagicScrollDefinition> Scroll;
};
