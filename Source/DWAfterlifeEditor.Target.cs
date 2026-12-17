using UnrealBuildTool;

public class DWAfterlifeEditorTarget : TargetRules
{
	public DWAfterlifeEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V4;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_3;
		ExtraModuleNames.Add("DWAfterlife");
	}
}
