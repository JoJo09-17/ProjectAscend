#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AscendJourneyHUD.generated.h"

class AAscendJourneyDirector;
class SVerticalBox;

UCLASS()
class PROJECTASCEND_API UAscendJourneyHUD : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<AAscendJourneyDirector> Director;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual int32 NativePaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool) const override;
};

/** Focused pause/camp dialog; every modal input is consumed, including releases. */
UCLASS()
class PROJECTASCEND_API UAscendJourneyMenu : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<AAscendJourneyDirector> Director;
    void Refresh();
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry&,const FKeyEvent&) override;
    virtual FReply NativeOnKeyUp(const FGeometry&,const FKeyEvent&) override;
    virtual FReply NativeOnAnalogValueChanged(const FGeometry&,const FAnalogInputEvent&) override;
private:
    FReply Select(int32 Index);
    FSlateColor ChoiceColor(int32 Index) const;
    TSharedPtr<SVerticalBox> Content;
    int32 Selected=0;
    double AcceptAfter=0.,NextAnalogAt=0.;
};
