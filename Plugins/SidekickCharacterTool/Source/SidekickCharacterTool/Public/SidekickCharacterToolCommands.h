// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"
#include "SidekickCharacterToolStyle.h"

class FSidekickCharacterToolCommands : public TCommands<FSidekickCharacterToolCommands>
{
public:

	FSidekickCharacterToolCommands()
		: TCommands<FSidekickCharacterToolCommands>(TEXT("SidekickCharacterTool"),
			NSLOCTEXT("Contexts", "SidekickCharacterTool", "SidekickCharacterTool Plugin"),
			NAME_None,
			FSidekickCharacterToolStyle::GetStyleSetName())
	{
	}

	// TCommands<> interface
	virtual void RegisterCommands() override;

public:
	TSharedPtr< FUICommandInfo > OpenSidekickPluginWindow;
};