#include "UI/AscendCombatHUDWidget.h"
#include "World/Expedition/AscendExpedition.h"
#include "Kismet/GameplayStatics.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Magic/AscendDroppedScroll.h"
#include "UI/AscendCombatHUDProfile.h"
#include "UI/AscendElementUIProfile.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SSpacer.h"

namespace
{
    float SafeValue(float Value) { return FMath::IsFinite(Value) ? FMath::Max(0.f,Value) : 0.f; }
    FLinearColor Alpha(FLinearColor Color, float Opacity) { Color.A *= Opacity; return Color; }
    FString VitalText(float Current, float Maximum)
    {
        return FString::Printf(TEXT("%.0f / %.0f"),Current,Maximum);
    }
}

UAscendCombatHUDWidget::UAscendCombatHUDWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
    SetIsFocusable(false);
    SetVisibility(ESlateVisibility::HitTestInvisible);
    if (FPackageName::DoesPackageExist(TEXT("/Game/UI/Elements/HUD/DA_CombatHUD")))
    {
        static ConstructorHelpers::FObjectFinder<UAscendCombatHUDProfile> Profile(TEXT("/Game/UI/Elements/HUD/DA_CombatHUD"));
        VisualProfile = Profile.Object;
    }
}

TSharedRef<SWidget> UAscendCombatHUDWidget::RebuildWidget()
{
    return SNew(SSpacer);
}

void UAscendCombatHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();
    Expedition=Cast<AAscendExpedition>(UGameplayStatics::GetActorOfClass(this,AAscendExpedition::StaticClass()));
    SetIsFocusable(false);
    SetVisibility(ESlateVisibility::HitTestInvisible);
    ForceVolatile(true);
    if (!VisualProfile) { VisualProfile=UAscendCombatHUDProfile::GetDefaultProfile(); }
    Slots.SetNum(3); Names.SetNum(3); ReadyAt.Init(-1000.,3);
    SlotIcons.SetNum(3); SlotMaterials.SetNum(3); CooldownMaterials.SetNum(3);
    IconBrushes.SetNum(3); CooldownBrushes.SetNum(3);
    for (int32 I=0;I<3;++I)
    {
        if (VisualProfile->GlyphMaterial)
        {
            SlotMaterials[I]=UMaterialInstanceDynamic::Create(VisualProfile->GlyphMaterial,this);
            IconBrushes[I].SetResourceObject(SlotMaterials[I]);
        }
        if (VisualProfile->CooldownMaterial)
        {
            CooldownMaterials[I]=UMaterialInstanceDynamic::Create(VisualProfile->CooldownMaterial,this);
            CooldownBrushes[I].SetResourceObject(CooldownMaterials[I]);
        }
    }
    RefreshFromGameplay();
}

void UAscendCombatHUDWidget::NativeTick(const FGeometry& Geometry,float DeltaTime)
{
    Super::NativeTick(Geometry,DeltaTime);
    RefreshComboFromGameplay();
    RefreshAccumulator+=DeltaTime;
    // Costs and target eligibility are read at 10 Hz; no activation or input is sent by this HUD.
    if (ObservedPawn.Get()!=GetOwningPlayerPawn() || RefreshAccumulator>=.1f)
    {
        RefreshFromGameplay();
        RefreshAccumulator=0.f;
    }
}

void UAscendCombatHUDWidget::RefreshComboFromGameplay()
{
    APawn* Pawn=GetOwningPlayerPawn();
    if (ComboPawn.Get()!=Pawn) { ComboPawn=Pawn; LastComboCombatTime=-1000.; }
    const auto* Combat=Pawn ? Pawn->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
    ComboHint=Combat ? Combat->GetComboHUDState() : FAscendComboHUDState();
    const double Now=GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
    if (ComboHint.bCombatActive) { LastComboCombatTime=Now; }
    const auto* Character=Cast<AAscendCharacterBase>(Pawn);
    if (!VisualProfile || !Pawn || (Character && Character->IsDead()) || ComboHint.Routes.IsEmpty())
    { ComboOpacity=0.f; return; }
    ComboOpacity=1.f-FMath::Clamp(float((Now-LastComboCombatTime-VisualProfile->ComboHideDelay)/
        FMath::Max(.01f,VisualProfile->ComboFadeDuration)),0.f,1.f);
}

FAscendHUDSkillState UAscendCombatHUDWidget::GetDisplayedSkill(int32 InputSlot) const
{
    return Slots.IsValidIndex(InputSlot-1) ? Slots[InputSlot-1] : FAscendHUDSkillState();
}

float UAscendCombatHUDWidget::GetDisplayedCooldownProgress(int32 InputSlot) const
{
    const int32 Index=InputSlot-1;
    return CooldownMaterials.IsValidIndex(Index) && CooldownMaterials[Index]
        ? CooldownMaterials[Index]->K2_GetScalarParameterValue(TEXT("Progress")) : 0.f;
}

FLinearColor UAscendCombatHUDWidget::GetDisplayedGlyphTint(int32 InputSlot) const
{
    const int32 Index=InputSlot-1;
    return SlotMaterials.IsValidIndex(Index) && SlotMaterials[Index]
        ? SlotMaterials[Index]->K2_GetVectorParameterValue(TEXT("ElementColor")) : FLinearColor::Transparent;
}

FLinearColor UAscendCombatHUDWidget::GetDisplayedCooldownTint(int32 InputSlot) const
{
    const int32 Index=InputSlot-1;
    return CooldownMaterials.IsValidIndex(Index) && CooldownMaterials[Index]
        ? CooldownMaterials[Index]->K2_GetVectorParameterValue(TEXT("RingColor")) : FLinearColor::Transparent;
}

FString UAscendCombatHUDWidget::FormatCooldown(float Seconds)
{
    if (!FMath::IsFinite(Seconds) || Seconds<=0.f) { return FString(); }
    if (Seconds<10.f) { return FString::Printf(TEXT("%.1f"),FMath::CeilToInt(Seconds*10.f)/10.f); }
    return FString::FromInt(FMath::CeilToInt(Seconds));
}

float UAscendCombatHUDWidget::CooldownFraction(float Remaining,float Duration)
{
    return FMath::IsFinite(Remaining) && FMath::IsFinite(Duration) && Duration>0.f
        ? FMath::Clamp(Remaining/Duration,0.f,1.f) : 0.f;
}

void UAscendCombatHUDWidget::RefreshProgressionFromGameplay(APawn* Pawn)
{
    const auto* Magic=Pawn ? Pawn->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr;
    auto* Book=Magic ? Magic->GetSpellbook() : nullptr;
    const auto* Catalog=Book ? Book->GetCatalog() : nullptr;
    bHasProgression=Book && Book->IsReady() && Catalog && Catalog->bUnlockByLevelDrops;
    CharacterLevel=bHasProgression ? Book->GetCharacterLevel() : 1;
    ExperienceInLevel=bHasProgression ? Book->GetExperienceInLevel() : 0;
    ExperienceToNextLevel=bHasProgression ? Book->GetExperienceToNextLevel() : 0;
    ExperienceProgress=bHasProgression ? FMath::Clamp(SafeValue(Book->GetExperienceFraction()),0.f,1.f) : 0.f;
    bAtMaxLevel=bHasProgression && Book->IsAtMaxLevel();
    ProgressionSaveError=Book ? Book->GetLastError() : FText::GetEmpty();

    if (ObservedSpellbook.Get()!=Book)
    {
        ObservedSpellbook=Book;
        ObservedRewardRevision=Book ? Book->GetRewardRevision() : 0;
        RewardMessage=FText::GetEmpty();
        RewardMessageAt=-1000.;
    }
    else if (Book && ObservedRewardRevision!=Book->GetRewardRevision())
    {
        ObservedRewardRevision=Book->GetRewardRevision();
        RewardMessage=Book->GetLastRewardMessage();
        // Real time remains monotonic across map travel. Repeated identical rewards still restart the fade.
        RewardMessageAt=FPlatformTime::Seconds();
    }
}

void UAscendCombatHUDWidget::RefreshFromGameplay()
{
    APawn* Pawn=GetOwningPlayerPawn();
    const bool bPawnChanged=ObservedPawn.Get()!=Pawn;
    ObservedPawn=Pawn; bHasPawn=Pawn!=nullptr;
    RefreshProgressionFromGameplay(Pawn);
    if (!VisualProfile || Slots.Num()!=3) { return; }
    const float PreviousHealth=Health;
    Health=MaxHealth=Energy=MaxEnergy=0.f; Element=EAscendElement::None; bAbsorbing=false;
    for (float& Value:Affinities) { Value=0.f; }
    if (Pawn)
    {
        if (auto* ASC=UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Pawn))
        {
            Health=SafeValue(ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()));
            MaxHealth=SafeValue(ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute()));
            Energy=SafeValue(ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()));
            MaxEnergy=SafeValue(ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute()));
        }
        if (const auto* Elements=Pawn->FindComponentByClass<UAscendElementComponent>())
        {
            Element=Elements->GetElement();
            for (int32 I=0;I<5;++I) { Affinities[I]=Elements->GetAffinity(static_cast<EAscendElement>(I+1)); }
            bAbsorbing=Elements->IsAbsorbing();
        }
        else if (const auto* Absorb=Pawn->FindComponentByClass<UAscendEnergyComponent>()) { bAbsorbing=Absorb->IsAbsorbing(); }
    }

    if (!bPawnChanged && Health<PreviousHealth) { LastComboCombatTime=GetWorld()->GetTimeSeconds(); }
    for (int32 I=0;I<3;++I)
    {
        FAscendHUDSkillState Next=UAscendCombatHUDData::QuerySkill(Pawn,I+1);
        const bool bSameSource=!bPawnChanged && Slots[I].SourceAsset==Next.SourceAsset;
        if (bSameSource && Slots[I].CooldownRemaining>0.f && Next.CooldownRemaining<=0.f && Next.bAvailable)
        { ReadyAt[I]=GetWorld()->GetTimeSeconds(); }
        else if (!bSameSource) { ReadyAt[I]=-1000.; }
        const auto* Art=VisualProfile->FindSkillArt(Next.SourceAsset);
        Names[I]=Art && !Art->DisplayName.IsEmpty() ? Art->DisplayName : Next.DisplayName;
        if (!Next.bOccupied) { Names[I]=FText::FromString(TEXT("未装配")); }
        else if (Names[I].IsEmpty()) { Names[I]=FText::FromString(TEXT("术式")); }
        // Only resolve a soft icon when the source or icon reference changes, never on every tick.
        if (!bSameSource || Next.Icon!=Slots[I].Icon || !SlotIcons[I])
        {
            SlotIcons[I]=Art && Art->Icon ? Art->Icon.Get() : Next.Icon.LoadSynchronous();
            if (!SlotIcons[I]) { SlotIcons[I]=VisualProfile->EmptySkillIcon; }
        }
        Slots[I]=MoveTemp(Next);
    }
    RefreshMaterials();
}

void UAscendCombatHUDWidget::RefreshMaterials()
{
    const auto* Elements=VisualProfile->ElementStyle.Get();
    const FLinearColor Tint=Elements && Element!=EAscendElement::None ? Elements->GetStyle(Element).Color : VisualProfile->Parchment;
    for (int32 I=0;I<3;++I)
    {
        const auto* Spell = Cast<UAscendMagicScrollDefinition>(Slots[I].SourceAsset);
        const FLinearColor SlotTint = Spell ? Spell->Tint : Tint;
        if (SlotMaterials[I])
        {
            SlotMaterials[I]->SetTextureParameterValue(TEXT("GlyphTexture"),SlotIcons[I]);
            SlotMaterials[I]->SetVectorParameterValue(TEXT("ElementColor"),SlotTint);
        }
        else { IconBrushes[I].SetResourceObject(SlotIcons[I]); }
        if (CooldownMaterials[I])
        {
            CooldownMaterials[I]->SetScalarParameterValue(TEXT("Progress"),CooldownFraction(Slots[I].CooldownRemaining,Slots[I].CooldownDuration));
            CooldownMaterials[I]->SetVectorParameterValue(TEXT("RingColor"),SlotTint);
        }
    }
}

int32 UAscendCombatHUDWidget::NativePaint(const FPaintArgs& Args,const FGeometry& Geometry,const FSlateRect& CullingRect,
    FSlateWindowElementList& Draw,int32 Layer,const FWidgetStyle& Style,bool bParentEnabled) const
{
    const int32 Base=Super::NativePaint(Args,Geometry,CullingRect,Draw,Layer,Style,bParentEnabled);
    if (!VisualProfile || !bHasPawn || Slots.Num()!=3 || !FSlateApplication::IsInitialized()) { return Base; }
    const FVector2D Size=Geometry.GetLocalSize();
    if (Size.X<1. || Size.Y<1.) { return Base; }
    const double Scale=FMath::Min3(static_cast<double>(FMath::Clamp(VisualProfile->HUDScale,.5f,1.5f)),Size.X/1100.,Size.Y/620.);
    const FVector2D Canvas=Size/Scale;
    const double Edge=FMath::Clamp(VisualProfile->EdgePadding,8.f,100.f);
    const bool bDrawExperience=bHasProgression && VisualProfile->bShowExperienceBar;
    const double ExperienceHeight=FMath::Clamp(VisualProfile->ExperienceBarHeight,2.f,24.f);
    const double ExperienceBottom=FMath::Clamp(VisualProfile->ExperienceBottomPadding,0.f,100.f);
    const int32 ExperienceFontSize=FMath::Clamp(VisualProfile->ExperienceFontSize,8,24);
    // Allow for the minimum on-screen font size when the entire HUD is scaled down.
    const double ExperienceLabelHeight=FMath::Max(double(ExperienceFontSize)*1.7,14./Scale);
    const double BottomSafe=bDrawExperience ? FMath::Max(Edge,ExperienceBottom+ExperienceHeight+ExperienceLabelHeight+10.) : Edge;
    const auto* Elements=VisualProfile->ElementStyle.Get();
    const FLinearColor Ink=VisualProfile->Ink, Paper=VisualProfile->Parchment, Gold=VisualProfile->Gold;
    const FLinearColor Muted=Alpha(Paper,.62f);
    const FLinearColor Tint=Elements && Element!=EAscendElement::None ? Elements->GetStyle(Element).Color : Paper;
    const FSlateBrush* White=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const auto WhiteResource=FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
    auto Box=[&](FVector2D Pos,FVector2D Extent,FLinearColor Color,int32 Z=1)
    { FSlateDrawElement::MakeBox(Draw,Base+Z,Geometry.ToPaintGeometry(Extent*Scale,FSlateLayoutTransform(Pos*Scale)),White,ESlateDrawEffect::None,Color); };
    auto Line=[&](TArray<FVector2D> Points,FLinearColor Color,float Width=1.f,int32 Z=3)
    {
        for (auto& P:Points) { P*=Scale; }
        FSlateDrawElement::MakeLines(Draw,Base+Z,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color,true,Width*Scale);
    };
    auto Fill=[&](const TArray<FVector2D>& Polygon,FLinearColor Color,int32 Z=1)
    {
        TArray<FSlateVertex> Vertices; TArray<SlateIndex> Indices;
        for (const auto& P:Polygon)
        { Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geometry.GetAccumulatedRenderTransform(),FVector2f(P*Scale),FVector2f(0,0),Color.ToFColor(true))); }
        for (int32 I=1;I+1<Polygon.Num();++I) { Indices.Append({0,static_cast<SlateIndex>(I),static_cast<SlateIndex>(I+1)}); }
        FSlateDrawElement::MakeCustomVerts(Draw,Base+Z,WhiteResource,Vertices,Indices,nullptr,0,0);
    };
    auto Arc=[&](FVector2D Center,double Radius,double Fraction,FLinearColor Color,float Width=1.f,int32 Z=3,double Start=-HALF_PI)
    {
        TArray<FVector2D> Points;
        const int32 Count=FMath::Max(2,FMath::CeilToInt(72.*Fraction));
        for (int32 I=0;I<=Count;++I) { const double Angle=Start+2.*PI*Fraction*I/Count; Points.Add(Center+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Radius); }
        Line(Points,Color,Width,Z);
    };
    auto Text=[&](FVector2D Pos,const FString& Value,int32 PointSize,FLinearColor Color,bool Numeric=false,double Align=0.,int32 Z=8,double MaxWidth=0.)
    {
        FSlateFontInfo Font=Numeric && Elements && Elements->DamageFont
            ? FSlateFontInfo(Elements->DamageFont,FMath::Max(8,FMath::RoundToInt(PointSize*Scale)),TEXT("Regular"))
            : FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),FMath::Max(8,FMath::RoundToInt(PointSize*Scale)));
        FString Display=Value;
        FVector2D TextSize=Measure->Measure(Display,Font);
        if (MaxWidth>0.)
        {
            while (TextSize.X>MaxWidth*Scale && Font.Size>8)
            { --Font.Size; TextSize=Measure->Measure(Display,Font); }
            if (TextSize.X>MaxWidth*Scale)
            {
                while (Display.Len()>1 && Measure->Measure(Display+TEXT("…"),Font).X>MaxWidth*Scale) { Display.LeftChopInline(1); }
                Display+=TEXT("…"); TextSize=Measure->Measure(Display,Font);
            }
        }
        const FVector2D Screen=Pos*Scale-FVector2D(TextSize.X*Align,0);
        FSlateDrawElement::MakeText(Draw,Base+Z,Geometry.ToPaintGeometry(TextSize,FSlateLayoutTransform(Screen)),Display,Font,ESlateDrawEffect::None,Color);
    };
    auto Texture=[&](UTexture2D* Image,FVector2D Pos,double Length,FLinearColor Color,int32 Z=4)
    {
        if (!Image) { return; }
        FSlateBrush Brush; Brush.SetResourceObject(Image);
        FSlateDrawElement::MakeBox(Draw,Base+Z,Geometry.ToPaintGeometry(FVector2D(Length*Scale),FSlateLayoutTransform(Pos*Scale)),&Brush,ESlateDrawEffect::None,Color);
    };

    // Lower-left: a seal medallion and two narrow, capped vessels. The centre of the screen stays clear.
    const FVector2D V(Edge,Canvas.Y-BottomSafe-156.);
    Fill({V+FVector2D(12,14),V+FVector2D(387,14),V+FVector2D(418,44),V+FVector2D(418,150),V+FVector2D(32,150),V+FVector2D(0,118),V+FVector2D(0,26)},Ink);
    Line({V+FVector2D(110,14),V+FVector2D(388,14),V+FVector2D(404,30)},Alpha(Gold,.75f));
    Line({V+FVector2D(18,132),V+FVector2D(34,148),V+FVector2D(87,148)},Alpha(Gold,.75f));
    const FVector2D Seal=V+FVector2D(48,70);
    Arc(Seal,40,1.,Alpha(Gold,.40f),1.f);
    Texture(VisualProfile->SealFrame,Seal-FVector2D(44),88,Gold);
    if (Elements && Element!=EAscendElement::None)
    { Texture(Elements->GetStyle(Element).IconTexture,Seal-FVector2D(27),54,Tint,5); }
    else { Texture(VisualProfile->EmptySkillIcon,Seal-FVector2D(24),48,Paper,5); }
    const FString ElementName=Element==EAscendElement::None ? TEXT("无相") : Elements ? Elements->GetStyle(Element).DisplayName.ToString()+TEXT("相") : TEXT("灵纹");
    Text(V+FVector2D(48,118),ElementName,12,Paper,false,.5);
    auto Vessel=[&](double Y,const FString& Label,float Current,float Maximum,FLinearColor Color,bool EnergyVessel)
    {
        Text(V+FVector2D(111,Y-22),Label,11,Muted);
        Text(V+FVector2D(393,Y-26),EnergyVessel ? FString::Printf(TEXT("%.2f / %.0f"),Current,Maximum) : VitalText(Current,Maximum),20,Paper,true,1.,8,168.);
        const FVector2D P=V+FVector2D(111,Y);
        Fill({P+FVector2D(0,0),P+FVector2D(282,0),P+FVector2D(277,10),P+FVector2D(5,10)},FLinearColor(.055f,.075f,.085f,1));
        const double Fraction=Maximum>0.f ? FMath::Clamp(Current/Maximum,0.f,1.f) : 0.;
        if (Fraction>0.)
        {
            const double End=278.*Fraction;
            if (End<8.) { Box(P+FVector2D(2,2),FVector2D(End,6),Color,2); }
            else { Fill({P+FVector2D(2,2),P+FVector2D(2+End,2),P+FVector2D(End-2,8),P+FVector2D(6,8)},Color,2); }
            Line({P+FVector2D(2,2),P+FVector2D(2+End,2)},Alpha(Paper,.42f),1.f,3);
        }
        Line({P+FVector2D(0,-2),P+FVector2D(283,-2),P+FVector2D(278,12),P+FVector2D(5,12)},Alpha(Gold,.6f),.7f);
        if (EnergyVessel && bAbsorbing) { Text(V+FVector2D(180,Y-20),TEXT("汲取中"),10,Color); }
    };
    if (const AAscendExpedition* Run=Expedition.Get())
    {
        const float Food=Run->GetFood();
        Fill({V+FVector2D(14,-73),V+FVector2D(387,-73),V+FVector2D(418,-42),V+FVector2D(418,11),V+FVector2D(14,11)},VisualProfile->Ink);
        Line({V+FVector2D(25,-72),V+FVector2D(386,-72),V+FVector2D(403,-55)},Alpha(Gold,.75f));
        Vessel(-42,Food<25?TEXT("饥饿 · 攻击力与移速降低"):TEXT("饱食"),Food,100,Food<25?VisualProfile->HealthColor:Gold,false);
        Text(V+FVector2D(34,-20),FString::Printf(TEXT("[1 / ↓] 绯莓药 ×%d"),Run->ItemCount("Red")),12,VisualProfile->HealthColor);
        Text(V+FVector2D(216,-20),FString::Printf(TEXT("[2 / 长按↓] 月露药 ×%d"),Run->ItemCount("Blue")),12,VisualProfile->EnergyColor);
    }
    Vessel(51,TEXT("生命"),Health,MaxHealth,VisualProfile->HealthColor,false);
    Vessel(100,TEXT("元素力"),Energy,MaxEnergy,VisualProfile->EnergyColor,true);
    for (int32 I=0;I<5 && Elements;++I)
    {
        const auto E=static_cast<EAscendElement>(I+1);
        const auto& EStyle=Elements->GetStyle(E);
        const FVector2D P=V+FVector2D(112+I*57,121);
        Texture(EStyle.IconTexture,P,18,Alpha(EStyle.Color,Element==E ? 1.f : .6f),4);
        Text(P+FVector2D(22,0),FString::Printf(TEXT("%.0f"),Affinities[I])+TEXT("%"),12,Element==E ? EStyle.Color : Muted,true);
    }

    const double GroupX=Canvas.X-Edge-372.;
    const double GroupY=Canvas.Y-BottomSafe-181.;
    Line({FVector2D(GroupX+12,GroupY+10),FVector2D(GroupX+121,GroupY+10)},Alpha(Gold,.42f));
    Line({FVector2D(GroupX+251,GroupY+10),FVector2D(GroupX+360,GroupY+10)},Alpha(Gold,.42f));
    Text(FVector2D(GroupX+186,GroupY),TEXT("灵 纹 · 术 式"),11,Paper,false,.5);
    for (int32 I=0;I<3;++I)
    {
        const auto& Skill=Slots[I];
        const auto* Spell = Cast<UAscendMagicScrollDefinition>(Skill.SourceAsset);
        const FLinearColor SlotTint = Spell ? Spell->Tint : Tint;
        const FVector2D C(GroupX+62+I*124,GroupY+84);
        const bool bCooling=Skill.CooldownRemaining>0.f;
        const bool bDim=!Skill.bOccupied || (!Skill.bAvailable && !Skill.bActive);
        const FLinearColor Border=Skill.bActive ? SlotTint : Gold;
        TArray<FVector2D> Disc;
        for (int32 P=0;P<64;++P) { const double A=2.*PI*P/64.; Disc.Add(C+FVector2D(FMath::Cos(A),FMath::Sin(A))*45.); }
        Fill(Disc,Ink,1);
        Arc(C,42,1.,Alpha(Border,bDim ? .32f : .8f),1.2f);
        Texture(VisualProfile->SealFrame,C-FVector2D(51),102,Alpha(Border,bDim ? .4f : .95f),3);
        if (IconBrushes[I].GetResourceObject())
        {
            FLinearColor Color=SlotMaterials[I] ? FLinearColor::White : SlotTint;
            Color.A=bCooling ? .17f : bDim ? .32f : 1.f;
            FSlateDrawElement::MakeBox(Draw,Base+4,Geometry.ToPaintGeometry(FVector2D(60.*Scale),FSlateLayoutTransform((C-FVector2D(30))*Scale)),&IconBrushes[I],ESlateDrawEffect::None,Color);
        }
        if (bCooling)
        {
            if (CooldownBrushes[I].GetResourceObject())
            { FSlateDrawElement::MakeBox(Draw,Base+5,Geometry.ToPaintGeometry(FVector2D(96.*Scale),FSlateLayoutTransform((C-FVector2D(48))*Scale)),&CooldownBrushes[I],ESlateDrawEffect::None,FLinearColor::White); }
            else { Arc(C,46,CooldownFraction(Skill.CooldownRemaining,Skill.CooldownDuration),SlotTint,2.5f,5); }
            Text(C+FVector2D(0,-22),FormatCooldown(Skill.CooldownRemaining),32,Paper,true,.5,8);
            Text(C+FVector2D(0,18),TEXT("秒"),9,Muted,false,.5);
        }
        else if (Skill.bActive) { Arc(C,47,.82,Alpha(SlotTint,.85f),2.f,5,-HALF_PI+GetWorld()->GetTimeSeconds()*1.8); }
        const float Flash=1.f-FMath::Clamp(static_cast<float>((GetWorld()->GetTimeSeconds()-ReadyAt[I])/FMath::Max(.1f,VisualProfile->ReadyFlashDuration)),0.f,1.f);
        if (Flash>0.f) { Arc(C,48+(1.f-Flash)*6,1.,Alpha(SlotTint,Flash*.85f),2.f,6); }

        FString Input=Skill.KeyboardLabel;
        if (!Skill.GamepadLabel.IsEmpty()) { Input+=Input.IsEmpty() ? Skill.GamepadLabel : TEXT(" / ")+Skill.GamepadLabel; }
        if (Input.IsEmpty()) { Input=FString::FromInt(I+1); }
        const double KeyWidth=FMath::Clamp(18.+Input.Len()*6.,46.,106.);
        const FVector2D Key(C.X-KeyWidth*.5,C.Y-60);
        Box(Key,FVector2D(KeyWidth,21),FLinearColor(.022f,.035f,.041f,1.f),6);
        Line({Key+FVector2D(0,21),Key+FVector2D(KeyWidth,21)},Alpha(Gold,.55f),1.f,7);
        Text(FVector2D(C.X,Key.Y+3),Input,10,Skill.bOccupied ? Paper : Muted,false,.5,8,KeyWidth-10.);
        Text(C+FVector2D(0,54),Names[I].ToString(),13,Skill.bOccupied ? Paper : Muted,false,.5,8,114.);
        FString Status;
        FLinearColor StatusColor=Muted;
        if (!Skill.bOccupied) { Status=TEXT("—"); }
        else if (Skill.bActive) { Status=TEXT("施展中"); StatusColor=SlotTint; }
        else if (bCooling) { Status=TEXT("冷却中"); }
        else if (Skill.bResourceBlocked) { Status=TEXT("元素力不足"); StatusColor=VisualProfile->HealthColor; }
        else if (!Skill.bAvailable)
        {
            Status=Skill.StatusReason==TEXT("Target") ? TEXT("需要目标") : TEXT("暂不可用");
        }
        else { Status=Skill.EnergyCost>0.f ? FString::Printf(TEXT("%.2f 元素力"),Skill.EnergyCost) : TEXT("就绪"); StatusColor=Alpha(SlotTint,.8f); }
        Text(C+FVector2D(0,75),Status,10,StatusColor,false,.5,8,114.);
    }

    if (bDrawExperience)
    {
        const double ExperiencePadding=FMath::Clamp(VisualProfile->ExperienceHorizontalPadding,0.f,200.f);
        const double Width=FMath::Max(1.,Canvas.X-ExperiencePadding*2.);
        const FVector2D Origin(ExperiencePadding,Canvas.Y-ExperienceBottom-ExperienceHeight);
        Box(Origin,FVector2D(Width,ExperienceHeight),VisualProfile->ExperienceTrackColor,9);
        if (ExperienceProgress>0.f)
        { Box(Origin,FVector2D(Width*ExperienceProgress,ExperienceHeight),VisualProfile->ExperienceColor,10); }
        const FString Label=bAtMaxLevel ? FString::Printf(TEXT("Lv.%d  ·  满级"),CharacterLevel) :
            FString::Printf(TEXT("Lv.%d  ·  %lld / %lld XP"),CharacterLevel,ExperienceInLevel,ExperienceToNextLevel);
        const FVector2D LabelPosition(Canvas.X*.5,Origin.Y-ExperienceLabelHeight-4.);
        Box(FVector2D(FMath::Max(ExperiencePadding,Canvas.X*.5-230.),LabelPosition.Y),
            FVector2D(FMath::Min(460.,Width),ExperienceLabelHeight+2.),Alpha(Ink,.85f),9);
        Text(LabelPosition,Label,ExperienceFontSize,VisualProfile->ExperienceTextColor,false,.5,11,Width-12.);
    }

    const double RewardAge=FPlatformTime::Seconds()-RewardMessageAt;
    const float RewardOpacity=1.f-FMath::Clamp(float((RewardAge-FMath::Max(0.f,VisualProfile->RewardMessageDuration))/
        FMath::Max(.01f,VisualProfile->RewardMessageFadeDuration)),0.f,1.f);
    const int32 MessageFont=FMath::Clamp(VisualProfile->RewardMessageFontSize,10,24);
    const double MessageHeight=FMath::Max(double(MessageFont)*1.8,16./Scale);
    const double MessageWidth=FMath::Min(720.,Canvas.X-2.*Edge);
    const double MessageY=Canvas.Y-BottomSafe-211.-MessageHeight;
    auto ProgressionMessage=[&](const FText& Message,double Y,FLinearColor Color,float Opacity)
    {
        if (Message.IsEmpty() || Opacity<=0.f) { return; }
        Box(FVector2D((Canvas.X-MessageWidth)*.5,Y-4.),FVector2D(MessageWidth,MessageHeight+8.),Alpha(Ink,Opacity),9);
        Text(FVector2D(Canvas.X*.5,Y),Message.ToString(),MessageFont,Alpha(Color,Opacity),false,.5,11,MessageWidth-24.);
    };
    ProgressionMessage(RewardMessage,MessageY,VisualProfile->RewardMessageColor,RewardOpacity);
    ProgressionMessage(ProgressionSaveError,MessageY-MessageHeight-14.,VisualProfile->SaveErrorColor,1.f);
    if (auto* Pickup=AAscendDroppedScroll::FindFocused(this); Pickup && Pickup->GetScroll())
    {
        const FText Prompt=FText::FromString(TEXT("[A] / [E] 拾取卷轴「")+Pickup->GetScroll()->DisplayName.ToString()+TEXT("」 · ")+AscendScrollProfessionName(Pickup->GetScroll()->Profession));
        ProgressionMessage(Prompt,MessageY+MessageHeight+14.,VisualProfile->RewardMessageColor,1.f);
    }

    // Project at paint frequency, after the camera has updated. Resource polling never throttles following.
    FVector2D ComboAnchor;
    const APawn* ComboOwner=GetOwningPlayerPawn();
    const UCapsuleComponent* Capsule=ComboOwner ? ComboOwner->FindComponentByClass<UCapsuleComponent>() : nullptr;
    const bool Projected=ComboOpacity>0.f && ComboOwner && GetOwningPlayer() &&
        UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(),
            ComboOwner->GetActorLocation()+FVector(0,0,Capsule ? Capsule->GetScaledCapsuleHalfHeight()*.72f : 90.f),ComboAnchor,true);
    if (Projected && !ComboHint.Routes.IsEmpty())
    {
        int32 MaxButtons=0;
        for (const auto& Route:ComboHint.Routes) { MaxButtons=FMath::Max(MaxButtons,Route.Inputs.Num()); }
        const double Spacing=FMath::Min(34.,(Canvas.X-2.*Edge-28.)/FMath::Max(1,MaxButtons));
        const bool BowHint=ComboHint.Routes.ContainsByPredicate([](const FAscendComboHUDRoute& Route){ return Route.Inputs.Contains(2); });
        const double Width=FMath::Max(28.+FMath::Max(0,MaxButtons-1)*Spacing,BowHint ? 176. : 0.);
        const double Height=ComboHint.Routes.Num()*31.+(BowHint ? 30. : 0.);
        const FVector2D Anchor=ComboAnchor/FMath::Max(Scale,.01);
        double X=Anchor.X+42.;
        if (X+Width>Canvas.X-Edge) { X=Anchor.X-Width-42.; }
        const FVector2D Origin(FMath::Clamp(X,Edge,FMath::Max(Edge,Canvas.X-Edge-Width)),
            FMath::Clamp(Anchor.Y-Height*.5,Edge,FMath::Max(Edge,Canvas.Y-Edge-Height)));
        for (int32 Row=0;Row<ComboHint.Routes.Num();++Row)
        {
            const auto& Route=ComboHint.Routes[Row];
            for (int32 I=0;I<Route.Inputs.Num();++I)
            {
                const bool Heavy=Route.Inputs[I]!=0, Lit=I<Route.AcceptedCount;
                const bool Hold=Route.Inputs[I]==2;
                const FVector2D Center=Origin+FVector2D(14.+I*Spacing,15.+Row*31.);
                const FLinearColor Tone=Heavy ? FLinearColor(.25f,.78f,.86f,1.f) : FLinearColor(1.f,.68f,.23f,1.f);
                TArray<FVector2D> Disc;
                for (int32 P=0;P<32;++P)
                { const double A=2.*PI*P/32.; Disc.Add(Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*12.); }
                Fill(Disc,FLinearColor(.018f,.031f,.038f,(Lit ? .62f : .22f)*ComboOpacity),5);
                Arc(Center,12.,1.,Alpha(Tone,(Lit ? .98f : .38f)*ComboOpacity),Lit ? 1.8f : .9f,6);
                Text(Center+FVector2D(0,-6.5),Heavy ? TEXT("Y") : TEXT("X"),12,
                    Alpha(Lit ? FLinearColor::White : Paper,(Lit ? 1.f : .48f)*ComboOpacity),false,.5,8);
                if (Hold) { Text(Center+FVector2D(0,13),TEXT("长按"),10,Alpha(Paper,ComboOpacity),false,.5,8); }
            }
        }
        if (BowHint) { Text(Origin+FVector2D(0,45),TEXT("左键轻击 · 长按右键 / Y 蓄力"),11,Alpha(Paper,ComboOpacity),false,0.,8); }
    }
    return Base+12;
}
