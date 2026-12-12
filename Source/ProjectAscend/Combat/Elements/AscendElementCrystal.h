#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendElementCrystal.generated.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;
class UWidgetComponent;
class AAscendPlayerCharacter;

UCLASS()
class PROJECTASCEND_API UAscendElementCrystalWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<class AAscendElementCrystal> Crystal;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};

/** One persistent selection station. Interaction never consumes the crystal or stacks affinity. */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendElementCrystal : public AActor
{
	GENERATED_BODY()
public:
	AAscendElementCrystal();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crystal") EAscendElement Element = EAscendElement::Fire;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crystal") FLinearColor CrystalColor = FLinearColor(1.f,.2f,.05f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crystal") TObjectPtr<UMaterialInterface> CrystalMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crystal", meta=(ClampMin="50", ClampMax="500")) float InteractionRadius = 220.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crystal") TObjectPtr<UProceduralMeshComponent> CrystalMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crystal") TObjectPtr<UStaticMeshComponent> Pedestal;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crystal") TObjectPtr<UWidgetComponent> Label;
	UFUNCTION(BlueprintCallable, Category="Crystal") bool TryInteract(AAscendPlayerCharacter* Player);
	UFUNCTION(BlueprintPure, Category="Crystal") bool IsInInteractionRange(const AAscendPlayerCharacter* Player) const;
	UFUNCTION(BlueprintPure, Category="Crystal") FText GetCrystalName() const;
	UFUNCTION(BlueprintPure, Category="Crystal") FText GetInteractionPrompt() const;
	static AAscendElementCrystal* FindNearest(const AAscendPlayerCharacter* Player);
	/** Editor verification uses the same Enhanced Input action as physical gamepad A. */
	UFUNCTION(BlueprintCallable, Category="Crystal|Editor", meta=(WorldContext="WorldContext"))
	static bool InjectInteractionInput(UObject* WorldContext, bool bPressed);
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
private:
	void BuildCrystal();
};
