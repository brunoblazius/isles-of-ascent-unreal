using UnrealBuildTool;

public class IslesOfAscentEditorTarget : TargetRules
{
	public IslesOfAscentEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("IslesOfAscent");
	}
}
