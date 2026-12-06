// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

using UnrealBuildTool;

public class SKCharacterEditor : ModuleRules
{
    public SKCharacterEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core", 
                "UnrealEd",
                "SidekickCharacterTool"
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "CoreUObject",
                "Engine",
                "Slate",
                "SlateCore",
                "AssetDefinition", 
                "AdvancedPreviewScene",
                "SKCharacter",
                "SyntySqliteCore",
                "Projects"
            }
        );
    }
}