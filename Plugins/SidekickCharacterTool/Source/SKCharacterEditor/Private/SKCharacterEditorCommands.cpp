// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "SKCharacterEditorCommands.h"

#define LOCTEXT_NAMESPACE "FSKCharacterEditorModule"

void FSKCharacterEditorCommands::RegisterCommands()
{
	UI_COMMAND(ImportSidekickPakAction, "Import Pack", "Import Sidekick Package.", EUserInterfaceActionType::Button, FInputChord());
}

#undef LOCTEXT_NAMESPACE