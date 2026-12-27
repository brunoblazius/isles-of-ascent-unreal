using UnrealBuildTool;

public class IslesOfAscent : ModuleRules
{
	public IslesOfAscent(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "PhysicsCore", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "NetCore", "CoreOnline" });
		PrivateDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore", "Landscape", "AnimationCore", "EngineSettings", "Water" });
	}
}
