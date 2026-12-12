using UnrealBuildTool;

public class AscendSlimeGPU : ModuleRules
{
    public AscendSlimeGPU(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "RenderCore", "RHI" });
        PrivateDependencyModuleNames.AddRange(new[] { "Projects" });
    }
}
