#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
#include "Player/AscendGMPanel.h"
#if WITH_EDITOR
#include "Editor.h"
#endif
#include "Algo/AllOf.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "World/AscendDevRoleStation.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/StringOutputDevice.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
const TCHAR* Usage = TEXT("gm xp <正整数> | gm nocd <on/off> | gm scrolls | gm reset | gm role <Saber/Fighter/Archer> | gm element <Wind/Thunder/Water/Fire/Earth/None> | gm status | gm help");

struct FGMElementChoice
{
    EAscendElement Element;
    const TCHAR* Key;
    const TCHAR* Label;
};

constexpr FGMElementChoice GMElements[] = {
    {EAscendElement::Wind, TEXT("Wind"), TEXT("风")},
    {EAscendElement::Thunder, TEXT("Thunder"), TEXT("雷")},
    {EAscendElement::Water, TEXT("Water"), TEXT("水")},
    {EAscendElement::Fire, TEXT("Fire"), TEXT("火")},
    {EAscendElement::Earth, TEXT("Earth"), TEXT("土")},
    {EAscendElement::None, TEXT("None"), TEXT("无元素")}
};

void RunGM(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
{
    if (Args.IsEmpty() || Args[0].Equals(TEXT("help"), ESearchCase::IgnoreCase))
    {
        Out.Log(Usage);
        return;
    }
    auto* PC = World && World->IsGameWorld() && World->GetNetMode() == NM_Standalone ? World->GetFirstPlayerController() : nullptr;
    auto* Book = PC && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UAscendSpellbookSubsystem>() : nullptr;
    if (!Book || !PC->GetPawn())
    {
        Out.Log(TEXT("请在单人 PIE 或开发版游戏中控制角色后使用 GM。"));
        return;
    }

    const FString Command = Args[0].ToLower();
    auto* Elements = PC->GetPawn()->FindComponentByClass<UAscendElementComponent>();
    if (Command == TEXT("element") && Args.Num() == 2)
    {
        for (const auto& Choice : GMElements)
        {
            if (!Args[1].Equals(Choice.Key, ESearchCase::IgnoreCase) && Args[1] != Choice.Label) { continue; }
            if (!Elements || !Elements->SetElement(Choice.Element))
            {
                Out.Log(TEXT("当前无法切换元素，请等角色回到可操作状态再试。"));
                return;
            }
            Out.Logf(TEXT("当前元素：%s"), Choice.Label);
            return;
        }
        Out.Log(Usage);
        return;
    }
    if (Command == TEXT("role") && Args.Num() == 2)
    {
        const FName Role(*Args[1]);
        if (Role != TEXT("Saber") && Role != TEXT("Fighter") && Role != TEXT("Archer")) { Out.Log(Usage); return; }
        if (UGameplayStatics::GetCurrentLevelName(PC) == TEXT("L_SkyCity"))
        {
            auto* Current = Cast<AAscendPlayerCharacter>(PC->GetPawn());
            UClass* Class = GetDefault<AAscendJourneyDirector>()->ResolveProfessionPawn(Role);
            if (!Current || !Class || !Class->IsChildOf(AAscendPlayerCharacter::StaticClass()))
            {
                Out.Log(TEXT("当前角色或目标职业不可用。"));
                return;
            }
            if (Current->GetClass() != Class)
            {
                if (!Current->Elements || !Current->Elements->SaveForLevelTravel())
                {
                    Out.Log(TEXT("角色元素尚未就绪，请稍后重试。"));
                    return;
                }
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* Next = World->SpawnActor<AAscendPlayerCharacter>(Class, Current->GetActorLocation(), Current->GetActorRotation(), Params);
                if (!Next) { Out.Log(TEXT("生成目标职业失败。")); return; }
                PC->Possess(Next);
                if (PC->GetPawn() != Next)
                {
                    Next->Destroy();
                    PC->Possess(Current);
                    Out.Log(TEXT("接管目标职业失败。"));
                    return;
                }
                Current->Destroy();
            }
            Out.Logf(TEXT("已选择 %s"), *Role.ToString());
            return;
        }
        if (UGameplayStatics::GetCurrentLevelName(PC) == TEXT("DevelopmentMap"))
        {
            UClass* PawnClass = GetDefault<AAscendJourneyDirector>()->ResolveProfessionPawn(Role);
            for (TActorIterator<AAscendDevRoleStation> It(World); It; ++It)
            {
                if (PawnClass && It->Character.Get() == PawnClass)
                {
                    if (It->SelectCharacter(PC)) { Out.Logf(TEXT("已选择 %s"), *Role.ToString()); }
                    else { Out.Log(TEXT("角色元素尚未就绪，请稍后重试。")); }
                    return;
                }
            }
            Out.Log(TEXT("开发地图缺少对应角色台。"));
            return;
        }
        auto* Director = AAscendJourneyDirector::FindDirector(World);
        if (Director && Director->SelectPlayableProfession(Role)) { Out.Logf(TEXT("已选择 %s"), *Role.ToString()); }
        else { Out.Log(TEXT("请在旅程地图就绪后、地牢外选择角色。")); }
        return;
    }
    if (Command == TEXT("nocd") && Args.Num() == 2)
    {
        const FString Value = Args[1].ToLower();
        if (Value != TEXT("on") && Value != TEXT("off")) { Out.Log(Usage); return; }
        const bool bEnable = Value == TEXT("on");
        Book->GMSetNoCooldown(bEnable);
        if (auto* Combat = PC->GetPawn()->FindComponentByClass<UAscendMeleeCombatComponent>(); Combat && bEnable)
        {
            Combat->GMClearSkillCooldowns();
        }
        Out.Log(bEnable ? TEXT("GM 玩家技能无冷却已开启") : TEXT("GM 玩家技能无冷却已关闭"));
        return;
    }
    if (Command == TEXT("xp") && Args.Num() == 2)
    {
        const FString& Number = Args[1];
        if (Number.IsEmpty() || !Algo::AllOf(Number, [](TCHAR C){ return C >= '0' && C <= '9'; }))
        {
            Out.Log(Usage);
            return;
        }
        if (!Book->GMAddXP(FCString::Atoi64(*Number))) { Out.Log(Book->GetLastError().ToString()); return; }
    }
    else if (Command == TEXT("reset") && Args.Num() == 1)
    {
        if (!Book->GMResetProgression()) { Out.Log(Book->GetLastError().ToString()); return; }
    }
    else if (Command == TEXT("scrolls") && Args.Num() == 1)
    {
        if (!Book->GMUnlockScrolls()) { Out.Log(Book->GetLastError().ToString()); return; }
    }
    else if (Command != TEXT("status") || Args.Num() != 1) { Out.Log(Usage); return; }
    const TCHAR* CurrentElement = TEXT("未知");
    for (const auto& Choice : GMElements)
    {
        if (Elements && Choice.Element == Elements->GetElement()) { CurrentElement = Choice.Label; break; }
    }
    Out.Logf(TEXT("GM 元素 %s | 等级 %d | 总经验 %lld | 已学卷轴 %d/%d | 无冷却 %s"), CurrentElement, Book->GetCharacterLevel(),
        Book->GetTotalExperience(), Book->GetLearnedScrolls().Num(), Book->GetCatalog() ? Book->GetCatalog()->Scrolls.Num() : 0,
        Book->GMHasNoCooldown() ? TEXT("开") : TEXT("关"));
}

FAutoConsoleCommandWithWorldArgsAndOutputDevice GMCommand(TEXT("gm"), Usage,
    FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&RunGM), ECVF_Cheat);

#if WITH_EDITOR
class SAscendGMPanel final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SAscendGMPanel) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        ChildSlot.Padding(10)
        [
        SNew(SBox).WidthOverride(365)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)
                [
                    SNew(SSpinBox<int32>).MinValue(1).MaxValue(MAX_int32).MaxSliderValue(10000)
                    .Value(1000).OnValueChanged_Lambda([this](int32 Value){ XP = Value; })
                ]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(SButton).IsFocusable(false).ContentPadding(FMargin(12, 5))
                    .Text(FText::FromString(TEXT("增加经验")))
                    .OnClicked_Lambda([this](){ return Execute({TEXT("xp"), FString::FromInt(XP)}); })
                ]
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
            [
                SNew(SButton).IsFocusable(false).ContentPadding(FMargin(10, 5))
                .Text_Lambda([this](){ return FText::FromString(NoCooldown() ? TEXT("关闭技能无冷却") : TEXT("开启技能无冷却")); })
                .OnClicked_Lambda([this](){ return Execute({TEXT("nocd"), NoCooldown() ? TEXT("off") : TEXT("on")}); })
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 0)
            [
                SNew(SButton).IsFocusable(false).ContentPadding(FMargin(10, 5))
                .Text(FText::FromString(TEXT("解锁全部满级卷轴")))
                .OnClicked_Lambda([this](){ return Execute({TEXT("scrolls")}); })
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
            [
                SNew(SButton).IsFocusable(false).ContentPadding(FMargin(10, 5))
                .Text(FText::FromString(TEXT("重置等级和卷轴")))
                .OnClicked_Lambda([this](){ return Execute({TEXT("reset")}); })
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1)
                [
                    SNew(SButton).IsFocusable(false).Text(FText::FromString(TEXT("剑士")))
                    .OnClicked_Lambda([this](){ return Execute({TEXT("role"), TEXT("Saber")}); })
                ]
                + SHorizontalBox::Slot().FillWidth(1)
                [
                    SNew(SButton).IsFocusable(false).Text(FText::FromString(TEXT("拳师")))
                    .OnClicked_Lambda([this](){ return Execute({TEXT("role"), TEXT("Fighter")}); })
                ]
                + SHorizontalBox::Slot().FillWidth(1)
                [
                    SNew(SButton).IsFocusable(false).Text(FText::FromString(TEXT("弓箭手")))
                    .OnClicked_Lambda([this](){ return Execute({TEXT("role"), TEXT("Archer")}); })
                ]
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
            [
                MakeElementButtons()
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 9, 0, 0)
            [
                SAssignNew(Result, STextBlock).AutoWrapText(true)
                .ColorAndOpacity(FLinearColor(.82f, .88f, .93f))
            ]
            ]
        ];
        Execute({TEXT("status")});
    }

private:
    TSharedRef<SWidget> MakeElementButtons()
    {
        auto Row = SNew(SHorizontalBox);
        for (const auto& Choice : GMElements)
        {
            Row->AddSlot().AutoWidth().Padding(0, 0, 2, 0)
            [
                SNew(SButton).IsFocusable(false).ContentPadding(FMargin(6, 4))
                .Text(FText::FromString(Choice.Label))
                .OnClicked_Lambda([this, Choice](){ return Execute({TEXT("element"), Choice.Key}); })
            ];
        }
        return Row;
    }

    FReply Execute(const TArray<FString>& Args)
    {
        FStringOutputDevice Output;
        RunGM(Args, GEditor ? GEditor->PlayWorld.Get() : nullptr, Output);
        Result->SetText(FText::FromString(Output.TrimStartAndEnd()));
        return FReply::Handled();
    }

    bool NoCooldown() const
    {
        auto* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
        auto* GI = World ? World->GetGameInstance() : nullptr;
        auto* Book = GI ? GI->GetSubsystem<UAscendSpellbookSubsystem>() : nullptr;
        return Book && Book->GMHasNoCooldown();
    }

    TSharedPtr<STextBlock> Result;
    int32 XP = 1000;
};
#endif
}

#if WITH_EDITOR
TSharedRef<SWidget> MakeAscendGMPanel()
{
    return SNew(SAscendGMPanel);
}
#endif
#endif
