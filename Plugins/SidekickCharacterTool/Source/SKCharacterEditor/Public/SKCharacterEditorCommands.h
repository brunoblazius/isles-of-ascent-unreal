// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"
#include "FSKCharacterEditorStyle.h"

class SKCHARACTEREDITOR_API FSKCharacterEditorCommands : public TCommands<FSKCharacterEditorCommands>
{
public:
	
	FSKCharacterEditorCommands()
		: TCommands<FSKCharacterEditorCommands>(
			TEXT("SKCharacterEditor"),
			NSLOCTEXT("Contexts", "SKCharacterEditor", "My Editor"),
			NAME_None,
			FSKCharacterEditorStyle::GetStyleSetName())
	{}
	
	virtual void RegisterCommands() override;

public:
	TSharedPtr< FUICommandInfo > ImportSidekickPakAction;
};
