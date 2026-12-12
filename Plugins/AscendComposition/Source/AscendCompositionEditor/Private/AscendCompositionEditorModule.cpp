#include "Modules/ModuleManager.h"
#include "CompositionWorkbench.h"
#include "Framework/Docking/TabManager.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "Styling/AppStyle.h"

class FAscendCompositionEditorModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        FTabManager::RegisterDefaultTabWindowSize(FTabId(FName(TEXT("AscendCompositionWorkbench"))), FVector2D(1400, 900));
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TEXT("AscendCompositionWorkbench"),
            FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
            {
                return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SCompositionWorkbench)];
            }))
            .SetDisplayName(FText::FromString(TEXT("Composition Maker · 组合工作台")))
            .SetTooltipText(FText::FromString(TEXT("通过预设 DA 配置规则、生成组合并烘焙到关卡")))
            .SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Viewports"))
            .SetMenuType(ETabSpawnerMenuType::Hidden);
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FAscendCompositionEditorModule::RegisterMenus));
    }
    virtual void ShutdownModule() override
    {
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TEXT("AscendCompositionWorkbench"));
        FTabManager::UnregisterDefaultTabWindowSize(FTabId(FName(TEXT("AscendCompositionWorkbench"))));
    }
private:
    void RegisterMenus()
    {
        FToolMenuOwnerScoped Owner(this);
        for (const FName MenuName : {FName(TEXT("LevelEditor.MainMenu.Window")), FName(TEXT("LevelEditor.MainMenu.Tools"))})
        {
            UToolMenu* Menu = UToolMenus::Get()->ExtendMenu(MenuName);
            Menu->FindOrAddSection(TEXT("AscendComposition")).AddMenuEntry(
                TEXT("OpenAscendCompositionWorkbench"),
                FText::FromString(TEXT("Composition Maker · 组合工作台")),
                FText::FromString(TEXT("打开道具组合工作台")),
                FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Viewports"),
                FUIAction(FExecuteAction::CreateLambda([]
                {
                    FGlobalTabmanager::Get()->TryInvokeTab(FName(TEXT("AscendCompositionWorkbench")));
                })));
        }
    }
};

IMPLEMENT_MODULE(FAscendCompositionEditorModule, AscendCompositionEditor)
