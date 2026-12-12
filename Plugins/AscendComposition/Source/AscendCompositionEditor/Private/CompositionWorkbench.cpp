#include "CompositionWorkbench.h"
#include "AscendCompositionActor.h"
#include "AscendCompositionGenerator.h"
#include "AscendCompositionEditorLibrary.h"
#include "CompositionViewport.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetThumbnail.h"
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "Selection.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "HAL/PlatformApplicationMisc.h"
#include "FileHelpers.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "PropertyCustomizationHelpers.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace CompositionUI
{
    // FAssetThumbnail stores asset metadata, not a GC reference. Keep each rendered
    // copy alive with its widget even if an asset notification invalidates the cache.
    class SMaterialThumbnail final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SMaterialThumbnail) {}
            SLATE_ARGUMENT(UStaticMesh*, MeshObject)
            SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            MeshReference.Reset(InArgs._MeshObject);
            ChildSlot[InArgs._Content.Widget];
        }

    private:
        TStrongObjectPtr<UStaticMesh> MeshReference;
    };

    const FLinearColor Background = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("111518")));
    const FLinearColor Panel = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("191e22")));
    const FLinearColor Alternate = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("1e2429")));
    const FLinearColor Border = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("2c343b")));
    const FLinearColor Text = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("e3e9ed")));
    const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("8b979f")));
    const FLinearColor Accent = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("cfef8a")));
    const FLinearColor Selected = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("2a332a")));
    const FLinearColor DarkText = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("273519")));
    const FSlateRoundedBoxBrush CardBrush(Alternate, 6.f);
    const FSlateRoundedBoxBrush SelectedBrush(Selected, 6.f, FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("67794d"))), 1.f);
    const FSlateRoundedBoxBrush NatureBrush(Selected, 8.f, FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("48563c"))), 1.f);
    const FSlateRoundedBoxBrush TagBrush(Selected, 4.f, FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("445538"))), 1.f);
    const FSlateRoundedBoxBrush ToastBrush(Selected, 6.f, FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("6c825a"))), 1.f);

    const FButtonStyle& ButtonStyle(bool bPrimary = false)
    {
        static const FButtonStyle Normal = FButtonStyle()
            .SetNormal(FSlateRoundedBoxBrush(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("242c32"))), 6.f, Border, 1.f))
            .SetHovered(FSlateRoundedBoxBrush(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("313c43"))), 6.f, Muted, 1.f))
            .SetPressed(FSlateRoundedBoxBrush(Selected, 6.f, Accent, 1.f))
            .SetNormalPadding(FMargin(10, 7)).SetPressedPadding(FMargin(10, 7));
        static const FButtonStyle Primary = FButtonStyle(Normal)
            .SetNormal(FSlateRoundedBoxBrush(Accent, 6.f))
            .SetHovered(FSlateRoundedBoxBrush(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("dcffa1"))), 6.f))
            .SetPressed(FSlateRoundedBoxBrush(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("a9c86a"))), 6.f));
        return bPrimary ? Primary : Normal;
    }
    TSharedRef<STextBlock> Label(const FString& Value, int32 Size = 10, const FLinearColor& Color = Text, bool bBold = false)
    {
        return SNew(STextBlock).Text(FText::FromString(Value))
            .Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size)).ColorAndOpacity(Color);
    }
    TSharedRef<SButton> Button(const FString& Value, TFunction<FReply()> Action, const FString& Tip = FString(), bool bPrimary = false)
    {
        return SNew(SButton).ButtonStyle(&ButtonStyle(bPrimary)).ToolTipText(FText::FromString(Tip))
            .OnClicked_Lambda(MoveTemp(Action))[Label(Value, 10, bPrimary ? DarkText : Text, bPrimary)];
    }
    TSharedRef<SButton> Link(const FString& Value, TFunction<FReply()> Action, const FString& Tip = FString())
    {
        return SNew(SButton).ButtonStyle(FAppStyle::Get(), "NoBorder").ContentPadding(0)
            .ToolTipText(FText::FromString(Tip)).OnClicked_Lambda(MoveTemp(Action))[Label(Value, 9, Muted)];
    }
    TSharedRef<SButton> IconButton(const FName IconName, TFunction<FReply()> Action, const FString& Tip)
    {
        return SNew(SButton).ButtonStyle(&ButtonStyle()).ContentPadding(FMargin(8, 7))
            .ToolTipText(FText::FromString(Tip)).OnClicked_Lambda(MoveTemp(Action))
            [SNew(SBox).WidthOverride(16).HeightOverride(16)
                [SNew(SImage).Image(FAppStyle::GetBrush(IconName)).ColorAndOpacity(Text)]];
    }
    TSharedRef<SWidget> Heading(const FString& Eyebrow, const FString& Name)
    {
        return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Label(Eyebrow, 8, Muted)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 0)[Label(Name, 16, Text, true)];
    }
    TSharedRef<SWidget> Hint(const FString& Value)
    {
        return SNew(STextBlock).Text(FText::FromString(Value)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
            .ColorAndOpacity(Muted).AutoWrapText(true).LineHeightPercentage(1.4f);
    }
    TSharedRef<SWidget> RuleLabel(const FString& Name, const FString& Tag)
    {
        return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Label(Name)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)[Label(Tag, 8, Muted)];
    }
}
using namespace CompositionUI;

void SCompositionWorkbench::Construct(const FArguments& InArgs)
{
    ThumbnailPool = MakeShared<FAssetThumbnailPool>(128);
    GEditor->RegisterForUndo(this);
    SelectionHandle = USelection::SelectionChangedEvent.AddSP(this, &SCompositionWorkbench::OnSelectionChanged);
    PropertyHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(this, &SCompositionWorkbench::OnObjectChanged);
    MapHandle = FEditorDelegates::OnMapOpened.AddLambda([this](const FString&, bool)
    {
        BoundActor.Reset();
        RecordThumbnails.Empty();
        DiscoverActor();
        bRefreshPending = true;
    });
    ChildSlot
    [
        SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Background).Padding(0)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[BuildHeader()]
            + SVerticalBox::Slot().FillHeight(1)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(264)[BuildLibrary()]]
                + SHorizontalBox::Slot().FillWidth(1)[BuildWorkspace()]
                + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(286)[BuildInspector()]]
            ]
        ]
    ];
    DiscoverActor();
    Refresh(true);
}

SCompositionWorkbench::~SCompositionWorkbench()
{
    EndSlider();
    if (GEditor) GEditor->UnregisterForUndo(this);
    USelection::SelectionChangedEvent.Remove(SelectionHandle);
    FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyHandle);
    FEditorDelegates::OnMapOpened.Remove(MapHandle);
}

TSharedRef<SWidget> SCompositionWorkbench::BuildHeader()
{
    return SNew(SBox).HeightOverride(66)
    [
        SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Panel).Padding(FMargin(23, 12))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 13, 0)[Label(TEXT("▧"), 25, Accent)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(TEXT("Composition Maker"), 15, Text, true)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(13, 0)[Label(TEXT("/"), 15, Muted)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(TEXT("组合工作台"), 12, Muted)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(13, 0)[Label(TEXT("UE STUDIO"), 8, Muted)]
            + SHorizontalBox::Slot().FillWidth(1)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 15, 0)
            [SNew(STextBlock).Text_Lambda([this]
            {
                if (GEditor && GEditor->PlayWorld) return FText::FromString(TEXT("● PIE 中只读"));
                if (Preset() && Preset()->GetOutermost()->IsDirty()) return FText::FromString(TEXT("● DA 未保存"));
                return FText::FromString(TEXT("● 本地编辑器"));
            }).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(Accent)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
            [Link(TEXT("保存 DA"), [this]
            {
                if (CanEdit() && Preset())
                {
                    TArray<UPackage*> Packages{Preset()->GetOutermost()};
                    FEditorFileUtils::PromptForCheckoutAndSave(Packages, true, false);
                    Notify(Preset()->GetOutermost()->IsDirty() ? TEXT("DA 尚未保存，请检查资产写入状态。") : TEXT("当前预设 DA 已保存。"));
                }
                return FReply::Handled();
            }, TEXT("保存当前预设 DA；组合记录随关卡保存"))]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
            [Button(TEXT("使用指南  ?"), [this] { return Help(); })]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SComboButton).ButtonStyle(&ButtonStyle()).OnGetMenuContent(this, &SCompositionWorkbench::BuildExportMenu)
                .ButtonContent()[Label(TEXT("导出组合  ↗"))]]
        ]
    ];
}

TSharedRef<SWidget> SCompositionWorkbench::BuildLibrary()
{
    return SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Panel).Padding(FMargin(0, 1, 1, 0))
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(21, 22, 21, 0)
        [SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1)[Heading(TEXT("01 / COLLECTION"), TEXT("道具库"))]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(STextBlock).Text_Lambda([this]
            {
                int32 Count = 0;
                if (Preset()) for (const auto& Item : Preset()->Entries) Count += Item.bEnabled ? 1 : 0;
                return FText::FromString(FString::Printf(TEXT("%d 类"), Count));
            }).ColorAndOpacity(Muted).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))]]
        + SVerticalBox::Slot().AutoHeight().Padding(21, 8, 21, 17)[Hint(TEXT("选择道具，搭建你的组合。"))]
        + SVerticalBox::Slot().AutoHeight().Padding(17, 0, 17, 12)
        [SNew(SHorizontalBox).IsEnabled_Lambda([this] { return CanEdit(); })
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
            [SNew(SObjectPropertyEntryBox).AllowedClass(UAscendCompositionPreset::StaticClass()).AllowClear(false)
                .DisplayThumbnail(false).DisplayUseSelected(false).DisplayBrowse(false)
                .ObjectPath_Lambda([this] { return Preset() ? Preset()->GetPathName() : FString(); })
                .OnObjectChanged(this, &SCompositionWorkbench::SetPreset)]
            + SHorizontalBox::Slot().AutoWidth().Padding(7, 0, 0, 0)
            [IconButton(FName(TEXT("Icons.Refresh")), [this] { return ResetPreset(); }, TEXT("重置为打开此预设时的规则，再生成；可撤销"))]]
        + SVerticalBox::Slot().AutoHeight().Padding(17, 0, 17, 12)
        [Button(TEXT("绑定所选 / 新建组合"), [this] { return BindOrCreate(); }, TEXT("绑定所选组合 Actor；没有选中组合时，在关卡创建一个新组合 Actor"))]
        + SVerticalBox::Slot().AutoHeight().Padding(20, 0, 20, 12)
        [SNew(STextBlock).Text_Lambda([this] { return FText::FromString(BoundActor.IsValid() ? TEXT("↳ ") + BoundActor->GetActorLabel() : TEXT("尚未绑定关卡中的组合 Actor")); })
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8)).ColorAndOpacity(Muted).AutoWrapText(true)]
        + SVerticalBox::Slot().AutoHeight().Padding(20, 0, 20, 10)
        [SNew(SHorizontalBox).IsEnabled_Lambda([this] { return CanEdit() && Preset(); })
            + SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("参与生成"), 9, Muted)]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)
            [Link(TEXT("全选"), [this]
            {
                EditPreset(FText::FromString(TEXT("启用全部组合道具")), [](auto& P) { for (auto& E : P.Entries) E.bEnabled = true; });
                bLibraryRefreshPending = true;
                return FReply::Handled();
            })]
            + SHorizontalBox::Slot().AutoWidth()
            [Link(TEXT("清空"), [this]
            {
                EditPreset(FText::FromString(TEXT("禁用全部组合道具")), [](auto& P) { for (auto& E : P.Entries) E.bEnabled = false; });
                bLibraryRefreshPending = true;
                return FReply::Handled();
            })]]
        + SVerticalBox::Slot().FillHeight(1).Padding(12, 0)
        [SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(AssetList, SVerticalBox)]]
        + SVerticalBox::Slot().AutoHeight().Padding(20, 15, 20, 19)
        [SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)[Label(TEXT("◇"), 25, Accent)]
            + SHorizontalBox::Slot().FillWidth(1)[Hint(TEXT("标签控制摆放规则\n先选道具，再点生成组合\n规则直接编辑共享 DA，支持撤销。"))]]
    ];
}

TSharedRef<SWidget> SCompositionWorkbench::BuildWorkspace()
{
    const auto ViewButton = [this](const FName IconName, const FString& Tip, TFunction<FReply()> Action, TFunction<bool()> Active = {})
    {
        return SNew(SBox).WidthOverride(31).HeightOverride(31)
            [SNew(SButton).ButtonStyle(&ButtonStyle()).ContentPadding(3).HAlign(HAlign_Center).VAlign(VAlign_Center)
                .ToolTipText(FText::FromString(Tip)).OnClicked_Lambda(MoveTemp(Action))
                [SNew(SBox).WidthOverride(16).HeightOverride(16)
                    [SNew(SImage).Image(FAppStyle::GetBrush(IconName))
                        .ColorAndOpacity_Lambda([Active] { return Active && Active() ? Accent : Muted; })]]];
    };
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [SNew(SBox).HeightOverride(62)
            [SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Alternate).Padding(FMargin(17, 13))
                [SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
                    [SNew(SBox).IsEnabled_Lambda([this] { return CanEdit() && Preset(); })[Button(TEXT("✦  生成组合   G"), [this] { return Generate(); }, TEXT("每次生成保留一条新记录"), true)]]
                    + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
                    [SNew(SBox).IsEnabled_Lambda([this] { return CanEdit() && Record() && !Record()->Items.IsEmpty(); })[Button(TEXT("随机旋转"), [this] { return Randomize(); }, TEXT("轻微改变朝向，重新检查承托、范围和重叠"))]]
                    + SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 10, 0).VAlign(VAlign_Center)[Label(TEXT("│"), 14, Muted)]
                    + SHorizontalBox::Slot().AutoWidth()
                    [SNew(SBox).IsEnabled_Lambda([this] { return CanEdit() && Record() && !Record()->Items.IsEmpty(); })[Button(TEXT("烘焙到关卡"), [this] { return Bake(); }, TEXT("创建独立 StaticMeshActor；烘焙后可用关卡工具精修，支持撤销"))]]
                    + SHorizontalBox::Slot().FillWidth(1)
                    + SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)
                    [SNew(SBox).IsEnabled_Lambda([] { return GEditor && !GEditor->PlayWorld && GEditor->Trans && GEditor->Trans->CanUndo(); })[IconButton(FName(TEXT("GenericCommands.Undo")), [this] { return Undo(); }, TEXT("撤销上一步 Ctrl+Z"))]]
                ]]]
        + SVerticalBox::Slot().FillHeight(1)
        [SNew(SOverlay)
            + SOverlay::Slot()[SAssignNew(Viewport, SCompositionViewport).OnItemSelected(this, &SCompositionWorkbench::SelectViewportItem)]
            + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Top).Padding(22, 18, 20, 0)
            [SNew(SHorizontalBox).Visibility(EVisibility::HitTestInvisible)
                + SHorizontalBox::Slot().FillWidth(1)
                [SNew(STextBlock).Text_Lambda([this]
                {
                    return FText::FromString(FString::Printf(TEXT("●  %s  / %s"), Record() ? *Record()->Name : TEXT("Composition Studio"), Viewport && Viewport->IsTop() ? TEXT("俯视视图") : TEXT("透视视图")));
                }).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(Text)]
                + SHorizontalBox::Slot().AutoWidth()[Label(TEXT("规则摆放"), 9, Muted)]]
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(SVerticalBox).Visibility_Lambda([this] { return !Record() || Record()->Items.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Label(TEXT("◇"), 48, Accent)]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 8).HAlign(HAlign_Center)[Label(TEXT("从一组道具开始"), 18)]
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Label(TEXT("在左侧选择道具，然后生成你的第一个组合。"), 10, Muted)]]
            + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 67, 18, 0)
            [SNew(SBorder).BorderImage(&CardBrush).Padding(4)
                [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[ViewButton(FName(TEXT("WorldPartition.FocusSelection")), TEXT("聚焦组合 F"), [this] { Viewport->Focus(); return FReply::Handled(); })]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 3)[ViewButton(FName(TEXT("EditorViewport.Top")), TEXT("切换俯视 / 透视"), [this] { bTopView = !bTopView; Viewport->ToggleTop(); return FReply::Handled(); }, [this] { return Viewport && Viewport->IsTop(); })]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 3)[ViewButton(FName(TEXT("AssetEditor.ToggleShowBounds")), TEXT("显示 / 隐藏包围盒"), [this] { bBounds = !bBounds; Viewport->ToggleBounds(); return FReply::Handled(); }, [this] { return Viewport && Viewport->IsBounds(); })]
                    + SVerticalBox::Slot().AutoHeight()[ViewButton(FName(TEXT("ViewportToolbar.SetShowGrid")), TEXT("显示 / 隐藏网格"), [this] { bGrid = !bGrid; Viewport->ToggleGrid(); return FReply::Handled(); }, [this] { return Viewport && Viewport->IsGrid(); })]]]
            + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(22, 0, 0, 16)
            [SNew(STextBlock).Text(FText::FromString(TEXT("左键选择 · 右键观察 + WASD/QE · 中键平移 · Alt+左键环绕 · 滚轮推拉")))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8)).ColorAndOpacity(Muted)
                .ToolTipText(FText::FromString(TEXT("左键选择物体；按住右键拖动观察，配合 WASD / Q / E 移动；中键平移；Alt + 左键环绕；滚轮推拉；右键 + 滚轮调节移动速度；F 聚焦。"))) ]
            + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 21, 16)
            [Label(TEXT("X   Y   Z ↑"), 8, Accent)]
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(20, 0, 20, 52)
            [SNew(SBorder).BorderImage(&ToastBrush).Padding(FMargin(15, 9))
                .Visibility_Lambda([this] { return FPlatformTime::Seconds() < ToastUntil ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                [SNew(STextBlock).Text_Lambda([this] { return FText::FromString(Toast); }).AutoWrapText(true)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(Text)]]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [SNew(SBox).HeightOverride(136)
            [SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Panel).Padding(0)
                [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(19, 12, 19, 9)
                    [SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 13, 0)
                        [SNew(STextBlock).Text_Lambda([this] { return FText::FromString(FString::Printf(TEXT("组合记录  %d"), BoundActor.IsValid() ? BoundActor->Records.Num() : 0)); })
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(Accent)]
                        + SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("切换查看 · 每次生成保留新版本"), 8, Muted)]
                        + SHorizontalBox::Slot().AutoWidth()
                        [SNew(SBox).IsEnabled_Lambda([this] { return CanEdit() && Record(); })[Link(TEXT("删除当前"), [this] { return DeleteRecord(); })]]]
                    + SVerticalBox::Slot().FillHeight(1).Padding(18, 0, 18, 12)
                    [SAssignNew(RecordScroll, SScrollBox).Orientation(Orient_Horizontal)
                        + SScrollBox::Slot()[SAssignNew(RecordList, SHorizontalBox)]]
                ]]]
        + SVerticalBox::Slot().AutoHeight()
        [SNew(SBox).HeightOverride(31)
            [SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Background).Padding(FMargin(17, 5))
                [SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1)
                    [SNew(STextBlock).Text_Lambda([this]
                    {
                        int32 LineEnd = INDEX_NONE;
                        const FString FirstLine = Status.FindChar(TEXT('\n'), LineEnd) ? Status.Left(LineEnd).TrimEnd() : Status;
                        return FText::FromString(TEXT("● ") + FirstLine);
                    }).Font(FCoreStyle::GetDefaultFontStyle("Regular", 8)).ColorAndOpacity(Accent)
                        .ToolTipText_Lambda([this] { return FText::FromString(Status); })]
                    + SHorizontalBox::Slot().AutoWidth().Padding(10, 0)
                    [SNew(STextBlock).Text_Lambda([this]
                    {
                        int32 Layers = 0;
                        if (Record()) for (const auto& Item : Record()->Items) Layers = FMath::Max(Layers, Item.Level);
                        return FText::FromString(FString::Printf(TEXT("%d 个物体 · %d 层"), Record() ? Record()->Items.Num() : 0, Layers));
                    }).Font(FCoreStyle::GetDefaultFontStyle("Regular", 8)).ColorAndOpacity(Muted)]
                    + SHorizontalBox::Slot().AutoWidth()[Label(TEXT("真实模型 · 几何摆放"), 8, Muted)]
                ]]];
}

TSharedRef<SWidget> SCompositionWorkbench::BuildInspector()
{
    return SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Panel).Padding(FMargin(1, 1, 0, 0))
        [SNew(SScrollBox) + SScrollBox::Slot()
            [SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(21, 22, 21, 0)[Heading(TEXT("02 / RULES"), TEXT("摆放规则"))]
                + SVerticalBox::Slot().AutoHeight().Padding(16, 18, 16, 0)
                [SNew(SBorder).BorderImage(&NatureBrush).Padding(FMargin(14, 13)).IsEnabled_Lambda([this] { return CanEdit() && Preset(); })
                    [SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()
                        [SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("自然程度  整个组合"), 10, Accent)]
                            + SHorizontalBox::Slot().AutoWidth()
                            [SNew(STextBlock).Text_Lambda([this] { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Naturalness() * 100))); }).ColorAndOpacity(Accent)]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 6)
                        [SNew(SSlider).Value_Lambda([this] { return Naturalness(); }).StepSize(.05f)
                            .SliderHandleColor(Accent).SliderBarColor(Muted)
                            .OnMouseCaptureBegin_Lambda([this] { BeginSlider(true); }).OnMouseCaptureEnd(this, &SCompositionWorkbench::EndSlider)
                            .OnValueChanged(this, &SCompositionWorkbench::SetNaturalness)]
                        + SVerticalBox::Slot().AutoHeight()
                        [SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(1)[Link(TEXT("规整 · 0%"), [this] { SetNaturalness(0); return FReply::Handled(); })]
                            + SHorizontalBox::Slot().AutoWidth()[Link(TEXT("自然 · 85%"), [this] { SetNaturalness(.85f); return FReply::Handled(); })]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
                        [Hint(TEXT("控制聚集、间距与水平朝向；尺寸变化由道具 DA 单独授权。"))]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
                        [SNew(SCheckBox).IsChecked_Lambda([this] { return BoundActor.IsValid() && BoundActor->bOverrideNaturalness ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
                            .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { EditActor(FText::FromString(TEXT("设置自然程度覆盖")), [State](auto& A) { A.bOverrideNaturalness = State == ECheckBoxState::Checked; }); })
                            [Label(TEXT("在此组合覆盖预设自然程度"), 8, Muted)]]
                    ]]
                + SVerticalBox::Slot().AutoHeight()[SAssignNew(InspectorBody, SBox)]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
                [SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Background).Padding(FMargin(20, 18))
                    .IsEnabled_Lambda([this] { return CanEdit(); })
                    [SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()
                        [SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("生成设置"), 10, Text, true)]
                            + SHorizontalBox::Slot().AutoWidth()[Label(TEXT("GLOBAL"), 8, Muted)]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 18, 0, 0)
                        [SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(TEXT("随机种子"), 9)]
                            + SHorizontalBox::Slot().AutoWidth()
                            [SNew(SBox).WidthOverride(100)[SNew(SSpinBox<int32>).MinValue(MIN_int32).MaxValue(MAX_int32).EnableSlider(false)
                                .Value_Lambda([this] { return BoundActor.IsValid() ? BoundActor->Seed : 184206; })
                                .OnValueCommitted_Lambda([this](int32 Value, ETextCommit::Type) { EditActor(FText::FromString(TEXT("修改组合种子")), [Value](auto& A) { A.Seed = Value; }); })]]
                            + SHorizontalBox::Slot().AutoWidth().Padding(5, 0, 0, 0)
                            [IconButton(FName(TEXT("Icons.Refresh")), [this] { EditActor(FText::FromString(TEXT("更换组合种子")), [](auto& A) { A.Seed = int32(FPlatformTime::Cycles() & MAX_int32); }); return FReply::Handled(); }, TEXT("更换随机种子"))]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 13, 0, 0)
                        [SNew(SCheckBox).IsChecked_Lambda([this] { return BoundActor.IsValid() && BoundActor->bLockSeed ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
                            .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { EditActor(FText::FromString(TEXT("锁定组合种子")), [State](auto& A) { A.bLockSeed = State == ECheckBoxState::Checked; }); })
                            [Label(TEXT("锁定种子，复现相同布局"), 9, Muted)]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 13, 0, 0)
                        [SNew(SCheckBox).IsChecked_Lambda([this] { return BoundActor.IsValid() && BoundActor->bUseRules ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
                            .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { EditActor(FText::FromString(TEXT("设置组合标签开关")), [State](auto& A) { A.bUseRules = State == ECheckBoxState::Checked; }); })
                            [Label(TEXT("生成时应用摆放标签"), 9, Muted)]]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
                        [Hint(TEXT("修改规则后点击生成；已有记录保持不变。地面计为第 1 层，完整物体必须位于范围 Box 内。每组最多 350 个，保留最多 50 组 / 5000 个物体。"))]
                    ]]
            ]];
}

TSharedRef<SWidget> SCompositionWorkbench::BuildRules()
{
    if (!Entry()) return SNew(SBox).Padding(20)[Hint(TEXT("选择一个预设 DA，再在左侧选择道具编辑规则。"))];
    UAscendCompositionProp* Prop = Entry()->Prop.LoadSynchronous();
    TSharedRef<SVerticalBox> Rules = SNew(SVerticalBox).IsEnabled_Lambda([this] { return CanEdit() && Entry(); });
    Rules->AddSlot().AutoHeight().Padding(20, 20, 20, 0)
    [SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 13, 0)[MeshThumbnail(Prop, 48)]
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
        [SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Label(Prop && !Prop->DisplayName.IsEmpty() ? Prop->DisplayName.ToString() : Prop ? Prop->GetName() : TEXT("缺少道具定义"), 12, Text, true)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 0)[Label(Dimensions(), 8, Muted)]]];
    Rules->AddSlot().AutoHeight().Padding(20, 18, 20, 0)
    [SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("允许出现的位置"), 9)]
        + SHorizontalBox::Slot().AutoWidth()[Label(TEXT("Place"), 8, Muted)]];
    TSharedRef<SHorizontalBox> Places = SNew(SHorizontalBox);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const EAscendCompositionPlace Place = static_cast<EAscendCompositionPlace>(Index);
        const FString Name = Index == 0 ? TEXT("仅地面") : Index == 1 ? TEXT("仅表面") : TEXT("任意");
        Places->AddSlot().FillWidth(1).Padding(2)
        [SNew(SButton).ButtonStyle(FAppStyle::Get(), "NoBorder").ContentPadding(0)
            .OnClicked_Lambda([this, Place]
            {
                EditEntry(FText::FromString(TEXT("修改道具摆放位置")), [Place](auto& E) { E.Place = Place; });
                return FReply::Handled();
            })
            [SNew(SBorder).BorderImage_Lambda([this, Place] { return Entry() && Entry()->Place == Place ? &SelectedBrush : &CardBrush; }).Padding(FMargin(3, 7)).HAlign(HAlign_Center)
                [Label(Name, 9, Accent)]]];
    }
    Rules->AddSlot().AutoHeight().Padding(20, 10, 20, 0)[Places];
    Rules->AddSlot().AutoHeight().Padding(20, 9, 20, 0)
    [SNew(STextBlock).Text_Lambda([this]
    {
        return FText::FromString(!Entry() ? FString() : Entry()->Place == EAscendCompositionPlace::Floor ? TEXT("只落在场景地面；不会放到其他道具上。") : Entry()->Place == EAscendCompositionPlace::Surface ? TEXT("只放在本组合内允许承托的道具上。") : TEXT("可落地，也可放到允许承托的道具上。"));
    }).AutoWrapText(true).ColorAndOpacity(Muted).Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))];
    const auto Toggle = [this, &Rules](const FString& Name, const FString& TagText, bool FAscendCompositionEntry::*Field)
    {
        Rules->AddSlot().AutoHeight().Padding(20, 18, 20, 0)
        [SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1)[RuleLabel(Name, TagText)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SButton).ButtonStyle(FAppStyle::Get(), "NoBorder").ContentPadding(0).ToolTipText(FText::FromString(Name))
                .OnClicked_Lambda([this, Field, Name]
                {
                    EditEntry(FText::FromString(Name), [Field](auto& E)
                    {
                        E.*Field = !(E.*Field);
                        if (Field == &FAscendCompositionEntry::bDenseStack && !E.bDenseStack) E.Count = FMath::Min(E.Count, 100);
                    });
                    return FReply::Handled();
                })
                [SNew(SBox).WidthOverride(32).HeightOverride(18)
                    [SNew(SBorder).BorderImage_Lambda([this, Field] { return Entry() && Entry()->*Field ? &SelectedBrush : &CardBrush; })
                        .Padding_Lambda([this, Field] { return Entry() && Entry()->*Field ? FMargin(16, 2, 2, 2) : FMargin(2, 2, 16, 2); }).VAlign(VAlign_Center)
                        [SNew(SBox).WidthOverride(12).HeightOverride(12)
                            [SNew(STextBlock).Text(FText::FromString(TEXT("●"))).ColorAndOpacity(Accent).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))]]]]]];
    };
    Toggle(TEXT("允许承托其他道具"), TEXT("Stack"), &FAscendCompositionEntry::bAllowSupport);
    Rules->AddSlot().AutoHeight().Padding(20, 18, 20, 0)
    [SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("生成数量"), 9)]
        + SHorizontalBox::Slot().AutoWidth()
        [SNew(STextBlock).Text_Lambda([this] { return FText::FromString(FString::Printf(TEXT("Copy_%d"), Entry() ? Entry()->Count : 0)); }).ColorAndOpacity(Accent).Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))]];
    Rules->AddSlot().AutoHeight().Padding(20, 9, 20, 0)
    [SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 14, 0).VAlign(VAlign_Center)
        [SNew(SSlider).SliderHandleColor(Accent).StepSize(.01f)
            .Value_Lambda([this] { return Entry() ? float(Entry()->Count - 1) / (Entry()->bDenseStack ? 299.f : 99.f) : 0.f; })
            .OnMouseCaptureBegin_Lambda([this] { BeginSlider(false); }).OnMouseCaptureEnd(this, &SCompositionWorkbench::EndSlider)
            .OnValueChanged_Lambda([this](float Value) { EditEntry(FText::FromString(TEXT("修改生成数量")), [Value](auto& E) { E.Count = 1 + FMath::RoundToInt(Value * (E.bDenseStack ? 299.f : 99.f)); }); })]
        + SHorizontalBox::Slot().AutoWidth()
        [SNew(SBox).WidthOverride(55)
            [SNew(SSpinBox<int32>).MinValue(1).MaxValue_Lambda([this] { return Entry() && Entry()->bDenseStack ? 300 : 100; }).EnableSlider(false)
                .Value_Lambda([this] { return Entry() ? Entry()->Count : 1; })
                .OnValueCommitted_Lambda([this](int32 Value, ETextCommit::Type) { EditEntry(FText::FromString(TEXT("修改生成数量")), [Value](auto& E) { E.Count = Value; }); })]]];
    Rules->AddSlot().AutoHeight().Padding(20, 18, 20, 0)
    [SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(TEXT("最大堆叠层数"), 9)]
        + SHorizontalBox::Slot().AutoWidth()
        [SNew(SBox).WidthOverride(55)[SNew(SSpinBox<int32>).MinValue(1).MaxValue(20).EnableSlider(false)
            .Value_Lambda([this] { return Entry() ? Entry()->MaxLayer : 1; })
            .OnValueCommitted_Lambda([this](int32 Value, ETextCommit::Type) { EditEntry(FText::FromString(TEXT("修改堆叠层数")), [Value](auto& E) { E.MaxLayer = Value; }); })]]];
    Rules->AddSlot().AutoHeight().Padding(20, 9, 20, 0)[Hint(TEXT("从地面第 1 层统一计数，同时受预设总层数和范围高度约束。"))];
    Toggle(TEXT("铺满可用表面"), TEXT("Place_Full"), &FAscendCompositionEntry::bFillSurface);
    Toggle(TEXT("密集堆叠"), TEXT("FullStack_True"), &FAscendCompositionEntry::bDenseStack);
    Rules->AddSlot().AutoHeight().Padding(20, 9, 20, 0)[Hint(TEXT("密集堆叠适用于「仅表面」且数量大于 1；铺满仍受数量、范围和搜索预算限制。"))];
    Rules->AddSlot().AutoHeight().Padding(20, 18, 20, 0)
    [SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1)[Label(TEXT("当前标签"), 9)]
        + SHorizontalBox::Slot().AutoWidth()[Link(TEXT("复制"), [this] { return CopyTags(); })]];
    TSharedRef<SWrapBox> Chips = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 5));
    for (int32 Chip = 0; Chip < 6; ++Chip)
    {
        Chips->AddSlot()
        [SNew(SBorder).BorderImage(&TagBrush).Padding(FMargin(6, 5))
            .Visibility_Lambda([this, Chip]
            {
                return !Entry() || Chip == 4 && !Entry()->bFillSurface || Chip == 5 && !Entry()->bDenseStack ? EVisibility::Collapsed : EVisibility::Visible;
            })
            [SNew(STextBlock).Text_Lambda([this, Chip]
            {
                if (!Entry()) return FText::GetEmpty();
                const auto& E = *Entry();
                switch (Chip)
                {
                    case 0: return FText::FromString(E.Place == EAscendCompositionPlace::Floor ? TEXT("Place_Floor") : E.Place == EAscendCompositionPlace::Surface ? TEXT("Place_Surface") : TEXT("Place_Any"));
                    case 1: return FText::FromString(E.bAllowSupport ? TEXT("Stack_True") : TEXT("Stack_False"));
                    case 2: return FText::FromString(FString::Printf(TEXT("Copy_%d"), E.Count));
                    case 3: return FText::FromString(FString::Printf(TEXT("MaxStack_%d"), E.MaxLayer));
                    case 4: return FText::FromString(TEXT("Place_Full"));
                    default: return FText::FromString(TEXT("FullStack_True"));
                }
            }).Font(FCoreStyle::GetDefaultFontStyle("Regular", 8)).ColorAndOpacity(Accent)]];
    }
    Rules->AddSlot().AutoHeight().Padding(20, 10, 20, 0)[Chips];
    return Rules;
}

UStaticMesh* SCompositionWorkbench::ResolveThumbnailMesh(UAscendCompositionProp* Prop)
{
    UStaticMesh* Mesh = Prop ? Prop->Mesh.LoadSynchronous() : nullptr;
    if (!Mesh || Prop->MaterialOverrides.IsEmpty()) return Mesh;

    const int32 SlotCount = Mesh->GetStaticMaterials().Num();
    bool bHasOverride = false;
    FString Key = Prop->GetPathName() + TEXT("|") + Mesh->GetPathName();
    for (int32 Slot = 0; Slot < Prop->MaterialOverrides.Num() && Slot < SlotCount; ++Slot)
    {
        const auto& Material = Prop->MaterialOverrides[Slot];
        Key += TEXT("|") + Material.ToSoftObjectPath().ToString();
        bHasOverride |= !Material.IsNull();
    }
    if (!bHasOverride) return Mesh;
    if (const TStrongObjectPtr<UStaticMesh>* Cached = MaterialThumbnailMeshes.Find(Key)) return Cached->Get();

    UStaticMesh* ThumbnailMesh = DuplicateObject<UStaticMesh>(Mesh, GetTransientPackage(),
        MakeUniqueObjectName(GetTransientPackage(), UStaticMesh::StaticClass(), TEXT("CompositionMaterialThumbnail")));
    if (!ThumbnailMesh) return Mesh;
    // Loading an override may trigger GC; protect the copy before loading assets.
    TStrongObjectPtr<UStaticMesh> ThumbnailReference(ThumbnailMesh);
    ThumbnailMesh->ClearFlags(RF_Public | RF_Standalone | RF_Transactional);
    ThumbnailMesh->SetFlags(RF_Transient);
    for (int32 Slot = 0; Slot < Prop->MaterialOverrides.Num() && Slot < SlotCount; ++Slot)
    {
        if (UMaterialInterface* Material = Prop->MaterialOverrides[Slot].LoadSynchronous()) ThumbnailMesh->SetMaterial(Slot, Material);
    }
    MaterialThumbnailMeshes.Add(Key, MoveTemp(ThumbnailReference));
    return ThumbnailMesh;
}

TSharedRef<SWidget> SCompositionWorkbench::MeshThumbnail(UAscendCompositionProp* Prop, int32 Size)
{
    UStaticMesh* Mesh = ResolveThumbnailMesh(Prop);
    if (!Mesh) return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
        [SNew(SBorder).BorderImage(&CardBrush).HAlign(HAlign_Center).VAlign(VAlign_Center)[Label(TEXT("◇"), Size / 2, Muted)]];
    auto Thumbnail = MakeShared<FAssetThumbnail>(Mesh, Size, Size, ThumbnailPool);
    AssetThumbnails.Add(Thumbnail);
    FAssetThumbnailConfig Config;
    Config.ThumbnailLabel = EThumbnailLabel::NoLabel;
    Config.bAllowHintText = false;
    Config.bAllowRealTimeOnHovered = false;
    Config.ShowAssetColor = false;
    return SNew(SMaterialThumbnail).MeshObject(Mesh)
        [SNew(SBox).WidthOverride(Size).HeightOverride(Size)[Thumbnail->MakeThumbnailWidget(Config)]];
}

void SCompositionWorkbench::RebuildLibrary()
{
    if (!AssetList) return;
    AssetList->ClearChildren();
    bLibraryRefreshPending = false;
    AssetThumbnails.Reset();
    UAscendCompositionPreset* P = Preset();
    if (!P)
    {
        AssetList->AddSlot().AutoHeight().Padding(8)[Hint(TEXT("绑定关卡组合 Actor 后选择预设 DA。可在内容浏览器中创建 AscendCompositionPreset 和 AscendCompositionProp 资产。"))];
        return;
    }
    TArray<int32> OrderedEntries;
    for (int32 Index = 0; Index < P->Entries.Num(); ++Index) OrderedEntries.Add(Index);
    OrderedEntries.StableSort([P](int32 A, int32 B) { return P->Entries[A].bEnabled && !P->Entries[B].bEnabled; });
    for (const int32 Index : OrderedEntries)
    {
        UAscendCompositionProp* Prop = P->Entries[Index].Prop.LoadSynchronous();
        UStaticMesh* Mesh = Prop ? Prop->Mesh.LoadSynchronous() : nullptr;
        const FString Name = Prop && !Prop->DisplayName.IsEmpty() ? Prop->DisplayName.ToString() : Prop ? Prop->GetName() : TEXT("未配置道具定义");
        const FString MeshName = Mesh ? Mesh->GetName() : TEXT("缺少 Static Mesh");
        AssetList->AddSlot().AutoHeight().Padding(0, 0, 0, 5)
        [SNew(SButton).ButtonStyle(FAppStyle::Get(), "NoBorder").ContentPadding(0)
            .OnClicked_Lambda([this, Index] { SelectEntry(Index); return FReply::Handled(); })
            [SNew(SBorder).BorderImage_Lambda([this, Index] { return SelectedEntry == Index ? &SelectedBrush : &CardBrush; }).Padding(FMargin(8, 9))
                .ColorAndOpacity_Lambda([this, Index] { return FLinearColor(1, 1, 1, Preset() && Preset()->Entries.IsValidIndex(Index) && Preset()->Entries[Index].bEnabled ? 1.f : .47f); })
                [SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0, 9, 0)
                    [SNew(SCheckBox).IsEnabled_Lambda([this] { return CanEdit(); })
                        .IsChecked_Lambda([this, Index] { return Preset() && Preset()->Entries.IsValidIndex(Index) && Preset()->Entries[Index].bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
                        .OnCheckStateChanged_Lambda([this, Index](ECheckBoxState State)
                        {
                            EditPreset(FText::FromString(TEXT("设置参与生成的道具")), [Index, State](auto& Data)
                            {
                                if (Data.Entries.IsValidIndex(Index)) Data.Entries[Index].bEnabled = State == ECheckBoxState::Checked;
                            });
                            bLibraryRefreshPending = true;
                        })]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[MeshThumbnail(Prop, 44)]
                    + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                    [SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()[Label(Name, 10, Text, true)]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)[Label(MeshName.Left(22), 7, Muted)]]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0)
                    [SNew(STextBlock).Text_Lambda([this, Index]
                    {
                        return FText::FromString(Preset() && Preset()->Entries.IsValidIndex(Index) ? FString::Printf(TEXT("×%d"), Preset()->Entries[Index].Count) : FString());
                    }).ColorAndOpacity(Muted).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))]
                ]]];
    }
}

void SCompositionWorkbench::RebuildRecords()
{
    if (!RecordList) return;
    RecordList->ClearChildren();
    if (BoundActor.IsValid())
    {
        for (int32 Index = 0; Index < BoundActor->Records.Num(); ++Index)
        {
            const FAscendCompositionRecord& R = BoundActor->Records[Index];
            TSharedRef<SWidget> Thumbnail = SNullWidget::NullWidget;
            if (!RecordThumbnails.Contains(R.Id) && !R.ThumbnailPng.IsEmpty())
            {
                const TSharedPtr<FSlateBrush> Restored = SCompositionViewport::ThumbnailFromPng(R.ThumbnailPng);
                if (Restored) RecordThumbnails.Add(R.Id, Restored);
            }
            if (const TSharedPtr<FSlateBrush>* Cached = RecordThumbnails.Find(R.Id); Cached && Cached->IsValid())
            {
                Thumbnail = SNew(SBox).WidthOverride(52).HeightOverride(49)[SNew(SImage).Image(Cached->Get())];
            }
            else
            {
                Thumbnail = SNew(SBox).WidthOverride(52).HeightOverride(49)
                    [SNew(SBorder).BorderImage(&CardBrush).HAlign(HAlign_Center).VAlign(VAlign_Center)
                        [Label(R.Items.IsEmpty() ? TEXT("空组合") : TEXT("待预览"), 8, Muted)]];
            }
            const FGuid Id = R.Id;
            RecordList->AddSlot().AutoWidth().Padding(0, 0, 9, 0)
            [SNew(SBox).WidthOverride(174).HeightOverride(66)
                [SNew(SButton).ButtonStyle(FAppStyle::Get(), "NoBorder").ContentPadding(0)
                    .IsEnabled_Lambda([this] { return CanEdit(); })
                    .OnClicked_Lambda([this, Index] { return SelectRecord(Index); })
                    [SNew(SBorder).BorderImage_Lambda([this, Id] { return Record() && Record()->Id == Id ? &SelectedBrush : &CardBrush; }).Padding(7)
                        [SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0).VAlign(VAlign_Center)[Thumbnail]
                            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                            [SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight()[Label(R.Name, 8)]
                                + SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 0)
                                [Label(FString::Printf(TEXT("%d 个 · %s"), R.Items.Num(), R.Naturalness > 0 ? *FString::Printf(TEXT("自然 %d%%"), FMath::RoundToInt(R.Naturalness * 100)) : TEXT("规整")), 8, Muted)]]
                        ]]]];
        }
    }
    RecordList->AddSlot().AutoWidth()
    [SNew(SBox).WidthOverride(90).HeightOverride(66)
        [SNew(SButton).ButtonStyle(&ButtonStyle()).IsEnabled_Lambda([this] { return CanEdit() && Preset(); }).OnClicked(this, &SCompositionWorkbench::Generate)
            [SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Label(TEXT("+"), 20, Muted)]
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Label(TEXT("新组合"), 8, Muted)]]]];
}

void SCompositionWorkbench::Refresh(bool bFocus)
{
    bRefreshPending = false;
    if (!Preset() || !Preset()->Entries.IsValidIndex(SelectedEntry)) SelectedEntry = 0;
    RebuildLibrary();
    if (InspectorBody) InspectorBody->SetContent(BuildRules());
    RebuildRecords();
    if (Viewport)
    {
        Viewport->SetRecord(Record());
        if (bFocus) Viewport->Focus();
        ThumbnailFrames = Record() && !RecordThumbnails.Contains(Record()->Id) ? 3 : 0;
    }
}

void SCompositionWorkbench::Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime)
{
    SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
    if (BoundActor.IsStale())
    {
        BoundActor.Reset();
        bRefreshPending = true;
        Status = TEXT("组合 Actor 已移除，请重新绑定或创建。");
    }
    if (bRefreshPending && !SliderTransaction) Refresh();
    else if (bLibraryRefreshPending && !SliderTransaction)
    {
        RebuildLibrary();
        if (InspectorBody) InspectorBody->SetContent(BuildRules());
    }
    if (ThumbnailFrames > 0 && --ThumbnailFrames == 0 && Viewport && Record())
    {
        TArray<uint8> Png;
        const TSharedPtr<FSlateBrush> Thumbnail = Viewport->CaptureThumbnail(&Png);
        if (Thumbnail.IsValid())
        {
            RecordThumbnails.Add(Record()->Id, Thumbnail);
            if (CanEdit() && !Png.IsEmpty())
            {
                // A derived display cache: no extra undo step, saved alongside the generated record.
                BoundActor->GetActiveRecord()->ThumbnailPng = MoveTemp(Png);
                BoundActor->MarkPackageDirty();
            }
            RebuildRecords();
        }
        else ThumbnailFrames = 15;
    }
}

void SCompositionWorkbench::BindActor(AAscendCompositionActor* Actor)
{
    if (!IsValid(Actor) || Actor->GetWorld() != GEditor->GetEditorWorldContext().World()) return;
    EndSlider();
    BoundActor = Actor;
    SelectedEntry = 0;
    RememberPreset();
    Status = TEXT("已绑定 ") + Actor->GetActorLabel();
    Refresh(true);
}

void SCompositionWorkbench::DiscoverActor()
{
    if (!GEditor || GEditor->PlayWorld) return;
    for (FSelectionIterator It(*GEditor->GetSelectedActors()); It; ++It)
    {
        if (auto* Actor = Cast<AAscendCompositionActor>(*It)) { BindActor(Actor); return; }
    }
    if (UWorld* World = GEditor->GetEditorWorldContext().World())
    {
        for (TActorIterator<AAscendCompositionActor> It(World); It; ++It) { BindActor(*It); return; }
    }
}

void SCompositionWorkbench::RememberPreset()
{
    if (UAscendCompositionPreset* P = Preset())
    {
        const FSoftObjectPath Path(P);
        if (!Baselines.Contains(Path)) Baselines.Add(Path, {P->Entries, P->Settings});
    }
}

void SCompositionWorkbench::OnSelectionChanged(UObject* Object)
{
    if (!GEditor || GEditor->PlayWorld) return;
    for (FSelectionIterator It(*GEditor->GetSelectedActors()); It; ++It)
    {
        if (auto* Actor = Cast<AAscendCompositionActor>(*It))
        {
            if (Actor != BoundActor.Get()) BindActor(Actor);
            return;
        }
    }
}

void SCompositionWorkbench::OnObjectChanged(UObject* Object, FPropertyChangedEvent& Event)
{
    if (Object == BoundActor.Get()) RecordThumbnails.Empty();
    const bool bAppearanceChanged = Object && !Object->HasAnyFlags(RF_Transient) && (Object->IsA<UAscendCompositionProp>() || Object->IsA<UStaticMesh>() || Object->IsA<UMaterialInterface>());
    if (bAppearanceChanged) MaterialThumbnailMeshes.Empty();
    if (Object == BoundActor.Get() || Object == Preset() || bAppearanceChanged) bRefreshPending = true;
}

void SCompositionWorkbench::SetPreset(const FAssetData& Asset)
{
    if (!CanEdit()) return;
    UAscendCompositionPreset* NewPreset = Cast<UAscendCompositionPreset>(Asset.GetAsset());
    if (!NewPreset || NewPreset == Preset()) return;
    const FScopedTransaction Transaction(FText::FromString(TEXT("切换预设并生成组合")));
    EditActor(FText::FromString(TEXT("更换组合预设")), [NewPreset](auto& Actor) { Actor.Preset = NewPreset; });
    SelectedEntry = 0;
    RememberPreset();
    Refresh();
    Generate();
}

void SCompositionWorkbench::SelectEntry(int32 Index)
{
    if (!Preset() || !Preset()->Entries.IsValidIndex(Index)) return;
    EndSlider();
    SelectedEntry = Index;
    // Keep only the thumbnails used by the current card list and inspector.
    RebuildLibrary();
    InspectorBody->SetContent(BuildRules());
}

void SCompositionWorkbench::SelectViewportItem(int32 Index)
{
    if (!Record() || !Record()->Items.IsValidIndex(Index) || !Preset()) return;
    const FSoftObjectPath PropPath = Record()->Items[Index].Prop.ToSoftObjectPath();
    const int32 MatchingEntry = Preset()->Entries.IndexOfByPredicate([&PropPath](const auto& E) { return E.Prop.ToSoftObjectPath() == PropPath; });
    if (MatchingEntry != INDEX_NONE) SelectEntry(MatchingEntry);
    else Notify(TEXT("此历史道具不在当前预设中；当前 DA 规则保持不变。"));
}

bool SCompositionWorkbench::CanEdit() const
{
    return GEditor && !GEditor->PlayWorld && BoundActor.IsValid() && BoundActor->GetWorld() == GEditor->GetEditorWorldContext().World();
}
UAscendCompositionPreset* SCompositionWorkbench::Preset() const { return BoundActor.IsValid() ? BoundActor->Preset.Get() : nullptr; }
FAscendCompositionEntry* SCompositionWorkbench::Entry() const { return Preset() && Preset()->Entries.IsValidIndex(SelectedEntry) ? &Preset()->Entries[SelectedEntry] : nullptr; }
const FAscendCompositionRecord* SCompositionWorkbench::Record() const { return BoundActor.IsValid() ? BoundActor->GetActiveRecord() : nullptr; }
float SCompositionWorkbench::Naturalness() const
{
    return BoundActor.IsValid() && BoundActor->bOverrideNaturalness ? BoundActor->Naturalness : Preset() ? Preset()->Settings.Naturalness : .85f;
}

FString SCompositionWorkbench::Tags() const
{
    if (!Entry()) return FString();
    const auto& E = *Entry();
    TArray<FString> Values;
    Values.Add(E.Place == EAscendCompositionPlace::Floor ? TEXT("Place_Floor") : E.Place == EAscendCompositionPlace::Surface ? TEXT("Place_Surface") : TEXT("Place_Any"));
    Values.Add(E.bAllowSupport ? TEXT("Stack_True") : TEXT("Stack_False"));
    Values.Add(FString::Printf(TEXT("Copy_%d"), E.Count));
    Values.Add(FString::Printf(TEXT("MaxStack_%d"), E.MaxLayer));
    if (E.bFillSurface) Values.Add(TEXT("Place_Full"));
    if (E.bDenseStack) Values.Add(TEXT("FullStack_True"));
    return FString::Join(Values, TEXT("\n"));
}

FString SCompositionWorkbench::Dimensions() const
{
    if (Entry())
    {
        if (UAscendCompositionProp* Prop = Entry()->Prop.LoadSynchronous())
        {
            FAscendCompositionItem Item;
            FString Error;
            if (FAscendCompositionGenerator::ResolveProp(*Prop, Item, Error))
            {
                const FVector Size = Item.HalfExtent * 2.0 / 100.0;
                return FString::Printf(TEXT("%.2f × %.2f × %.2f m"), Size.X, Size.Y, Size.Z);
            }
            return Error;
        }
    }
    return TEXT("请配置有效的 Static Mesh");
}

void SCompositionWorkbench::EditPreset(const FText& Description, TFunctionRef<void(UAscendCompositionPreset&)> Edit)
{
    if (!CanEdit() || !Preset()) return;
    TUniquePtr<FScopedTransaction> Transaction;
    if (!SliderTransaction) Transaction = MakeUnique<FScopedTransaction>(Description);
    Preset()->Modify();
    Edit(*Preset());
    Preset()->MarkPackageDirty();
}
void SCompositionWorkbench::EditEntry(const FText& Description, TFunctionRef<void(FAscendCompositionEntry&)> Edit)
{
    if (!Entry()) return;
    EditPreset(Description, [this, &Edit](auto& Data)
    {
        if (Data.Entries.IsValidIndex(SelectedEntry)) Edit(Data.Entries[SelectedEntry]);
    });
}
void SCompositionWorkbench::EditActor(const FText& Description, TFunctionRef<void(AAscendCompositionActor&)> Edit)
{
    if (!CanEdit()) return;
    TUniquePtr<FScopedTransaction> Transaction;
    if (!SliderTransaction) Transaction = MakeUnique<FScopedTransaction>(Description);
    BoundActor->Modify();
    Edit(*BoundActor);
    BoundActor->MarkPackageDirty();
}
void SCompositionWorkbench::BeginSlider(bool bActor)
{
    EndSlider();
    if (!CanEdit() || !Preset()) return;
    SliderTransaction = MakeUnique<FScopedTransaction>(FText::FromString(bActor ? TEXT("调整组合自然程度") : TEXT("调整道具生成数量")));
    if (bActor) BoundActor->Modify(); else Preset()->Modify();
}
void SCompositionWorkbench::EndSlider() { SliderTransaction.Reset(); }
void SCompositionWorkbench::SetNaturalness(float Value)
{
    EditActor(FText::FromString(TEXT("修改组合自然程度")), [Value](auto& Actor)
    {
        Actor.bOverrideNaturalness = true;
        Actor.Naturalness = FMath::Clamp(FMath::RoundToFloat(Value * 20.f) / 20.f, 0.f, 1.f);
    });
}

void SCompositionWorkbench::Notify(const FString& Message)
{
    Status = Message;
    Toast = Message;
    ToastUntil = FPlatformTime::Seconds() + 6.0;
}

FReply SCompositionWorkbench::BindOrCreate()
{
    if (!GEditor || GEditor->PlayWorld) { Notify(TEXT("请退出 PIE 后编辑组合。")); return FReply::Handled(); }
    for (FSelectionIterator It(*GEditor->GetSelectedActors()); It; ++It)
    {
        if (auto* Actor = Cast<AAscendCompositionActor>(*It)) { BindActor(Actor); Notify(TEXT("已绑定所选组合 Actor。")); return FReply::Handled(); }
    }
    if (auto* Actor = UAscendCompositionEditorLibrary::CreateComposition())
    {
        if (!Actor->Preset)
        {
            FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
            FARFilter Filter;
            Filter.ClassPaths.Add(UAscendCompositionPreset::StaticClass()->GetClassPathName());
            Filter.PackagePaths.Add(TEXT("/Game/Composition/Presets"));
            Filter.bRecursivePaths = true;
            TArray<FAssetData> Assets;
            Registry.Get().GetAssets(Filter, Assets);
            Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
            if (!Assets.IsEmpty()) Actor->Preset = Cast<UAscendCompositionPreset>(Assets[0].GetAsset());
        }
        BindActor(Actor);
        Notify(TEXT("已创建关卡组合。调整范围 Box 与位置后点击生成。"));
    }
    else Notify(TEXT("无法创建组合；请打开一个可编辑关卡。"));
    return FReply::Handled();
}

FReply SCompositionWorkbench::ResetPreset()
{
    if (!CanEdit() || !Preset()) return FReply::Handled();
    const FScopedTransaction Transaction(FText::FromString(TEXT("重置预设并生成组合")));
    RememberPreset();
    const FPresetBaseline Baseline = Baselines.FindChecked(FSoftObjectPath(Preset()));
    EditPreset(FText::FromString(TEXT("恢复打开预设时的规则")), [&Baseline](auto& Data)
    {
        Data.Entries = Baseline.Entries;
        Data.Settings = Baseline.Settings;
    });
    SelectedEntry = 0;
    Refresh();
    return Generate();
}

FReply SCompositionWorkbench::Generate()
{
    EndSlider();
    if (!CanEdit()) { Notify(TEXT("先绑定关卡组合 Actor，并退出 PIE。")); return FReply::Handled(); }
    FString Message;
    const bool bSuccess = UAscendCompositionEditorLibrary::Generate(BoundActor.Get(), Message);
    if (bSuccess)
    {
        Refresh(true);
        RecordScroll->ScrollToEnd();
    }
    Notify(Message);
    return FReply::Handled();
}

FReply SCompositionWorkbench::Randomize()
{
    EndSlider();
    if (!CanEdit()) return FReply::Handled();
    FString Message;
    if (UAscendCompositionEditorLibrary::Randomize(BoundActor.Get(), Message))
    {
        if (auto* R = BoundActor->GetActiveRecord())
        {
            RecordThumbnails.Remove(R->Id);
            R->ThumbnailPng.Reset();
        }
        Refresh();
    }
    Notify(Message);
    return FReply::Handled();
}

FReply SCompositionWorkbench::Bake()
{
    EndSlider();
    if (!CanEdit()) return FReply::Handled();
    FString Message;
    UAscendCompositionEditorLibrary::Bake(BoundActor.Get(), Message);
    Notify(Message);
    return FReply::Handled();
}

FReply SCompositionWorkbench::Undo()
{
    EndSlider();
    if (GEditor && !GEditor->PlayWorld)
    {
        const bool bSuccess = GEditor->UndoTransaction();
        if (bSuccess) { Refresh(); Notify(TEXT("已撤销上一步。")); }
        else Notify(TEXT("没有可撤销的操作。"));
    }
    return FReply::Handled();
}
void SCompositionWorkbench::PostUndo(bool bSuccess)
{
    if (bSuccess) { RecordThumbnails.Empty(); bRefreshPending = true; }
}

FReply SCompositionWorkbench::DeleteRecord()
{
    EndSlider();
    if (CanEdit() && UAscendCompositionEditorLibrary::DeleteRecord(BoundActor.Get()))
    {
        Refresh(true);
        Notify(TEXT("当前组合已删除，可撤销恢复。"));
    }
    return FReply::Handled();
}

FReply SCompositionWorkbench::SelectRecord(int32 Index)
{
    EndSlider();
    if (CanEdit() && UAscendCompositionEditorLibrary::SelectRecord(BoundActor.Get(), Index))
    {
        Refresh(true);
        Notify(TEXT("已切换组合记录；当前 DA 规则不变。"));
    }
    return FReply::Handled();
}

FReply SCompositionWorkbench::CopyTags()
{
    FPlatformApplicationMisc::ClipboardCopy(*Tags());
    Notify(TEXT("当前标签已复制。"));
    return FReply::Handled();
}

FReply SCompositionWorkbench::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
    if (Focused)
    {
        const FString Type = Focused->GetTypeAsString();
        if (Type.Contains(TEXT("EditableText")) || Type.Contains(TEXT("SpinBox")) || Type.Contains(TEXT("SearchBox"))) return FReply::Unhandled();
    }
    if (Event.IsControlDown() && Event.GetKey() == EKeys::Z) return Undo();
    if (!Event.IsControlDown() && !Event.IsAltDown() && !Event.IsCommandDown())
    {
        if (Event.GetKey() == EKeys::G && FSlateApplication::Get().GetPressedMouseButtons().Num() == 0) return Generate();
    }
    return SCompoundWidget::OnKeyDown(Geometry, Event);
}

TSharedRef<SWidget> SCompositionWorkbench::BuildExportMenu()
{
    FMenuBuilder Menu(true, nullptr);
    Menu.AddMenuEntry(FText::FromString(TEXT("组合文件 · JSON")), FText::FromString(TEXT("导出 UE 资产引用、参数和全部记录")), FSlateIcon(),
        FUIAction(FExecuteAction::CreateSP(this, &SCompositionWorkbench::ExportJson), FCanExecuteAction::CreateLambda([this] { return BoundActor.IsValid(); })));
    Menu.AddMenuEntry(FText::FromString(TEXT("当前视图 · PNG")), FText::FromString(TEXT("保存当前 3D 视图")), FSlateIcon(),
        FUIAction(FExecuteAction::CreateSP(this, &SCompositionWorkbench::ExportPng), FCanExecuteAction::CreateLambda([this] { return Record() && !Record()->Items.IsEmpty(); })));
    Menu.AddMenuEntry(FText::FromString(TEXT("导入组合文件")), FText::FromString(TEXT("导入此 UE 工作台导出的 JSON；支持撤销")), FSlateIcon(),
        FUIAction(FExecuteAction::CreateSP(this, &SCompositionWorkbench::ImportJson), FCanExecuteAction::CreateLambda([this] { return CanEdit(); })));
    return Menu.MakeWidget();
}

bool SCompositionWorkbench::ChooseFile(bool bSave, const FString& Title, const FString& DefaultName, const FString& Filter, FString& Out)
{
    IDesktopPlatform* Platform = FDesktopPlatformModule::Get();
    if (!Platform) { Notify(TEXT("当前平台不支持文件选择窗口。")); return false; }
    const void* ParentHandle = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared());
    TArray<FString> Files;
    const bool bChosen = bSave
        ? Platform->SaveFileDialog(ParentHandle, Title, FPaths::ProjectSavedDir(), DefaultName, Filter, EFileDialogFlags::None, Files)
        : Platform->OpenFileDialog(ParentHandle, Title, FPaths::ProjectSavedDir(), DefaultName, Filter, EFileDialogFlags::None, Files);
    if (!bChosen || Files.IsEmpty()) return false;
    Out = Files[0];
    return true;
}
void SCompositionWorkbench::ExportJson()
{
    FString Path;
    if (!BoundActor.IsValid() || !ChooseFile(true, TEXT("导出组合 JSON"), TEXT("composition-maker-ue.json"), TEXT("JSON (*.json)|*.json"), Path)) return;
    if (FPaths::GetExtension(Path).IsEmpty()) Path += TEXT(".json");
    FString Message;
    UAscendCompositionEditorLibrary::ExportJson(BoundActor.Get(), Path, Message);
    Notify(Message);
}
void SCompositionWorkbench::ImportJson()
{
    FString Path;
    if (!CanEdit() || !ChooseFile(false, TEXT("导入组合 JSON"), FString(), TEXT("JSON (*.json)|*.json"), Path)) return;
    FString Message;
    if (UAscendCompositionEditorLibrary::ImportJson(BoundActor.Get(), Path, Message))
    {
        RememberPreset();
        RecordThumbnails.Empty();
        Refresh(true);
    }
    Notify(Message);
}
void SCompositionWorkbench::ExportPng()
{
    FString Path;
    if (!Viewport || !ChooseFile(true, TEXT("导出当前 3D 视图"), (Record() ? Record()->Name : TEXT("Composition")) + TEXT(".png"), TEXT("PNG (*.png)|*.png"), Path)) return;
    if (FPaths::GetExtension(Path).IsEmpty()) Path += TEXT(".png");
    Notify(Viewport->ExportPng(Path) ? TEXT("当前 3D 视图已导出为 PNG。") : TEXT("PNG 导出失败，请检查文件路径与视口状态。"));
}

FReply SCompositionWorkbench::Help()
{
    const TSharedRef<SWindow> Window = SNew(SWindow).Title(FText::FromString(TEXT("使用指南 · Composition Maker")))
        .ClientSize(FVector2D(710, 620)).SupportsMaximize(false).SupportsMinimize(false);
    const auto Article = [](const FString& Title, const FString& Body)
    {
        return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Label(Title, 11, Accent, true)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[Hint(Body)];
    };
    Window->SetContent(SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(Alternate).Padding(36)
        [SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Label(TEXT("QUICK START"), 9, Muted)]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 14)[Label(TEXT("让道具自己找到位置。"), 24)]
            + SVerticalBox::Slot().AutoHeight()[Hint(TEXT("选择预设与道具 → 配置标签 → 生成组合 → 烘焙到关卡。"))]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 28)
            [SNew(SUniformGridPanel).SlotPadding(FMargin(0, 0, 24, 24))
                + SUniformGridPanel::Slot(0, 0)[Article(TEXT("01 · 配置样本"), TEXT("创建或绑定组合 Actor，调整范围 Box。左侧勾选控制是否生成，点击卡片编辑规则。规则直接修改共享预设 DA，支持撤销；使用「保存 DA」写入资产。"))]
                + SUniformGridPanel::Slot(1, 0)[Article(TEXT("02 · 生成与比较"), TEXT("每次生成新增记录，下方可切换查看。自然程度控制聚集和朝向，0% 为规整，85% 为自然。锁定种子比较相同条件。放不下时保留成功结果并报告缺失原因。"))]
                + SUniformGridPanel::Slot(0, 1)[Article(TEXT("03 · 安全旋转与烘焙"), TEXT("随机旋转重新检查承托、范围和重叠。满意后烘焙为独立 StaticMeshActor，用关卡工具精修。后续生成不修改烘焙物体；它们会作为关卡障碍参与检查。"))]
                + SUniformGridPanel::Slot(1, 1)[Article(TEXT("04 · 保存作品"), TEXT("组合记录随关卡保存。JSON 包含 UE 资产路径、参数和变换，可重新导入；PNG 保存当前视角。当前采用 UE 格式，与网页示例 JSON 不兼容。"))]]
            + SVerticalBox::Slot().AutoHeight()
            [SNew(SBorder).BorderImage(&CardBrush).Padding(13)[Hint(TEXT("首版支持 Static Mesh、直立姿态、水平承托和地面聚集。地面计第 1 层，预设最多 20 层；不使用 Chaos。重置按钮恢复本次打开该预设时的参数，已有记录不随 DA 修改而变化。"))]]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
            [Hint(TEXT("视口遵循 UE 编辑器操作：左键选择；右键观察 + WASD/QE 移动；中键平移；Alt + 左键环绕；滚轮推拉；右键 + 滚轮调节移动速度。"))]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[Label(TEXT("G  生成      F  聚焦      Ctrl + Z  撤销"), 9, Accent)]
        ]);
    FSlateApplication::Get().AddModalWindow(Window, AsShared());
    return FReply::Handled();
}
