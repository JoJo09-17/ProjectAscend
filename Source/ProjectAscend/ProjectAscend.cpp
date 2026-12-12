#include "ProjectAscend.h"
#include "Modules/ModuleManager.h"

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Editor.h"
#include "Player/AscendGMPanel.h"
#include "ToolMenus.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Text/STextBlock.h"

class FAscendGameModule : public FDefaultGameModuleImpl
{
public:
    void StartupModule() override
    {
        StartupHandle = UToolMenus::RegisterStartupCallback(
            FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FAscendGameModule::RegisterToolbar));
    }

    void ShutdownModule() override
    {
        UToolMenus::UnRegisterStartupCallback(StartupHandle);
        UToolMenus::UnregisterOwner(this);
    }

private:
    void RegisterToolbar()
    {
        FToolMenuOwnerScoped Owner(this);
        auto* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.PlayToolBar");
        auto& Section = Menu->AddSection("AscendGMTools", FText::GetEmpty(),
            FToolMenuInsert("Play", EToolMenuInsertType::After));
        auto Button = SNew(SComboButton)
            .ContentPadding(FMargin(8, 2))
            .ToolTipText(NSLOCTEXT("AscendGM", "ToolbarHelp", "开始单人 PIE 并控制角色后使用 GM 工具"))
            .IsEnabled_Lambda([] {
                UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
                auto* PC = World && World->GetNetMode() == NM_Standalone ? World->GetFirstPlayerController() : nullptr;
                return PC && PC->GetPawn();
            })
            .OnGetMenuContent_Static(&MakeAscendGMPanel)
            .ButtonContent()[SNew(STextBlock).Text(NSLOCTEXT("AscendGM", "ToolbarLabel", "GM 工具"))];
        Section.AddEntry(FToolMenuEntry::InitWidget("AscendGM", Button, FText::GetEmpty()));
    }

    FDelegateHandle StartupHandle;
};
#else
using FAscendGameModule = FDefaultGameModuleImpl;
#endif

IMPLEMENT_PRIMARY_GAME_MODULE(FAscendGameModule, ProjectAscend, "ProjectAscend");
