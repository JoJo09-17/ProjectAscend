using UnrealBuildTool;

public class ProjectAscend : ModuleRules
{
	public ProjectAscend(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicIncludePaths.AddRange(
			new string[] {
				"ProjectAscend"
			}
		);
		
		PrivateIncludePaths.AddRange(
			new string[] {
				""
			}
		);
		
		PublicDependencyModuleNames.AddRange(
			new string[] {
				"Core",
				"CoreOnline",
				"CoreUObject",
				"ApplicationCore",
				"Engine",
				"PhysicsCore",
				"GameplayTags",
				"GameplayTasks",
				"GameplayAbilities",
				"AIModule",
				"NavigationSystem",
				"DataRegistry",
				"Niagara",
				"NiagaraAnimNotifies",
				"ProceduralMeshComponent",
				"EnhancedInput",
				"NetCore",
				"UMG",
				"Slate",
				"SlateCore",
				"MotionWarping",
				"AscendWind",
				"AscendSlimeGPU",
				"StructUtils",
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[] {
				"InputCore",
				"RenderCore",
				"RHI",
				"MeshDescription",
				"StaticMeshDescription",
				"FluidNinjaCpp",
				"DeveloperSettings",
				"Projects",
				"AnimGraphRuntime",
				"ModelViewViewModel",
			}
		);

		DynamicallyLoadedModuleNames.AddRange(
			new string[] {
			}
		);
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "ImageCore", "ToolMenus", "UnrealEd", "EditorSubsystem", "AnimGraph", "BlueprintGraph", "AnimationBlueprintLibrary", "NiagaraEditor", "PhysicsUtilities", "AssetTools" });
		}
	}
}
