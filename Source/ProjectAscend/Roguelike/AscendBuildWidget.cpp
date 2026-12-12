#include "Roguelike/AscendBuildWidget.h"

#include "Roguelike/AscendRoguelikeRunComponent.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void UAscendBuildWidget::InitializeRun(UAscendRoguelikeRunComponent* InRun)
{
    Run = InRun;
    SetIsFocusable(true);
    SetVisibility(ESlateVisibility::Visible);
}

TSharedRef<SWidget> UAscendBuildWidget::RebuildWidget()
{
    return SNew(SBorder)
        .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(.006f, .01f, .025f, .91f))
        .HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox).WidthOverride(820.f).HeightOverride(650.f)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(.025f, .04f, .075f, 1.f)).Padding(28.f)
                [SAssignNew(Content, SVerticalBox)]]];
}

void UAscendBuildWidget::Refresh()
{
    if (!Content.IsValid() || !Run.IsValid()) { return; }
    Content->ClearChildren();
    ChoiceWidgets.Reset();
    ChoicesScroll.Reset();
    SelectedIndex = 0;
    AcceptAfter = FPlatformTime::Seconds() + .18;
    NextAnalogAt = AcceptAfter;
    const auto* Flow = Run.Get();
    const bool bBuildSelection = Flow->GetScreen() == EAscendBuildScreen::BuildSelection;
    const bool bReward = Flow->GetScreen() == EAscendBuildScreen::Reward;
    Content->AddSlot().AutoHeight().Padding(0, 0, 0, 18)
        [SNew(STextBlock).Text(Flow->GetTitle()).Font(FCoreStyle::GetDefaultFontStyle("Bold", 27))
            .ColorAndOpacity(FLinearColor(1.f, .75f, .34f))];
    TSharedRef<SScrollBox> Details = SAssignNew(DetailsScroll, SScrollBox)
            + SScrollBox::Slot()
            [SNew(STextBlock).Text(Flow->GetDescription()).AutoWrapText(true)
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
                .ColorAndOpacity(FLinearColor(.83f, .88f, .95f))];
    if (bBuildSelection || bReward)
    {
        // Short instructions should not consume the space reserved for selectable cards.
        Content->AddSlot().AutoHeight().Padding(0, 0, 0, 16)
            [SNew(SBox).MaxDesiredHeight(96.f)[Details]];
    }
    else { Content->AddSlot().FillHeight(1.f).Padding(0, 0, 0, 16)[Details]; }

    TSharedRef<SVerticalBox> Choices = SNew(SVerticalBox);
    if (bBuildSelection)
    {
        Content->AddSlot().FillHeight(1.f)
            [SAssignNew(ChoicesScroll, SScrollBox) + SScrollBox::Slot()[Choices]];
    }
    else if (bReward) { Content->AddSlot().FillHeight(1.f)[Choices]; }
    else { Content->AddSlot().AutoHeight()[Choices]; }
    for (int32 Index = 0; Index < Flow->GetEntryCount(); ++Index)
    {
        TSharedRef<SVerticalBox> Label = SNew(SVerticalBox);
        Label->AddSlot().AutoHeight()
            [SNew(STextBlock).Text(Flow->GetEntryTitle(Index)).WrapTextAt(700.f)
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 19)).ColorAndOpacity(FLinearColor::White)];
        const FText Description = Flow->GetEntryDescription(Index);
        if (!Description.IsEmpty())
        {
            Label->AddSlot().AutoHeight().Padding(0, 7, 0, 0)
                [SNew(STextBlock).Text(Description).WrapTextAt(700.f)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(FLinearColor(.86f, .9f, .96f))];
        }
        TSharedRef<SButton> Button = SNew(SButton).IsFocusable(false).ContentPadding(FMargin(18, 13))
                .HAlign(HAlign_Fill).VAlign(VAlign_Center)
                .ButtonColorAndOpacity_UObject(this, &ThisClass::ChoiceColor, Index)
                .OnHovered_Lambda([this, Index]() { if (!bKeyboardNavigation) { SelectedIndex = Index; } })
                .OnClicked_UObject(this, &ThisClass::ClickEntry, Index)
                [Label];
        ChoiceWidgets.Add(Button);
        if (bReward) { Choices->AddSlot().FillHeight(1.f).Padding(0, 0, 0, 9)[Button]; }
        else { Choices->AddSlot().AutoHeight().Padding(0, 0, 0, 9)[Button]; }
    }
    const bool bBuildView = Flow->GetScreen() == EAscendBuildScreen::BuildView;
    Content->AddSlot().AutoHeight().Padding(0, 10, 0, 0)
        [SNew(STextBlock).Text(FText::FromString(bBuildView
            ? TEXT("↑↓ / 左右摇杆 / 滚轮查看    A / Enter 返回    B / Esc / I 关闭")
            : TEXT("↑↓ / 左摇杆选择    A / Enter 确认    右摇杆 / 滚轮查看详情")))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).ColorAndOpacity(FLinearColor(.55f, .65f, .77f))];
    ScrollSelectionIntoView();
}

FSlateColor UAscendBuildWidget::ChoiceColor(int32 Index) const
{
    return FSlateColor(Index == SelectedIndex ? FLinearColor(.29f, .24f, .13f, 1.f) : FLinearColor(.085f, .13f, .2f, 1.f));
}

void UAscendBuildWidget::MoveSelection(int32 Direction)
{
    bKeyboardNavigation = true;
    const int32 Count = Run.IsValid() ? Run->GetEntryCount() : 0;
    if (Count > 0)
    {
        SelectedIndex = (SelectedIndex + Direction + Count) % Count;
        ScrollSelectionIntoView();
    }
}

FReply UAscendBuildWidget::NativeOnMouseMove(const FGeometry& Geometry,const FPointerEvent& Event)
{
    if (!Event.GetCursorDelta().IsNearlyZero())
    {
        bKeyboardNavigation = false;
        for (int32 Index = 0; Index < ChoiceWidgets.Num(); ++Index)
        {
            if (ChoiceWidgets[Index] && ChoiceWidgets[Index]->IsHovered()) { SelectedIndex = Index; break; }
        }
    }
    return Super::NativeOnMouseMove(Geometry,Event);
}

void UAscendBuildWidget::ScrollSelectionIntoView()
{
    if (ChoicesScroll && ChoiceWidgets.IsValidIndex(SelectedIndex))
    {
        // Endpoints use the final laid-out extent, including wrapped descriptions.
        // Several navigation events can arrive before Slate has arranged the rows.
        if (SelectedIndex == 0) { ChoicesScroll->ScrollToStart(); }
        else if (SelectedIndex == ChoiceWidgets.Num() - 1) { ChoicesScroll->ScrollToEnd(); }
        else { ChoicesScroll->ScrollDescendantIntoView(ChoiceWidgets[SelectedIndex], false, EDescendantScrollDestination::IntoView, 8.f); }
    }
}

float UAscendBuildWidget::GetChoiceScrollOffset() const
{
    return ChoicesScroll ? ChoicesScroll->GetScrollOffset() : 0.f;
}

bool UAscendBuildWidget::IsSelectedChoiceFullyVisible() const
{
    if (!ChoicesScroll || !ChoiceWidgets.IsValidIndex(SelectedIndex)) { return false; }
    const FGeometry& View = ChoicesScroll->GetCachedGeometry();
    const FGeometry& Choice = ChoiceWidgets[SelectedIndex]->GetCachedGeometry();
    const FVector2D Top = View.AbsoluteToLocal(Choice.GetAbsolutePosition());
    const FVector2D Bottom = View.AbsoluteToLocal(Choice.LocalToAbsolute(Choice.GetLocalSize()));
    return View.GetLocalSize().Y > 0.f && Top.Y >= -1.f && Bottom.Y <= View.GetLocalSize().Y + 1.f;
}

void UAscendBuildWidget::ActivateSelection()
{
    if (Run.IsValid() && FPlatformTime::Seconds() >= AcceptAfter) { Run->ChooseEntry(SelectedIndex); }
}

FReply UAscendBuildWidget::ClickEntry(int32 Index)
{
    SelectedIndex = Index;
    ActivateSelection();
    return FReply::Handled();
}

FReply UAscendBuildWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (!Run.IsValid()) { return FReply::Handled(); }
    const FKey Key = Event.GetKey();
    const bool bInspect = Run->GetScreen() == EAscendBuildScreen::BuildView;
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::I || Key == EKeys::Gamepad_Special_Right)
    {
        if (bInspect && !Event.IsRepeat()) { Run->CloseBuildView(); }
    }
    else if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
    {
        if (!Event.IsRepeat()) { ActivateSelection(); }
    }
    else if (Key == EKeys::PageDown || Key == EKeys::PageUp)
    {
        const TSharedPtr<SScrollBox> Scroll = ChoicesScroll ? ChoicesScroll : DetailsScroll;
        if (Scroll) { Scroll->SetScrollOffset(FMath::Max(0.f, Scroll->GetScrollOffset() + (Key == EKeys::PageDown ? 220.f : -220.f))); }
    }
    else if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up
        || Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down)
    {
        const int32 Direction = (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up) ? -1 : 1;
        if (bInspect && DetailsScroll) { DetailsScroll->SetScrollOffset(FMath::Max(0.f, DetailsScroll->GetScrollOffset() + Direction * 70.f)); }
        else { MoveSelection(Direction); }
    }
    // Consume every key while modal, including jump/attack keys and map toggles.
    return FReply::Handled();
}

FReply UAscendBuildWidget::NativeOnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
    return FReply::Handled();
}

FReply UAscendBuildWidget::NativeOnAnalogValueChanged(const FGeometry& Geometry, const FAnalogInputEvent& Event)
{
    if (!Run.IsValid()) { return FReply::Handled(); }
    const double Now = FPlatformTime::Seconds();
    const FKey Key = Event.GetKey();
    const float Value = Event.GetAnalogValue();
    if (Key == EKeys::Gamepad_RightY && FMath::Abs(Value) > .25f)
    {
        const TSharedPtr<SScrollBox> Scroll = ChoicesScroll ? ChoicesScroll : DetailsScroll;
        if (Scroll) { Scroll->SetScrollOffset(FMath::Max(0.f, Scroll->GetScrollOffset() - Value * 16.f)); }
    }
    else if (Key == EKeys::Gamepad_LeftY)
    {
        if (FMath::Abs(Value) < .25f) { NextAnalogAt = Now; }
        else if (FMath::Abs(Value) > .55f && Now >= NextAnalogAt)
        {
            const int32 Direction = Value > 0.f ? -1 : 1;
            if (Run->GetScreen() == EAscendBuildScreen::BuildView && DetailsScroll)
            {
                DetailsScroll->SetScrollOffset(FMath::Max(0.f, DetailsScroll->GetScrollOffset() + Direction * 70.f));
            }
            else { MoveSelection(Direction); }
            NextAnalogAt = Now + .2;
        }
    }
    return FReply::Handled();
}
