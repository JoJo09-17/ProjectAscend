#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "Styling/SlateBrush.h"
#include "AscendElementAffinityWidget.generated.h"

class STextBlock;
class UAscendElementUIProfile;
class UMaterialInstanceDynamic;

/** Read-only view of the owning player's five current elemental stat bonuses. */
UCLASS()
class PROJECTASCEND_API UAscendElementAffinityWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UAscendElementAffinityWidget(const FObjectInitializer& ObjectInitializer);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Elements|UI") TObjectPtr<UAscendElementUIProfile> VisualProfile;
	/** All five affinities use percentage points in [0,100]. */
	UFUNCTION(BlueprintPure, Category="Elements|UI") float GetAffinityValue(EAscendElement Element) const;
	UFUNCTION(BlueprintPure, Category="Elements|UI") FText GetAffinityText(EAscendElement Element) const;
	/** Actual text attribute of the rendered row, also useful for PIE UI verification. */
	UFUNCTION(BlueprintPure, Category="Elements|UI") FText GetDisplayedAffinityText(EAscendElement Element) const;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	bool IsSelected(EAscendElement Element) const;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> GlyphMaterials;
	TMap<EAscendElement, FSlateBrush> GlyphBrushes;
	TMap<EAscendElement, TSharedPtr<STextBlock>> ValueLabels;
};
