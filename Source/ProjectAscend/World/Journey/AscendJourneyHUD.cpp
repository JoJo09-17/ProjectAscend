#include "World/Journey/AscendJourneyHUD.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

TSharedRef<SWidget> UAscendJourneyHUD::RebuildWidget() { return SNew(SSpacer); }
void UAscendJourneyHUD::NativeConstruct()
{
    Super::NativeConstruct(); SetIsFocusable(false); SetVisibility(ESlateVisibility::HitTestInvisible); ForceVolatile(true);
}
int32 UAscendJourneyHUD::NativePaint(const FPaintArgs& Args,const FGeometry& Geometry,const FSlateRect& Cull,FSlateWindowElementList& Draw,int32 Layer,const FWidgetStyle& Style,bool bEnabled) const
{
    const int32 Base=Super::NativePaint(Args,Geometry,Cull,Draw,Layer,Style,bEnabled);
    if(!Director || Director->GetMenu()!=EAscendJourneyMenu::None) { return Base; }
    const FVector2D View=Geometry.GetLocalSize(); if(View.X<500 || View.Y<400) { return Base; }
    const FLinearColor Ink(.92,.95,.9),Gold(.95,.78,.42),Teal(.3,.8,.72),Panel(.018,.035,.045,.88);
    const auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
    auto Box=[&](FVector2D P,FVector2D Size,FLinearColor Color)
        { FSlateDrawElement::MakeBox(Draw,Base+1,Geometry.ToPaintGeometry(Size,FSlateLayoutTransform(P)),White,ESlateDrawEffect::None,Color); };
    // PaintGeometry must include the requested position for text as well as boxes.
    auto Label=[&](FVector2D P,const FString& Value,int32 Font,FLinearColor Color)
        { FSlateDrawElement::MakeText(Draw,Base+3,Geometry.ToPaintGeometry(FVector2D(650,28),FSlateLayoutTransform(P)),Value,FCoreStyle::GetDefaultFontStyle("Regular",Font),ESlateDrawEffect::None,Color); };
    auto Line=[&](const TArray<FVector2D>& P,FLinearColor Color,float Width)
        { if(P.Num()>1) { FSlateDrawElement::MakeLines(Draw,Base+2,Geometry.ToPaintGeometry(),P,ESlateDrawEffect::None,Color,true,Width); } };
    if(Director->IsDungeonMap())
    {
        Label(FVector2D(View.X*.5-210,18),TEXT("侧殿遗迹 · [Esc] 主动撤离 · [I] / [Menu] 查看构筑"),13,Gold);
        return Base+4;
    }
    TArray<FString> Objectives; Director->GetObjectivesText().ToString().ParseIntoArrayLines(Objectives);
    const FVector2D ObjectiveSize(FMath::Min(560.,View.X*.48),38.+Objectives.Num()*23.);
    Box(FVector2D(16,16),ObjectiveSize,Panel); Box(FVector2D(16,16),FVector2D(3,ObjectiveSize.Y),Gold);
    for(int32 I=0;I<Objectives.Num();++I) { Label(FVector2D(29,27+I*23),Objectives[I],I==0?19:13,I==0?Gold:Ink); }
    if(!Director->IsDungeonMap())
    {
        const bool bLarge=Director->IsExpandedMap();
        const FVector2D MapSize(bLarge?FMath::Min(680.,View.X*.6):300.,bLarge?FMath::Min(490.,View.Y*.57):245.);
        const FVector2D Origin(View.X-MapSize.X-16,16);
        Box(Origin,MapSize,Panel); Label(Origin+FVector2D(14,12),bLarge?TEXT("天穹庭旅图 · 固定旅路与探索支路"):TEXT("旅图 · M / Tab / View 展开"),13,Gold);
        const auto Points=Director->GetVisiblePoints(); const auto Path=Director->GetMainPathWorld();
        FBox2D Bounds(ForceInit);
        for(const auto& P:Path) { Bounds+=FVector2D(P.X,P.Y); }
        for(const auto& P:Points) { const FVector W=Director->GetPointWorldLocation(P.PointId); Bounds+=FVector2D(W.X,W.Y); }
        auto* PC=GetOwningPlayer(); const APawn* Pawn=PC?PC->GetPawn<APawn>():nullptr;
        if(Pawn) { Bounds+=FVector2D(Pawn->GetActorLocation().X,Pawn->GetActorLocation().Y); }
        if(Bounds.bIsValid)
        {
            const FVector2D Extent=Bounds.GetSize()+FVector2D(1800,1800);
            const double Scale=FMath::Min((MapSize.X-44)/FMath::Max(Extent.Y,2000.),(MapSize.Y-85)/FMath::Max(Extent.X,2000.));
            auto Project=[&](FVector W) { const FVector2D D=FVector2D(W.X,W.Y)-Bounds.GetCenter(); return Origin+MapSize*.5+FVector2D(D.Y,-D.X)*Scale+FVector2D(0,13); };
            TArray<FVector2D> Route; for(const auto& P:Path) { Route.Add(Project(P)); } Line(Route,Teal,2.5f);
            for(const auto& Branch:Director->GetBranchPathsWorld())
            {
                TArray<FVector2D> Spur; for(const auto& P:Branch) { Spur.Add(Project(P)); }
                Line(Spur,FLinearColor(.6,.77,.7),1.5f);
            }
            for(const auto& Point:Points)
            {
                const FVector2D P=Project(Director->GetPointWorldLocation(Point.PointId));
                FName CompletionId=Point.PointId;
                if(Point.Kind==EAscendJourneyPointKind::Dungeon && Director->Definition)
                    for(const auto& Entry:Director->Definition->Dungeons)
                        if(Entry.EntrancePointId==Point.PointId) { CompletionId=Entry.DungeonId; break; }
                const bool bDone=Director->GetJourney() && Director->GetJourney()->HasFlag(CompletionId);
                FString Glyph=TEXT("◇"); FLinearColor Color=bDone?Teal:Gold;
                switch(Point.Kind)
                {
                case EAscendJourneyPointKind::Camp:Glyph=TEXT("△");break;
                case EAscendJourneyPointKind::Repair:Glyph=bDone?TEXT("✓"):TEXT("+ ");break;
                case EAscendJourneyPointKind::Dungeon:Glyph=TEXT("◆");break;
                case EAscendJourneyPointKind::Descent:Glyph=TEXT("↓");break;
                case EAscendJourneyPointKind::Return:Glyph=TEXT("↑");break;
                default:Glyph=TEXT("·");break;
                }
                Label(P-FVector2D(7,9),Glyph,16,Color);
                if(bLarge) { Label(P+FVector2D(12,-8),Point.Title.ToString(),11,Color); }
            }
            if(Pawn) { const FVector2D P=Project(Pawn->GetActorLocation()); Box(P-FVector2D(3,3),FVector2D(6,6),Ink); }
        }
        Label(Origin+FVector2D(14,MapSize.Y-25),TEXT("△旅站  +修复  ◆遗迹  ↓降阶  ·记录"),11,Ink);
    }
    const FText Hint=Director->GetInteractionText();
    if(!Hint.IsEmpty())
    {
        const FVector2D P(View.X*.5-260,View.Y-265); Box(P,FVector2D(520,76),Panel);
        TArray<FString> Lines; Hint.ToString().ParseIntoArrayLines(Lines);
        for(int32 I=0;I<Lines.Num() && I<2;++I) { Label(P+FVector2D(15,12+27*I),Lines[I],I==0?17:13,I==0?Gold:Ink); }
    }
    const FString Status=Director->GetStatusText().ToString();
    const int32 StatusColumns=FMath::Max(16,FMath::FloorToInt((ObjectiveSize.X-26.)/13.));
    const int32 StatusRows=FMath::Min(3,FMath::DivideAndRoundUp(Status.Len(),StatusColumns));
    for(int32 I=0;I<StatusRows;++I) { Label(FVector2D(29,ObjectiveSize.Y+42+I*20),Status.Mid(I*StatusColumns,StatusColumns),13,Ink); }
    Label(FVector2D(29,ObjectiveSize.Y+48+StatusRows*20),TEXT("[Esc] / [Menu] 旅程菜单 · 永久进度自动保存"),12,Gold);
    return Base+4;
}

TSharedRef<SWidget> UAscendJourneyMenu::RebuildWidget()
{
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.005,.012,.025,.93)).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox).WidthOverride(760).HeightOverride(560)
            [SNew(SBorder).Padding(28).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.025,.05,.075))
                [SAssignNew(Content,SVerticalBox)]]];
}
void UAscendJourneyMenu::Refresh()
{
    if(!Content || !Director) { return; }
    Selected=0; AcceptAfter=FPlatformTime::Seconds()+.2; NextAnalogAt=AcceptAfter;
    Content->ClearChildren();
    Content->AddSlot().AutoHeight().Padding(0,0,0,20)[SNew(STextBlock).Text(Director->GetMenuTitle()).Font(FCoreStyle::GetDefaultFontStyle("Bold",27)).ColorAndOpacity(FLinearColor(.95,.78,.42))];
    Content->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[SNew(STextBlock).Text(Director->GetMenuDescription()).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle("Regular",17)).ColorAndOpacity(FLinearColor(.9,.94,.94))]];
    for(int32 I=0;I<Director->GetMenuEntryCount();++I)
        Content->AddSlot().AutoHeight().Padding(0,8)[SNew(SButton).IsFocusable(false).ContentPadding(15).ButtonColorAndOpacity_UObject(this,&ThisClass::ChoiceColor,I).OnClicked_UObject(this,&ThisClass::Select,I)
            [SNew(STextBlock).Text(Director->GetMenuEntryTitle(I)).Font(FCoreStyle::GetDefaultFontStyle("Bold",18)).ColorAndOpacity(FLinearColor::White)]];
    Content->AddSlot().AutoHeight().Padding(0,20,0,0)[SNew(STextBlock).Text(FText::FromString(TEXT("↑↓ / 左摇杆选择   A / Enter确认   B / Esc返回"))).Font(FCoreStyle::GetDefaultFontStyle("Regular",12)).ColorAndOpacity(FLinearColor(.6,.75,.8))];
}
FSlateColor UAscendJourneyMenu::ChoiceColor(int32 Index) const { return FSlateColor(Selected==Index?FLinearColor(.24,.29,.19):FLinearColor(.07,.13,.17)); }
FReply UAscendJourneyMenu::Select(int32 Index)
{
    if(Director && FPlatformTime::Seconds()>=AcceptAfter) { Director->ChooseMenuEntry(Index); }
    return FReply::Handled();
}
FReply UAscendJourneyMenu::NativeOnPreviewKeyDown(const FGeometry&,const FKeyEvent& Event)
{
    if(!Director || Event.IsRepeat()) { return FReply::Handled(); }
    const FKey Key=Event.GetKey();
    if(Key==EKeys::Escape || Key==EKeys::Gamepad_FaceButton_Right || Key==EKeys::Gamepad_Special_Right)
    {
        if(Director->GetMenu()==EAscendJourneyMenu::ConfirmNew) { Director->ChooseMenuEntry(0); }
        else { Director->CloseMenu(); }
    }
    else if(Key==EKeys::Enter || Key==EKeys::Gamepad_FaceButton_Bottom) { Select(Selected); }
    else if(Key==EKeys::Up || Key==EKeys::W || Key==EKeys::Gamepad_DPad_Up) { Selected=(Selected+Director->GetMenuEntryCount()-1)%FMath::Max(1,Director->GetMenuEntryCount()); }
    else if(Key==EKeys::Down || Key==EKeys::S || Key==EKeys::Gamepad_DPad_Down) { Selected=(Selected+1)%FMath::Max(1,Director->GetMenuEntryCount()); }
    return FReply::Handled();
}
FReply UAscendJourneyMenu::NativeOnKeyUp(const FGeometry&,const FKeyEvent&) { return FReply::Handled(); }
FReply UAscendJourneyMenu::NativeOnAnalogValueChanged(const FGeometry&,const FAnalogInputEvent& Event)
{
    if(Director && Event.GetKey()==EKeys::Gamepad_LeftY && FMath::Abs(Event.GetAnalogValue())>.55f && FPlatformTime::Seconds()>=NextAnalogAt)
    {
        Selected=(Selected+(Event.GetAnalogValue()>0?Director->GetMenuEntryCount()-1:1))%FMath::Max(1,Director->GetMenuEntryCount()); NextAnalogAt=FPlatformTime::Seconds()+.22;
    }
    return FReply::Handled();
}
