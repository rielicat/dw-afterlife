using UnrealBuildTool;

public class DWAfterlife : ModuleRules
{
	public DWAfterlife(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "RenderCore", "ImageCore", "Slate", "SlateCore" });
		PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
		PrivateIncludePaths.Add(ModuleDirectory);
	}
}
