using UnrealBuildTool;

public class IslesOfAscentTarget : TargetRules
{
	public IslesOfAscentTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("IslesOfAscent");
	}
}
