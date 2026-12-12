#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AscendBuildWidget.generated.h"

class UAscendRoguelikeRunComponent;
class SVerticalBox;
class SScrollBox;

/** One focusable modal for entry selection, room rewards, build inspection and the result. */
UCLASS()
class PROJECTASCEND_API UAscendBuildWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void InitializeRun(UAscendRoguelikeRunComponent* InRun);
    void Refresh();
    UFUNCTION(BlueprintPure, Category="Build|UI") int32 GetSelectedIndex() const { return SelectedIndex; }
    UFUNCTION(BlueprintPure, Category="Build|UI") float GetChoiceScrollOffset() const;
    UFUNCTION(BlueprintPure, Category="Build|UI") bool IsSelectedChoiceFullyVisible() const;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnAnalogValueChanged(const FGeometry& Geometry, const FAnalogInputEvent& Event) override;
    virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
    void MoveSelection(int32 Direction);
    void ScrollSelectionIntoView();
    void ActivateSelection();
    FReply ClickEntry(int32 Index);
    FSlateColor ChoiceColor(int32 Index) const;

    UPROPERTY(Transient) TWeakObjectPtr<UAscendRoguelikeRunComponent> Run;
    TSharedPtr<SVerticalBox> Content;
    TSharedPtr<SScrollBox> DetailsScroll;
    TSharedPtr<SScrollBox> ChoicesScroll;
    TArray<TSharedPtr<SWidget>> ChoiceWidgets;
    int32 SelectedIndex = 0;
    bool bKeyboardNavigation = false;
    double AcceptAfter = 0.;
    double NextAnalogAt = 0.;
};
