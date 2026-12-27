using UnrealBuildTool;

public class IslesOfAscent : ModuleRules
{
	public IslesOfAscent(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Files keep their own anonymous-namespace names (Reach, Slots...), which clash when merged into one unit.
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "PhysicsCore", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "NetCore", "CoreOnline" });
		PrivateDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore", "Landscape", "AnimationCore", "EngineSettings", "Water" });
	}
}
