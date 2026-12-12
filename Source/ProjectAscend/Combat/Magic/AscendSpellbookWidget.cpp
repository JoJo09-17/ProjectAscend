#include "Combat/Magic/AscendSpellbookWidget.h"

#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Player/AscendPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

namespace SpellbookStyle
{
    const FLinearColor Paper(.90f, .93f, .88f);
    const FLinearColor Gold(.95f, .78f, .42f);
    const FLinearColor Muted(.57f, .68f, .70f);
    FText Text(const TCHAR* Value) { return FText::FromString(Value); }
    FString ElementName(EAscendElement Element)
    {
        switch (Element)
        {
        case EAscendElement::Wind: return TEXT("风");
        case EAscendElement::Water: return TEXT("水");
        case EAscendElement::Earth: return TEXT("土");
        case EAscendElement::Thunder: return TEXT("雷");
        case EAscendElement::Fire: return TEXT("火");
        default: return TEXT("无");
        }
    }
    FString UnlockText(const UAscendSpellbookSubsystem* Book, const UAscendMagicScrollDefinition* Scroll)
    {
        if (!Book || !Scroll) { return TEXT("魔法书尚未就绪"); }
        if (Book->IsLearned(Scroll->SpellId)) { return TEXT("已学会 · 已保存"); }
        const auto* Catalog = Book->GetCatalog();
        if (Catalog && Catalog->bUnlockByLevelDrops)
        {
            const int32 RequiredLevel = Catalog->GetRequiredLevel(Scroll->SpellId);
            if (Book->GetCharacterLevel() < RequiredLevel)
            {
                return FString::Printf(TEXT("等级不足 · Lv.%d 进入掉落池（当前 Lv.%d）"), RequiredLevel, Book->GetCharacterLevel());
            }
            return FString::Printf(TEXT("尚未获得 · Lv.%d 已达标，概率掉落"), RequiredLevel);
        }
        if (Catalog && Catalog->bUnlockByDungeonCompletions)
        {
            return FString::Printf(TEXT("累计通关 %d 次解锁（当前 %d 次）"),
                Catalog->GetRequiredCompletions(Scroll->SpellId), Book->GetCompletionProgress());
        }
        return TEXT("尚未学会 · 寻找卷轴");
    }
}

TSharedRef<SWidget> UAscendSpellbookWidget::RebuildWidget()
{
    using namespace SpellbookStyle;
    auto MakeSlotRow = [this](bool bPassive)
    {
        TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
        Row->AddSlot().AutoWidth().Padding(0, 0, 10, 0)
            [SNew(SBox).WidthOverride(104)
                [SNew(SButton).IsFocusable(false).ContentPadding(10)
                    .ButtonColorAndOpacity_UObject(this, &ThisClass::GroupColor, bPassive)
                    .OnClicked_UObject(this, &ThisClass::SelectSlotGroup, bPassive)
                    [SNew(STextBlock).Text(Text(bPassive ? TEXT("被动\n常驻") : TEXT("主动\n施放")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).ColorAndOpacity(Gold)]]];
        for (int32 Index = 1; Index <= 3; ++Index)
        {
            Row->AddSlot().FillWidth(1).Padding(Index == 1 ? 0 : 5, 0, Index == 3 ? 0 : 5, 0)
                [SNew(SButton).IsFocusable(false).ContentPadding(FMargin(14, 11))
                    .ButtonColorAndOpacity_UObject(this, &ThisClass::SlotColor, Index, bPassive)
                    .OnClicked_UObject(this, &ThisClass::SelectGroupSlot, Index, bPassive)
                    [SNew(STextBlock).Text_UObject(this, &ThisClass::SlotLabel, Index, bPassive)
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 16)).ColorAndOpacity(Paper)]];
        }
        return Row;
    };
    TSharedRef<SHorizontalBox> ElementHeader = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
        [SNew(STextBlock).Text_UObject(this, &ThisClass::CurrentElementText)
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 16)).ColorAndOpacity(Gold)]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [SNew(STextBlock).Text_UObject(this, &ThisClass::FilterSummary)
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Muted)];
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(.005f, .012f, .025f, .95f)).Padding(20)
        .HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [SNew(SBox).WidthOverride(1140).HeightOverride(830)
                [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .BorderBackgroundColor(FLinearColor(.022f, .042f, .055f)).Padding(26)
                    [SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()
                        [SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(1)
                            [SNew(STextBlock).Text(Text(TEXT("旅人魔法书")))
                                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 29)).ColorAndOpacity(Gold)]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [SNew(STextBlock).Text_UObject(this, &ThisClass::CollectionText)
                                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).ColorAndOpacity(Muted)]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 15)
                        [SNew(STextBlock).Text_Lambda([this]
                            {
                                const auto* Catalog = Book() ? Book()->GetCatalog() : nullptr;
                                const FString UnlockRule = Catalog && Catalog->bUnlockByLevelDrops
                                    ? TEXT("击杀敌人获得经验；达到等级后，新卷轴进入掉落池，掉落后靠近按 A 拾取，拾取后解锁。")
                                    : Catalog && Catalog->bUnlockByDungeonCompletions ? TEXT("通关解锁更多卷轴。") : TEXT("探索并收集更多卷轴。");
                                return FText::FromString(UnlockRule + TEXT("每个职业、每个元素独立保存三个主动槽与三个被动槽，切换回来自动恢复配置。"));
                            }).AutoWrapText(true)
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).ColorAndOpacity(Paper)]
                        + SVerticalBox::Slot().AutoHeight()[MakeSlotRow(false)]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[MakeSlotRow(true)]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 11, 0, 12)
                        [SNew(STextBlock).Text_UObject(this, &ThisClass::AvailabilityText).AutoWrapText(true)
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Gold)]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[ElementHeader]
                        + SVerticalBox::Slot().FillHeight(1)
                        [SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(.38f).Padding(0, 0, 16, 0)
                            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                                .BorderBackgroundColor(FLinearColor(.012f, .027f, .037f)).Padding(10)
                                [SAssignNew(ScrollView, SScrollBox)
                                    + SScrollBox::Slot()[SAssignNew(ScrollList, SVerticalBox)]]]
                            + SHorizontalBox::Slot().FillWidth(.62f)
                            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                                .BorderBackgroundColor(FLinearColor(.035f, .060f, .070f)).Padding(22)
                                [SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Details, SVerticalBox)]]]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 8)
                        [SNew(STextBlock).Text_Lambda([this] { return Status; }).AutoWrapText(true)
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Paper)]
                        + SVerticalBox::Slot().AutoHeight()
                        [SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 10, 0)
                            [SNew(SButton).IsFocusable(false).ContentPadding(14)
                                .IsEnabled_UObject(this, &ThisClass::CanEquipSelected)
                                .ButtonColorAndOpacity(FLinearColor(.18f, .32f, .25f))
                                .OnClicked_UObject(this, &ThisClass::EquipSelected)
                                [SNew(STextBlock).Text_UObject(this, &ThisClass::EquipLabel)
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 17)).ColorAndOpacity(Paper)]]
                            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
                            [SNew(SButton).IsFocusable(false).ContentPadding(14)
                                .IsEnabled_UObject(this, &ThisClass::CanClearSlot)
                                .ButtonColorAndOpacity(FLinearColor(.10f, .16f, .18f))
                                .OnClicked_UObject(this, &ThisClass::ClearSlot)
                                [SNew(STextBlock).Text(Text(TEXT("卸下  [Del / X]")))
                                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 17)).ColorAndOpacity(Paper)]]
                            + SHorizontalBox::Slot().AutoWidth()
                            [SNew(SButton).IsFocusable(false).ContentPadding(14)
                                .ButtonColorAndOpacity(FLinearColor(.10f, .16f, .18f))
                                .OnClicked_UObject(this, &ThisClass::Close)
                                [SNew(STextBlock).Text(Text(TEXT("返回  [Esc / B]")))
                                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 17)).ColorAndOpacity(Paper)]]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
                        [SNew(STextBlock).Text(Text(TEXT("Tab / Y 切换主动与被动    1·2·3 / LB·RB / 十字键←→ 选槽\n↑↓ / 左摇杆选卷轴    Enter / A 装备    K 开关魔法书")))
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).ColorAndOpacity(Muted)]]]]];
}

UAscendSpellbookSubsystem* UAscendSpellbookWidget::Book() const { return IsValid(Magic) ? Magic->GetSpellbook() : nullptr; }
UAscendMagicScrollDefinition* UAscendSpellbookWidget::SelectedScroll() const
{
    return VisibleScrolls.IsValidIndex(SelectedIndex) ? VisibleScrolls[SelectedIndex].Get() : nullptr;
}
UAscendMagicScrollDefinition* UAscendSpellbookWidget::SelectedSlotScroll() const
{
    return Book() ? (bSelectingPassives ? Book()->GetPassiveScrollForSlot(SelectedSlot) : Book()->GetScrollForSlot(SelectedSlot)) : nullptr;
}
TArray<FName> UAscendSpellbookWidget::GetVisibleScrollIds() const
{
    TArray<FName> Ids;
    for (const auto& Scroll : VisibleScrolls) { if (Scroll) { Ids.Add(Scroll->SpellId); } }
    return Ids;
}
FName UAscendSpellbookWidget::GetSelectedScrollId() const { return SelectedScroll() ? SelectedScroll()->SpellId : NAME_None; }
EAscendElement UAscendSpellbookWidget::GetSelectedElement() const { return IsValid(Magic) ? Magic->GetCurrentElement() : EAscendElement::None; }

void UAscendSpellbookWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetIsFocusable(true);
    if (IsValid(Magic)) { Magic->OnElementChanged.AddDynamic(this, &ThisClass::HandleElementChanged); }
    BoundBook = Book();
    if (BoundBook) { BoundBook->OnChanged.AddDynamic(this, &ThisClass::Refresh); }
    AcceptAfter = FPlatformTime::Seconds() + .18;
    NextAnalogAt = AcceptAfter;
    Refresh();
    CaptureInput();
}

void UAscendSpellbookWidget::NativeDestruct()
{
    if (IsValid(Magic)) { Magic->OnElementChanged.RemoveDynamic(this, &ThisClass::HandleElementChanged); }
    if (BoundBook) { BoundBook->OnChanged.RemoveDynamic(this, &ThisClass::Refresh); BoundBook = nullptr; }
    ReleaseInput();
    Super::NativeDestruct();
}

void UAscendSpellbookWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    ScrollRows.Reset(); ScrollList.Reset(); Details.Reset(); ScrollView.Reset();
}

void UAscendSpellbookWidget::ClearActionInput() const
{
    if (auto* PC = LockedController.Get())
    {
        PC->FlushPressedKeys();
        if (auto* AscendPC = Cast<AAscendPlayerController>(PC)) { AscendPC->ClearCombatInputForStagger(); }
        if (APawn* Pawn = PC->GetPawn())
        {
            if (auto* Melee = Pawn->FindComponentByClass<UAscendMeleeCombatComponent>()) { Melee->ClearBufferedAttackInput(); }
            if (auto* Interface = Cast<IAbilitySystemInterface>(Pawn))
            {
                if (auto* ASC = Cast<UAscendAbilitySystemComponent>(Interface->GetAbilitySystemComponent())) { ASC->ClearAbilityInput(); }
            }
        }
    }
}

void UAscendSpellbookWidget::CaptureInput()
{
    auto* PC = GetOwningPlayer();
    if (!PC || bInputCaptured) { return; }
    LockedController = PC;
    bPreviousCursor = PC->bShowMouseCursor; bPreviousPaused = PC->IsPaused();
    if (FSlateApplication::IsInitialized()) { PreviousFocus = FSlateApplication::Get().GetUserFocusedWidget(0); }
    ClearActionInput();
    PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true); PC->bShowMouseCursor = true;
    UGameplayStatics::SetGamePaused(this, true);
    bInputCaptured = true;
    SetUserFocus(PC); SetKeyboardFocus();
}

void UAscendSpellbookWidget::ReleaseInput()
{
    if (!bInputCaptured) { return; }
    bInputCaptured = false;
    if (auto* PC = LockedController.Get())
    {
        ClearActionInput();
        PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false); PC->bShowMouseCursor = bPreviousCursor;
        UGameplayStatics::SetGamePaused(this, bPreviousPaused);
        if (FSlateApplication::IsInitialized())
        {
            if (auto Focus = PreviousFocus.Pin()) { FSlateApplication::Get().SetUserFocus(0, Focus); }
            else { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }
        }
    }
    PreviousFocus.Reset(); LockedController.Reset();
}

void UAscendSpellbookWidget::Refresh()
{
    if (!ScrollList) { return; }
    const FName Previous = SelectedScroll() ? SelectedScroll()->SpellId : NAME_None;
    VisibleScrolls.Reset(); ScrollRows.Reset(); ScrollList->ClearChildren();
    auto* Spellbook = Book();
    auto* Catalog = Spellbook ? Spellbook->GetCatalog() : nullptr;
    if (Catalog)
    {
        for (const auto& Scroll : Catalog->Scrolls)
        {
            if (Scroll && Scroll->IsPassive() == bSelectingPassives
                && GetSelectedElement() != EAscendElement::None && Scroll->SupportsElement(GetSelectedElement())
                && IsValid(Magic) && Scroll->SupportsProfession(Magic->GetCurrentProfession())) { VisibleScrolls.Add(Scroll); }
        }
    }
    SelectedIndex = FMath::Clamp(SelectedIndex, 0, FMath::Max(0, VisibleScrolls.Num() - 1));
    for (int32 I = 0; I < VisibleScrolls.Num(); ++I)
    {
        if (VisibleScrolls[I]->SpellId == Previous) { SelectedIndex = I; }
        TSharedRef<SWidget> Row = SNew(SButton).IsFocusable(false).ContentPadding(FMargin(14, 15))
            .ButtonColorAndOpacity_UObject(this, &ThisClass::ScrollColor, I)
            .OnClicked_UObject(this, &ThisClass::SelectScroll, I)
            [SNew(STextBlock).Text_UObject(this, &ThisClass::ScrollLabel, I)
                .AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle("Regular", 17)).ColorAndOpacity(SpellbookStyle::Paper)];
        ScrollRows.Add(Row);
        ScrollList->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Row];
    }
    RebuildDetails();
    if (ScrollView && ScrollRows.IsValidIndex(SelectedIndex)) { ScrollView->ScrollDescendantIntoView(ScrollRows[SelectedIndex], false); }
}

void UAscendSpellbookWidget::RebuildDetails()
{
    if (!Details) { return; }
    Details->ClearChildren();
    auto Label = [this](const FText& Text, int32 Size, FLinearColor Color, FMargin TextPadding)
    {
        Details->AddSlot().AutoHeight().Padding(TextPadding)
            [SNew(STextBlock).Text(Text).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size)).ColorAndOpacity(Color)];
    };
    const auto* Scroll = SelectedScroll();
    if (!Scroll)
    {
        Label(FText::FromString(Book() && Book()->IsReady() ? TEXT("当前没有可选卷轴") : TEXT("魔法书暂不可用")), 23, SpellbookStyle::Gold, FMargin(0, 0, 0, 20));
        if (GetSelectedElement() == EAscendElement::None) { Label(FText::FromString(TEXT("尚未选择元素。请先选择角色元素，再回来装备本元素的主动魔法和被动印记。")), 16, SpellbookStyle::Paper, FMargin(0)); }
        else if (Book()) { Label(Book()->GetLastError(), 16, SpellbookStyle::Paper, FMargin(0)); }
        return;
    }
    Label(Scroll->MaxRank > 1 && Book() ? FText::Format(NSLOCTEXT("Ascend","ScrollRank","{0}  {1}/{2}"), Scroll->DisplayName, Book()->GetScrollRank(Scroll->SpellId), Scroll->MaxRank) : Scroll->DisplayName, 27, Scroll->Tint, FMargin(0, 0, 0, 12));
    Label(FText::FromString(AscendScrollProfessionName(Scroll->Profession)),16,SpellbookStyle::Gold,FMargin(0,0,0,8));
    Label(FText::FromString(FString::Printf(TEXT("%s系%s\n%s"), (Scroll->bArrowMechanic ? TEXT("全元素") : *SpellbookStyle::ElementName(Scroll->Element)), Scroll->IsPassive() ? TEXT("被动印记") : TEXT("主动魔法"),
        *SpellbookStyle::UnlockText(Book(), Scroll))), 16, SpellbookStyle::Gold, FMargin(0, 0, 0, 22));
    Label(Scroll->Description, 18, SpellbookStyle::Paper, FMargin(0, 0, 0, 22));
    if (Scroll->IsPassive())
    {
        const auto& Bonus = Scroll->PassiveBonuses;
        FString Effects;
        auto Add = [&Effects](const TCHAR* Name, float Value, bool bPercent = false)
        {
            if (!FMath::IsNearlyZero(Value)) { Effects += FString::Printf(TEXT("%s  %s%g%s\n"), Name, Value > 0.f ? TEXT("+") : TEXT(""), Value, bPercent ? TEXT("%") : TEXT("")); }
        };
        Add(TEXT("生命上限"), Bonus.MaxHealth); Add(TEXT("元素力上限"), Bonus.MaxMana); Add(TEXT("攻击力"), Bonus.Damage);
        Add(TEXT("基础攻速"), Bonus.AttackSpeed * 100.f, true);
        Add(TEXT("主动魔法伤害"), Bonus.SpellPowerPercent, true);
        Add(TEXT("元素力消耗"), -Bonus.SpellCostPercent, true); Add(TEXT("魔法冷却"), -Bonus.SpellCooldownPercent, true);
        Add(TEXT("魔法投射物速度"), Bonus.ProjectileSpeedPercent, true); Add(TEXT("魔法射程"), Bonus.SpellRangePercent, true);
        Add(TEXT("魔法作用半径"), Bonus.SpellRadiusPercent, true); Add(TEXT("治疗量"), Bonus.HealingPercent, true);
        Label(FText::FromString(Effects.TrimEnd()), 17, SpellbookStyle::Paper, FMargin(0, 0, 0, 12));
        Label(FText::FromString(TEXT("装入被动槽后生效；卸下即可移除。不占用主动槽，无需按键，不消耗元素力。")), 14, SpellbookStyle::Muted, FMargin(0, 0, 0, 24));
    }
    else
    {
        Label(FText::FromString(FString::Printf(TEXT("元素力消耗  %g  （基础 %g）\n魔法冷却  %g 秒  （基础 %g 秒）\n%s  %g"),
            Magic ? Magic->GetEffectiveEnergyCost(Scroll) : Scroll->EnergyCost,
            Scroll->EnergyCost,
            Magic ? Magic->GetEffectiveCooldown(Scroll) : Scroll->CooldownSeconds,
            Scroll->CooldownSeconds,
            !Scroll->bAreaDealsDamage ? TEXT("每次基础治疗") :
            Scroll->Execution == EAscendScrollExecution::Heal ? TEXT("基础恢复生命") :
                Scroll->Execution == EAscendScrollExecution::Projectile && Scroll->ProjectileCount > 1 ? TEXT("每发基础伤害") : Scroll->PulseCount > 1 ? TEXT("每次基础伤害") : TEXT("基础伤害"),
            Scroll->bAreaDealsDamage ? Scroll->Power : Scroll->AreaHealing)), 17, SpellbookStyle::Paper, FMargin(0, 0, 0, 12));
        FString Mechanics;
        if (Scroll->Execution == EAscendScrollExecution::WeaponAttack)
        {
            Mechanics += TEXT("拳脚 / 剑刃真实接触命中 · 可闪避取消\n");
            if (Scroll->ContactPulses > 1) { Mechanics += FString::Printf(TEXT("最多 %d 次接触 · 每次 %g 基础伤害\n"),Scroll->ContactPulses,Scroll->Power); }
            if (Scroll->ComboPowerPercent > 0) { Mechanics += FString::Printf(TEXT("每段前置普通连招增伤 %g%%，最多4段\n"),Scroll->ComboPowerPercent); }
        }
        if (Scroll->LongRangePowerPercent > 0) { Mechanics += FString::Printf(TEXT("距离至少 %g 米命中：增伤 %g%%\n"),Scroll->LongRangeThreshold/100.f,Scroll->LongRangePowerPercent); }
        if (Scroll->InitialDelay > 0.f) { Mechanics += FString::Printf(TEXT("预兆 %g 秒后生效\n"), Scroll->InitialDelay); }
        if (Scroll->PulseCount > 1) { Mechanics += FString::Printf(TEXT("共 %d 次 · 间隔 %g 秒 · 固定区域\n"), Scroll->PulseCount, Scroll->PulseInterval); }
        if (Scroll->AreaHealing > 0.f) { Mechanics += FString::Printf(TEXT("每次为域内自身回复 %g 基础生命\n"), Scroll->AreaHealing); }
        if (Scroll->DrainFraction > 0.f) { Mechanics += FString::Printf(TEXT("实际扣血的 %g%% 回复自身\n"), Scroll->DrainFraction * 100.f); }
        if (Scroll->StaggerSeconds > 0.f) { Mechanics += FString::Printf(TEXT("命中硬直 %g 秒%s\n"), Scroll->StaggerSeconds,
            Scroll->RadialVelocity < 0.f ? TEXT(" · 牵引") : Scroll->RadialVelocity > 0.f ? TEXT(" · 击退") : TEXT("")); }
        if (Scroll->ChainTargets > 0) { Mechanics += FString::Printf(TEXT("额外连锁 %d 个目标 · 跳跃范围 %g 米 · 每跳保留 %g%%\n"),
            Scroll->ChainTargets, Scroll->ChainRadius / 100.f, Scroll->ChainFalloff * 100.f); }
        if (!Mechanics.IsEmpty()) { Label(FText::FromString(Mechanics.TrimEnd()), 15, SpellbookStyle::Muted, FMargin(0, 0, 0, 12)); }
        if (Scroll->Execution == EAscendScrollExecution::Projectile && Scroll->ProjectileCount > 1)
        {
            Label(FText::FromString(FString::Printf(TEXT("同时发射 %d 枚 · 扇角 %g°\n整次施放只扣一次元素力。"),
                Scroll->ProjectileCount, Scroll->ProjectileSpreadDegrees)), 15, SpellbookStyle::Muted, FMargin(0, 0, 0, 16));
        }
        else if (Scroll->Execution == EAscendScrollExecution::Pulse && Scroll->PulseForwardOffset > 0.f)
        {
            Label(FText::FromString(FString::Printf(TEXT("基础落点距离 %g 米 · 基础半径 %g 米\n前方需有可行走地面且无遮挡；无有效落点不扣元素力。"),
                Scroll->PulseForwardOffset / 100.f, Scroll->Radius / 100.f)), 15, SpellbookStyle::Muted, FMargin(0, 0, 0, 16));
        }
    }
    if (!Scroll->Inscription.IsEmpty())
    {
        Label(FText::FromString(TEXT("卷轴边注")), 14, SpellbookStyle::Gold, FMargin(0, 0, 0, 8));
        Label(Scroll->Inscription, 16, SpellbookStyle::Muted, FMargin(0, 0, 0, 18));
    }
    FString Equipped;
    for (int32 SpellSlotIndex = 1; SpellSlotIndex <= 3; ++SpellSlotIndex)
    {
        const auto* EquippedScroll = Book() ? (Scroll->IsPassive() ? Book()->GetPassiveScrollForSlot(SpellSlotIndex) : Book()->GetScrollForSlot(SpellSlotIndex)) : nullptr;
        if (EquippedScroll == Scroll) { Equipped = FString::Printf(TEXT("当前装在%s %d。装入同组其他槽时，将与该槽的卷轴交换。"), Scroll->IsPassive() ? TEXT("被动印记") : TEXT("主动技能"), SpellSlotIndex); }
    }
    if (!Equipped.IsEmpty()) { Label(FText::FromString(Equipped), 14, SpellbookStyle::Muted, FMargin(0)); }
}

FText UAscendSpellbookWidget::SlotLabel(int32 SpellSlotIndex, bool bPassive) const
{
    const auto* Scroll = Book() ? (bPassive ? Book()->GetPassiveScrollForSlot(SpellSlotIndex) : Book()->GetScrollForSlot(SpellSlotIndex)) : nullptr;
    FString SpellName = Scroll ? Scroll->DisplayName.ToString() : TEXT("空槽");
    if (Scroll && GetSelectedElement() == EAscendElement::None) { SpellName += TEXT("\n未选元素 · 未生效"); }
    else if (Scroll && !Scroll->SupportsElement(GetSelectedElement())) { SpellName += TEXT("\n异系 · 未生效"); }
    return FText::FromString(FString::Printf(TEXT("%s%s %d\n%s"), SelectedSlot == SpellSlotIndex && bSelectingPassives == bPassive ? TEXT("◆ ") : TEXT("◇ "),
        bPassive ? TEXT("被动") : TEXT("技能"), SpellSlotIndex, *SpellName));
}
FSlateColor UAscendSpellbookWidget::SlotColor(int32 SpellSlotIndex, bool bPassive) const
{
    return FSlateColor(SelectedSlot == SpellSlotIndex && bSelectingPassives == bPassive ? FLinearColor(.24f, .29f, .19f) : FLinearColor(.07f, .13f, .17f));
}
FSlateColor UAscendSpellbookWidget::GroupColor(bool bPassive) const { return FSlateColor(bSelectingPassives == bPassive ? FLinearColor(.24f, .29f, .19f) : FLinearColor(.07f, .13f, .17f)); }
FText UAscendSpellbookWidget::FilterSummary() const { return FText::FromString(FString::Printf(TEXT("%s卷轴 · 显示 %d"), bSelectingPassives ? TEXT("被动") : TEXT("主动"), VisibleScrolls.Num())); }
FText UAscendSpellbookWidget::CurrentElementText() const
{
    if (GetSelectedElement() == EAscendElement::None) { return FText::FromString(TEXT("尚未选择元素 · 暂不可装备卷轴")); }
    return FText::FromString(FString::Printf(TEXT("%s · %s系 · 显示本职业及通用卷轴"),
        *AscendScrollProfessionName(Magic->GetCurrentProfession()),*SpellbookStyle::ElementName(GetSelectedElement())));
}
FSlateColor UAscendSpellbookWidget::ScrollColor(int32 Index) const
{
    return FSlateColor(SelectedIndex == Index ? FLinearColor(.16f, .28f, .25f) : FLinearColor(.035f, .065f, .075f));
}
FText UAscendSpellbookWidget::ScrollLabel(int32 Index) const
{
    if (!VisibleScrolls.IsValidIndex(Index)) { return FText::GetEmpty(); }
    const auto* Scroll = VisibleScrolls[Index].Get();
    const bool bLearned = Book() && Book()->IsLearned(Scroll->SpellId);
    const auto* Catalog = Book() ? Book()->GetCatalog() : nullptr;
    FString Ownership = bLearned ? TEXT("已学会") : TEXT("未解锁");
    if (!bLearned && Catalog && Catalog->bUnlockByLevelDrops)
    {
        const int32 RequiredLevel = Catalog->GetRequiredLevel(Scroll->SpellId);
        Ownership = Book()->GetCharacterLevel() < RequiredLevel
            ? FString::Printf(TEXT("等级不足 · Lv.%d 进掉落池"), RequiredLevel)
            : TEXT("未获得 · 击杀概率掉落");
    }
    const FString Cost = Scroll->IsPassive() ? FString() : FString::Printf(TEXT(" · %g 元素力"),
        Magic ? Magic->GetEffectiveEnergyCost(Scroll) : Scroll->EnergyCost);
    return FText::FromString(FString::Printf(TEXT("%s  %s\n%s系  ·  %s%s"), SelectedIndex == Index ? TEXT("◆") : TEXT("◇"),
        *Scroll->DisplayName.ToString(), (Scroll->bArrowMechanic ? TEXT("全元素") : *SpellbookStyle::ElementName(Scroll->Element)), *Ownership, *Cost));
}
FText UAscendSpellbookWidget::CollectionText() const
{
    auto* Spellbook = Book(); auto* Catalog = Spellbook ? Spellbook->GetCatalog() : nullptr;
    const FString Progress = Catalog && Catalog->bUnlockByLevelDrops ? FString::Printf(TEXT("Lv.%d · "), Spellbook->GetCharacterLevel()) :
        Catalog && Catalog->bUnlockByDungeonCompletions ? FString::Printf(TEXT("通关 %d 次 · "), Spellbook->GetCompletionProgress()) : FString();
    return FText::FromString(FString::Printf(TEXT("%s已学会 %d / %d"), *Progress, Spellbook ? Spellbook->GetLearnedScrolls().Num() : 0, Catalog ? Catalog->Scrolls.Num() : 0));
}
FText UAscendSpellbookWidget::AvailabilityText() const
{
    if (GetSelectedElement() == EAscendElement::None) { return FText::FromString(TEXT("请先选择角色元素，主动与被动卷轴都需与自身元素一致。")); }
    FText Reason;
    if (Book() && !Book()->GetLastError().IsEmpty()) { return Book()->GetLastError(); }
    if (IsValid(Magic) && Magic->CanConfigure(Reason)) { return FText::FromString(TEXT("安全节点 · 当前职业与元素的配置自动保存，切回时恢复。通用卷轴也需符合当前元素。")); }
    return FText::FromString(TEXT("当前仅可查阅 · ") + (Reason.IsEmpty() ? FString(TEXT("请前往营火或安全节点配置魔法。")) : Reason.ToString()));
}
FText UAscendSpellbookWidget::EquipLabel() const
{
    return FText::FromString(FString::Printf(TEXT("装入%s %d  [Enter / A]"), bSelectingPassives ? TEXT("被动印记") : TEXT("主动技能"), SelectedSlot));
}
bool UAscendSpellbookWidget::CanEquipSelected() const
{
    FText Reason;
    auto* Scroll = SelectedScroll(); auto* Spellbook = Book();
    return IsValid(Magic) && Scroll && Scroll->IsPassive() == bSelectingPassives && Spellbook && Spellbook->IsLearned(Scroll->SpellId)
        && Magic->CanEquipElement(Scroll, Reason) && Magic->CanConfigure(Reason);
}
bool UAscendSpellbookWidget::CanClearSlot() const
{
    FText Reason;
    return IsValid(Magic) && SelectedSlotScroll() && Magic->CanConfigure(Reason);
}
FReply UAscendSpellbookWidget::ToggleSlotGroup() { return SelectSlotGroup(!bSelectingPassives); }
FReply UAscendSpellbookWidget::SelectSlotGroup(bool bPassive)
{
    if (bSelectingPassives != bPassive) { bSelectingPassives = bPassive; SelectedIndex = 0; Status = FText::GetEmpty(); Refresh(); }
    return FReply::Handled();
}
FReply UAscendSpellbookWidget::SelectGroupSlot(int32 SpellSlotIndex, bool bPassive)
{
    SelectSlotGroup(bPassive); return SelectSlot(SpellSlotIndex);
}
void UAscendSpellbookWidget::HandleElementChanged()
{
    Status = Book() ? Book()->GetLastError() : FText::GetEmpty(); SelectedIndex = 0; Refresh();
}
FReply UAscendSpellbookWidget::SelectSlot(int32 SpellSlotIndex)
{
    SelectedSlot = FMath::Clamp(SpellSlotIndex, 1, 3); Status = FText::GetEmpty(); return FReply::Handled();
}
FReply UAscendSpellbookWidget::SelectScroll(int32 Index)
{
    if (VisibleScrolls.IsValidIndex(Index))
    {
        SelectedIndex = Index; Status = FText::GetEmpty(); RebuildDetails();
        if (ScrollView && ScrollRows.IsValidIndex(Index)) { ScrollView->ScrollDescendantIntoView(ScrollRows[Index], true); }
    }
    return FReply::Handled();
}
void UAscendSpellbookWidget::MoveSelection(int32 Direction)
{
    if (!VisibleScrolls.IsEmpty()) { SelectScroll((SelectedIndex + Direction + VisibleScrolls.Num()) % VisibleScrolls.Num()); }
}
void UAscendSpellbookWidget::ChangeSlot(int32 Direction) { SelectSlot((SelectedSlot - 1 + Direction + 3) % 3 + 1); }

FReply UAscendSpellbookWidget::EquipSelected()
{
    if (FPlatformTime::Seconds() < AcceptAfter) { return FReply::Handled(); }
    FText Reason;
    auto* Scroll = SelectedScroll(); auto* Spellbook = Book();
    if (!IsValid(Magic) || !Scroll || !Spellbook) { return FReply::Handled(); }
    if (!Magic->CanConfigure(Reason)) { Status = Reason; return FReply::Handled(); }
    if (!Magic->CanEquipElement(Scroll, Reason)) { Status = Reason; return FReply::Handled(); }
    if (Scroll->IsPassive() != bSelectingPassives) { Status = FText::FromString(TEXT("主动卷轴与被动印记需要装入各自的槽位。")); return FReply::Handled(); }
    if (!Spellbook->IsLearned(Scroll->SpellId)) { Status = FText::FromString(SpellbookStyle::UnlockText(Spellbook, Scroll)); return FReply::Handled(); }
    if (bSelectingPassives ? Magic->EquipPassiveScroll(SelectedSlot, Scroll->SpellId) : Magic->EquipScroll(SelectedSlot, Scroll->SpellId))
    {
        Status = FText::FromString(FString::Printf(TEXT("已保存 · %s %d 装备「%s」。"), bSelectingPassives ? TEXT("被动印记") : TEXT("主动技能"), SelectedSlot, *Scroll->DisplayName.ToString()));
        Refresh();
    }
    else { Status = Magic->GetLastCastFailure().IsEmpty() ? FText::FromString(TEXT("装备未完成，请确认已处于安全节点。")) : Magic->GetLastCastFailure(); }
    return FReply::Handled();
}
FReply UAscendSpellbookWidget::ClearSlot()
{
    if (FPlatformTime::Seconds() < AcceptAfter || !IsValid(Magic)) { return FReply::Handled(); }
    FText Reason;
    if (!Magic->CanConfigure(Reason)) { Status = Reason; return FReply::Handled(); }
    if (bSelectingPassives ? Magic->EquipPassiveScroll(SelectedSlot, NAME_None) : Magic->EquipScroll(SelectedSlot, NAME_None))
    {
        Status = FText::FromString(FString::Printf(TEXT("已保存 · %s %d 已卸下，卷轴仍保留在魔法书中。"), bSelectingPassives ? TEXT("被动印记") : TEXT("主动技能"), SelectedSlot)); Refresh();
    }
    else { Status = Magic->GetLastCastFailure().IsEmpty() ? FText::FromString(TEXT("卸下未完成，请重试。")) : Magic->GetLastCastFailure(); }
    return FReply::Handled();
}
FReply UAscendSpellbookWidget::Close()
{
    if (IsValid(Magic)) { Magic->CloseSpellbook(); }
    else { ReleaseInput(); RemoveFromParent(); }
    return FReply::Handled();
}

FReply UAscendSpellbookWidget::NativeOnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (Event.IsRepeat()) { return FReply::Handled(); }
    if (Key == EKeys::Escape || Key == EKeys::K || Key == EKeys::Gamepad_FaceButton_Right) { return Close(); }
    if (Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom) { return EquipSelected(); }
    if (Key == EKeys::Delete || Key == EKeys::Gamepad_FaceButton_Left) { return ClearSlot(); }
    if (Key == EKeys::Tab || Key == EKeys::Gamepad_FaceButton_Top) { return ToggleSlotGroup(); }
    if (Key == EKeys::One) { return SelectSlot(1); }
    if (Key == EKeys::Two) { return SelectSlot(2); }
    if (Key == EKeys::Three) { return SelectSlot(3); }
    if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up) { MoveSelection(-1); }
    else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down) { MoveSelection(1); }
    else if (Key == EKeys::Left || Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_DPad_Left) { ChangeSlot(-1); }
    else if (Key == EKeys::Right || Key == EKeys::Gamepad_RightShoulder || Key == EKeys::Gamepad_DPad_Right) { ChangeSlot(1); }
    return FReply::Handled();
}
FReply UAscendSpellbookWidget::NativeOnKeyUp(const FGeometry&, const FKeyEvent&) { return FReply::Handled(); }
FReply UAscendSpellbookWidget::NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) { return FReply::Handled(); }
FReply UAscendSpellbookWidget::NativeOnMouseButtonUp(const FGeometry&, const FPointerEvent&) { return FReply::Handled(); }
FReply UAscendSpellbookWidget::NativeOnAnalogValueChanged(const FGeometry&, const FAnalogInputEvent& Event)
{
    if (FMath::Abs(Event.GetAnalogValue()) > .55f && FPlatformTime::Seconds() >= NextAnalogAt)
    {
        if (Event.GetKey() == EKeys::Gamepad_LeftY) { MoveSelection(Event.GetAnalogValue() > 0.f ? -1 : 1); NextAnalogAt = FPlatformTime::Seconds() + .22; }
        else if (Event.GetKey() == EKeys::Gamepad_LeftX) { ChangeSlot(Event.GetAnalogValue() > 0.f ? 1 : -1); NextAnalogAt = FPlatformTime::Seconds() + .22; }
    }
    return FReply::Handled();
}
