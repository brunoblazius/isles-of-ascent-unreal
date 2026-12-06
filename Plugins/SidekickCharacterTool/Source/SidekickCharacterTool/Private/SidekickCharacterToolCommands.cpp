// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "SidekickCharacterToolCommands.h"

#define LOCTEXT_NAMESPACE "FSidekickCharacterToolModule"

void FSidekickCharacterToolCommands::RegisterCommands()
{
	UI_COMMAND(OpenSidekickPluginWindow, "SidekickCharacterTool", "Bring up SidekickCharacterTool window", EUserInterfaceActionType::Button, FInputChord());
}

#undef LOCTEXT_NAMESPACE
