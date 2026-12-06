// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

using UnrealBuildTool;

public class SyntySqliteCore : ModuleRules
{
    public SyntySqliteCore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        // Runtime module: no editor-only dependencies (UnrealEd/Blutility/EditorSubsystem) so it can
        // be compiled into Game/cook targets. SQLiteCore/SQLiteSupport are runtime-capable.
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
                "SQLiteCore",
                "SQLiteSupport"
            }
        );
    }
}