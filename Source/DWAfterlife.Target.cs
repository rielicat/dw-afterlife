using UnrealBuildTool;

public class DWAfterlifeTarget : TargetRules
{
	public DWAfterlifeTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V4;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_3;
		ExtraModuleNames.Add("DWAfterlife");
	}
}
