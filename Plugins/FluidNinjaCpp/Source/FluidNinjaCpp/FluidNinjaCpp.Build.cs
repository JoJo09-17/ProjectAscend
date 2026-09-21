using UnrealBuildTool;

public class FluidNinjaCpp : ModuleRules
{
    public FluidNinjaCpp(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "RenderCore", "RHI", "Niagara", "MediaAssets" });
        PrivateDependencyModuleNames.AddRange(new string[] { "Projects", "InputCore" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("UnrealEd");
    }
}
