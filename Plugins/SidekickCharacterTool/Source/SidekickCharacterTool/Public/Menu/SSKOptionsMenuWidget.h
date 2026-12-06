// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "Models/MainMenuModel.h"
#include "Widgets/SCompoundWidget.h"

class SExpandableArea;
class SVerticalBox;

/**
 * 
 */
class SIDEKICKCHARACTERTOOL_API SSKOptionsMenuWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSKOptionsMenuWidget)
		: _Model()
		{
		}
		SLATE_ARGUMENT( TSharedPtr<MainMenuModel>, Model);

	SLATE_END_ARGS()

	/** Constructs this widget with InArgs */
	void Construct(const FArguments& InArgs);

	FReply OnMergeClicked();
	FReply OnImportPakClicked();
	FReply OnGettingStartedClicked();
	void RefreshMenu();

protected:
	/** The shared UI Model data*/
	TSharedPtr< MainMenuModel > Model;

private:
	// -- Merge Options
	TSharedPtr<SVerticalBox> MergeOptionsVerticalBox;
	TSharedRef<SExpandableArea> InitMergeOptions();
	
};
