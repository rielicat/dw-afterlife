using UnrealBuildTool;

public class DWAfterlife : ModuleRules
{
	public DWAfterlife(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
		PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
		PrivateIncludePaths.Add(ModuleDirectory);
	}
}
