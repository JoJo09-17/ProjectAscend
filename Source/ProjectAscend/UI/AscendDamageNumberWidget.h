#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendDamageNumberWidget.generated.h"

class UAscendElementUIProfile;
class UMaterialInstanceDynamic;

/** One viewport overlay paints all active hits; it never captures focus or hit testing. */
UCLASS()
class PROJECTASCEND_API UAscendDamageNumberWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UAscendDamageNumberWidget(const FObjectInitializer& ObjectInitializer);
	void SetUIProfile(UAscendElementUIProfile* NewProfile);
	UFUNCTION(BlueprintPure, Category="Elements|Damage UI") int32 GetRenderedDamageNumberCount() const { return LastPaintedNumberCount; }
protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId,
		const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
private:
	UPROPERTY(Transient) TObjectPtr<UAscendElementUIProfile> Profile;
	UPROPERTY(Transient) TMap<EAscendElement, TObjectPtr<UMaterialInstanceDynamic>> IconMaterials;
	mutable int32 LastPaintedNumberCount = 0;
};
