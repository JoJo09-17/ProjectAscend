using UnrealBuildTool;
public class AscendCompositionEditor : ModuleRules
{
    public AscendCompositionEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "AscendComposition", "UnrealEd", "Slate", "SlateCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "InputCore", "ApplicationCore", "LevelEditor", "ToolMenus", "PropertyEditor", "ContentBrowser", "AssetRegistry", "AssetTools", "Projects", "AdvancedPreviewScene", "RenderCore", "RHI", "ImageWrapper", "DesktopPlatform", "Json", "JsonUtilities", "PhysicsCore" });
    }
}
