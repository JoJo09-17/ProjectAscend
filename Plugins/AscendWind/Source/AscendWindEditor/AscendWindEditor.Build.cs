using UnrealBuildTool;

public class AscendWindEditor : ModuleRules
{
    public AscendWindEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "AscendWind", "Slate", "SlateCore", "UnrealEd", "LevelEditor", "Niagara", "NiagaraEditor", "AssetTools" });
    }
}
