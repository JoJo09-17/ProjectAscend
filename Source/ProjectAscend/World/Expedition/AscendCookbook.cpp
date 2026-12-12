#include "World/Expedition/AscendCookbook.h"
#include "World/Expedition/AscendExpedition.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "HAL/PlatformFileManager.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace
{
const FName Items[]={TEXT("Berry"),TEXT("Gel"),TEXT("SlimeMucus"),TEXT("SaltedMeat")};
const TCHAR* Labels[]={TEXT("野果"),TEXT("凝露"),TEXT("史莱姆粘液"),TEXT("盐渍肉")};
const FVector2D Anchors[]={{.16,.40},{.84,.40},{.84,.85},{.16,.85}};
const FLinearColor Ink=FLinearColor::FromSRGBColor(FColor(68,55,40));
const FLinearColor Cream=FLinearColor::FromSRGBColor(FColor(239,226,188));
const FButtonStyle& PaperButton()
{
    static const FButtonStyle Style=FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor::White,2.f,Ink,1.f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(1,.91,.72),2.f,Ink,2.f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.87,.70,.46),2.f,Ink,2.f))
        .SetDisabled(FSlateRoundedBoxBrush(FLinearColor(.72,.66,.53),2.f,Ink,.6f));
    return Style;
}
FSlateFontInfo ScriptFont(int Size,bool Body=false)
{
#if PLATFORM_WINDOWS
    const FString Path=FPaths::Combine(FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")),TEXT("Fonts"),Body?TEXT("simfang.ttf"):TEXT("simkai.ttf"));
    if(FPaths::FileExists(Path))return FSlateFontInfo(Path,Size);
#endif
    return FCoreStyle::GetDefaultFontStyle("Regular",Size);
}
FText Txt(const FString& S){return FText::FromString(S);}
}
void SAscendCookbook::Construct(const FArguments&, AAscendExpedition* InDirector)
{
    Director=InDirector;
    Scene=MakeUnique<FCookpotScene>(InDirector->CookpotMaterial,InDirector->CookpotCel,InDirector->SaltedMeatMesh);
    Brush.SetResourceObject(Scene->Texture()); Brush.ImageSize=FVector2D(720,330);
    ResetParticles(FVector(4.08,.29,1.1));
    auto Layout=SNew(SVerticalBox);
    auto Header=SNew(SHorizontalBox);
    Header->AddSlot().FillWidth(1)[SNew(STextBlock).Text(Txt(TEXT("营地炊事"))).Font(ScriptFont(31)).ColorAndOpacity(Ink)];
    Header->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8,0)[SNew(STextBlock).Text(Txt(TEXT("旧厨房 ／ 柴火灶"))).Font(ScriptFont(16)).ColorAndOpacity(Ink)];
    for(bool Sky:{true,false})
        Header->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4,0)[SNew(SCheckBox).IsChecked(ECheckBoxState::Checked)
        .OnCheckStateChanged_Lambda([this,Sky](ECheckBoxState S){(Sky?bSky:bFire)=S==ECheckBoxState::Checked;})
        [SNew(STextBlock).Text(Txt(Sky?TEXT("天光"):TEXT("炉火"))).Font(ScriptFont(13,true)).ColorAndOpacity(Ink)]];
    Layout->AddSlot().AutoHeight().Padding(18,8)[Header];
    auto Canvas=SNew(SConstraintCanvas);
    Canvas->AddSlot().Anchors(FAnchors(0,0,1,1)).Offset(FMargin(0))[SNew(SImage).Image(&Brush)];
    for(int32 I=0;I<4;++I){
        Canvas->AddSlot().Anchors(FAnchors(Anchors[I].X,Anchors[I].Y)).Offset(FMargin(0)).AutoSize(true)
        [SAssignNew(Cards[I],SButton).ButtonStyle(&PaperButton()).ButtonColorAndOpacity(Cream).ForegroundColor(Ink)
        .IsEnabled_Lambda([this,I]{return CanAdd(I);}).OnClicked_Lambda([this,I]{Add(I,FVector2D::ZeroVector);return FReply::Handled();})
        [SNew(STextBlock).Font(ScriptFont(17)).ColorAndOpacity(Ink).Text_Lambda([this,I]{return Txt(FString::Printf(TEXT("%s × %d"),Labels[I],Available(I)));})]];
    }
    Board=Canvas;
    Layout->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(330)[Canvas]];
    auto Actions=SNew(SHorizontalBox);
    auto Button=[&](const TCHAR* Title,FOnClicked Click){auto B=SNew(SButton).ButtonStyle(&PaperButton()).ButtonColorAndOpacity(Cream).OnClicked(Click)
        [SNew(STextBlock).Text(Txt(Title)).Font(ScriptFont(16)).ColorAndOpacity(Ink)];Actions->AddSlot().AutoWidth().Padding(3)[B];return B;};
    auto Remove=Button(TEXT("X 撤回"),FOnClicked::CreateSP(this,&SAscendCookbook::Undo));
    Remove->SetEnabled(TAttribute<bool>::CreateLambda([this]{return Director.IsValid()&&!Director->Ingredients.IsEmpty();}));
    Finish=Button(TEXT("烹饪装包"),FOnClicked::CreateLambda([this]{return Cook(TEXT("烹饪并装包"));}));
    auto Eat=Button(TEXT("做好就吃"),FOnClicked::CreateLambda([this]{return Cook(TEXT("做好就吃"));}));
    Finish->SetEnabled(TAttribute<bool>::CreateLambda([this]{return Director.IsValid()&&!Director->Ingredients.IsEmpty();}));Eat->SetEnabled(TAttribute<bool>::CreateLambda([this]{return Director.IsValid()&&!Director->Ingredients.IsEmpty();}));
    Back=Button(TEXT("B 返回"),FOnClicked::CreateLambda([this]{if(Director.IsValid())Director->CloseService();return FReply::Handled();}));
    Actions->AddSlot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[SNew(STextBlock).Font(ScriptFont(16)).ColorAndOpacity(Ink)
      .Text_Lambda([this]{return Txt(FString::Printf(TEXT("锅中 %d / 3"),Director.IsValid()?Director->Ingredients.Num():0));})];
    Layout->AddSlot().AutoHeight().Padding(10,4)[Actions];
    auto Recipes=SNew(SHorizontalBox);
    for(const TCHAR* Name:{TEXT("凝露果羹"),TEXT("烤凝露"),TEXT("暖果茶"),TEXT("史莱姆浓汤"),TEXT("炙盐肉排")}){
        const FString Recipe=FString(TEXT("照谱烹饪"))+Name;
        Recipes->AddSlot().AutoWidth().Padding(3,0)[SNew(SButton).ButtonStyle(&PaperButton()).ButtonColorAndOpacity(Cream)
        .Visibility_Lambda([this,Recipe]{return Director.IsValid()&&Director->Actions().Contains(Recipe)?EVisibility::Visible:EVisibility::Collapsed;})
        .OnClicked_Lambda([this,Recipe]{return Cook(Recipe);})[SNew(STextBlock).Text(Txt(Recipe)).Font(ScriptFont(13,true)).ColorAndOpacity(Ink)]];
    }
    Layout->AddSlot().AutoHeight().Padding(10,0)[Recipes];
    Layout->AddSlot().AutoHeight().Padding(14,6)[SNew(STextBlock).Font(ScriptFont(14,true)).ColorAndOpacity(Ink)
      .Text_Lambda([this]{return Txt(Director.IsValid()&&!Director->Message.IsEmpty()?Director->Message:TEXT("将食材拖进锅里　／　A 投料　X 撤回　Y 选择出锅"));})];
    ChildSlot[SNew(SBorder).Padding(2).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink)
      [SNew(SBorder).Padding(2).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Cream)[SNew(SBox).WidthOverride(720)[Layout]]]];
}
int32 SAscendCookbook::Available(int32 I) const{
    if(!Director.IsValid())return 0;
    int32 Count=Director->ItemCount(Items[I]);for(FName Item:Director->Ingredients)if(Item==Items[I])--Count;
    return FMath::Max(0,Count);
}
bool SAscendCookbook::CanAdd(int32 I) const{return Director.IsValid()&&Director->Ingredients.Num()<3&&Available(I)>0&&(I!=2||!Director->Ingredients.Contains(Items[2]));}
void SAscendCookbook::FocusIngredient(int32 Preferred){
    for(int32 N=0;N<4;++N){const int32 I=(Preferred+N)%4;if(CanAdd(I)){FSlateApplication::Get().SetUserFocus(0,Cards[I],EFocusCause::Navigation);return;}}
    FSlateApplication::Get().SetUserFocus(0,Finish->IsEnabled()?Finish:Back,EFocusCause::Navigation);
}
void SAscendCookbook::ResetParticles(FVector C){for(int I=0;I<2;++I){Position[I]=C+FVector((I-.5)*.33,0,(I-.5)*.18);Velocity[I]=FVector::ZeroVector;}}
void SAscendCookbook::Add(int32 I,FVector2D P){
    if(!CanAdd(I)||!Director->Perform(FString(TEXT("投料"))+Labels[I]))return;
    int32 N=Director->Ingredients.Num()-1;
    if(P.IsNearlyZero())P=FVector2D((N-1)*.47,.3);
    Drops[N]=FVector(P.X,I,P.Y);
    if(I==2)ResetParticles(FVector(P.X,1.2,P.Y));
    FocusIngredient(I);
}
FReply SAscendCookbook::Undo(){
    if(Director.IsValid()&&!Director->Ingredients.IsEmpty()){
        FName Id=Director->Ingredients.Pop();if(Id==Items[2])ResetParticles(FVector(4.08,.29,1.1));
        Director->Message=TEXT("已撤回一份食材");FocusIngredient(Id==Items[3]?3:Id==Items[2]?2:Id==Items[1]?1:0);
    }return FReply::Handled();
}
FReply SAscendCookbook::Cook(FString Action){if(Director.IsValid()&&Director->Perform(Action)){ResetParticles(FVector(4.08,.29,1.1));FocusIngredient();}return FReply::Handled();}
FReply SAscendCookbook::OnPreviewKeyDown(const FGeometry&,const FKeyEvent& E){
    if(E.GetKey()==EKeys::Gamepad_FaceButton_Right||E.GetKey()==EKeys::Escape){if(Director.IsValid())Director->CloseService();return FReply::Handled();}
    if(E.GetKey()==EKeys::Gamepad_FaceButton_Left)return E.IsRepeat()?FReply::Handled():Undo();
    if(E.GetKey()==EKeys::Gamepad_FaceButton_Top&&Finish->IsEnabled())return FReply::Handled().SetUserFocus(Finish.ToSharedRef(),EFocusCause::Navigation);
    return FReply::Unhandled();
}
FVector2D SAscendCookbook::BoardPoint(const FPointerEvent& E)const{
    const auto& G=Board->GetCachedGeometry();
    return (G.AbsoluteToLocal(E.GetScreenSpacePosition())/G.GetLocalSize()-FVector2D(.5))*FVector2D(12,5.5);
}
FReply SAscendCookbook::OnPreviewMouseButtonDown(const FGeometry&,const FPointerEvent& E){
    if(E.GetEffectingButton()!=EKeys::LeftMouseButton||!Board->GetCachedGeometry().IsUnderLocation(E.GetScreenSpacePosition()))return FReply::Unhandled();
    Down=BoardPoint(E);bMoved=false;
    Held=FMath::Abs(Down.X)>2.65?(Down.X<0?(Down.Y<0?0:3):Down.Y<0?1:2):INDEX_NONE;
    if(Held>=0&&!CanAdd(Held)){Held=INDEX_NONE;return FReply::Handled();}
    bStir=Held<0&&Director.IsValid()&&Director->Ingredients.Contains(Items[2])&&
        (FVector2D(Position[0].X,Position[0].Z)-Down).Size()<.8;
    if(Held<0&&!bStir)return FReply::Unhandled();
    Hand=FVector(Down.X,bStir?.84:1.15,Down.Y+.15);
    return FReply::Handled().CaptureMouse(SharedThis(this));
}
FReply SAscendCookbook::OnMouseMove(const FGeometry&,const FPointerEvent& E){
    if(!HasMouseCapture())return FReply::Unhandled();auto P=BoardPoint(E);
    bMoved|=(P-Down).Size()>.06;Hand=FVector(P.X,bStir?.84:1.15,P.Y+.15);return FReply::Handled();
}
FReply SAscendCookbook::OnMouseButtonUp(const FGeometry&,const FPointerEvent& E){
    if(E.GetEffectingButton()!=EKeys::LeftMouseButton||!HasMouseCapture())return FReply::Unhandled();
    const FVector2D P=BoardPoint(E);
    if(Held>=0&&(!bMoved||P.Size()<1.8))Add(Held,bMoved?P:FVector2D::ZeroVector);
    return FReply::Handled().ReleaseMouseCapture();
}
void SAscendCookbook::OnMouseCaptureLost(const FCaptureLostEvent&){Held=INDEX_NONE;bStir=false;if(Director.IsValid()&&!Director->Ingredients.Contains(Items[2]))ResetParticles(FVector(4.08,.29,1.1));}
void SAscendCookbook::Simulate(float Dt){
    Scene->StepLiquid(Position,Velocity,Hand,Held==2,bStir,Dt);

}
void SAscendCookbook::Tick(const FGeometry&,double,float Dt){
    if(!Scene||!Director.IsValid())return;
    const bool InPot=Director->Ingredients.Contains(Items[2]);
    if(InPot||Held==2){Accumulator+=FMath::Min(.065f,Dt);while(Accumulator>=SlimePBF::FixedDeltaTime){Simulate(SlimePBF::FixedDeltaTime);Accumulator-=SlimePBF::FixedDeltaTime;}}
    RenderElapsed+=Dt;
    if(RenderElapsed<1.f/30.f)return;
    RenderElapsed=0;
    FVector Props[3];
    for(int I=0;I<3;++I){
        Props[I]=Drops[I];
        const auto& ItemsInPot=Director->Ingredients;
        Props[I].Y=!ItemsInPot.IsValidIndex(I)?-1:ItemsInPot[I]==Items[0]?0:ItemsInPot[I]==Items[1]?1:ItemsInPot[I]==Items[2]?2:3;
    }
    Scene->Draw(Position,Props,Hand,bMoved?Held:-1,FIntVector(Available(0),Available(1),Available(2)>0||InPot),Available(3),bSky,bFire);
}
