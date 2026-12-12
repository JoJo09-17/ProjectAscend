using UnrealBuildTool;

public class FluidNinjaShaders : ModuleRules
{
    public FluidNinjaShaders(ReadOnlyTargetRules Target) : base(Target)
    {
        PrivateDependencyModuleNames.Add("Engine");
        PublicDependencyModuleNames.AddRange(new[] { "Core", "RenderCore", "RHI" });
    }
}
