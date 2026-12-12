using UnrealBuildTool;

public class AscendWind : ModuleRules
{
    public AscendWind(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "Niagara" });
        PrivateDependencyModuleNames.AddRange(new[] { "RenderCore", "RHI", "Projects" });
    }
}
