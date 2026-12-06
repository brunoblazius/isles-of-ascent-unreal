// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

using UnrealBuildTool;

public class SKMerger : ModuleRules
{
    public SKMerger(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core"
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "CoreUObject",
                "Engine",
                "Slate",
                "SlateCore", 
                "SkeletalMerging",
                "SkeletalMeshUtilitiesCommon",
                "AssetTools",
                "RenderCore",
                "RHI",
                "Renderer",
                "UnrealEd",
                "SKCharacter",
                "MeshDescription",
                "StaticMeshDescription",
                "SkeletalMeshDescription",
                "AnimationCore"
            }
        );
    }
}