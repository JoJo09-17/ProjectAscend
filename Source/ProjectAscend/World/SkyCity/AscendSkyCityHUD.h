#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AscendSkyCityHUD.generated.h"

class AAscendSkyCityDungeon;
struct FAscendSkyRoom;

/** Lightweight navigation overlay; never captures input or replaces the existing combat HUD. */
UCLASS()
class PROJECTASCEND_API UAscendSkyCityHUD : public UUserWidget
{
	GENERATED_BODY()
public:
	UPROPERTY(Transient) TObjectPtr<AAscendSkyCityDungeon> Dungeon;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Sky City|Map") bool bExpandedMap = false;
	UFUNCTION(BlueprintCallable, Category="Sky City|Map") void ToggleExpandedMap();
	UFUNCTION(BlueprintPure, Category="Sky City|Build") FText GetBuildHintText() const;
	UFUNCTION(BlueprintPure, Category="Sky City|Build") FText GetResourceHintText() const;
	UFUNCTION(BlueprintPure, Category="Sky City|Travel") FText GetPortalHintText() const;

	/** Pure projection/layout helpers also used by automation tests. */
	static FVector2D ProjectToMapAxes(const FVector2D& Delta, const FVector2D& CameraForward);
	static FVector2D ComputePanelSize(const FVector2D& ViewportSize, bool bExpanded);
	static bool CanRevealRoomType(const FAscendSkyRoom& Room);
	/** Fit only discovered islands on the active floor; other floors never affect zoom. */
	static FBox2D ComputeKnownBounds(const TArray<FAscendSkyRoom>& Rooms, const FVector2D& Origin, const FVector2D& CameraForward, int32 FloorIndex);
protected:
	virtual void NativeConstruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual int32 NativePaint(const FPaintArgs& Args,const FGeometry& AllottedGeometry,const FSlateRect& MyCullingRect,FSlateWindowElementList& OutDrawElements,int32 LayerId,const FWidgetStyle& InWidgetStyle,bool bParentEnabled) const override;
	int32 PaintPortalNavigation(const FGeometry& Geometry,FSlateWindowElementList& Draw,int32 Layer) const;
};
