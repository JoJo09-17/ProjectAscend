using UnrealBuildTool;

public class FluidNinjaCpp : ModuleRules
{
    public FluidNinjaCpp(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "RenderCore", "RHI", "Niagara", "MediaAssets", "AscendWind" });
        PrivateDependencyModuleNames.AddRange(new string[] { "Projects", "InputCore", "Renderer", "FluidNinjaShaders", "ApplicationCore", "WebBrowser", "Slate", "SlateCore", "Json", "JsonUtilities" });
        RuntimeDependencies.Add("$(PluginDir)/Resources/Flip/WaterSurface.html", StagedFileType.UFS);
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("UnrealEd");
    }
}
