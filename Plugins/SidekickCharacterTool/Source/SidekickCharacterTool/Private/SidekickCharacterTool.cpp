// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "SidekickCharacterTool.h"
#include "SidekickCharacterToolStyle.h"
#include "SidekickCharacterToolCommands.h"
#include "LevelEditor.h"
#include "SSKMainMenuWidget.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "ToolMenus.h"
#include "Assets/SKDatabaseUpdater.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"

static const FName SidekickCharacterToolTabName("SidekickCharacterTool");

#define LOCTEXT_NAMESPACE "FSidekickCharacterToolModule"

void FSidekickCharacterToolModule::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
	
	FSidekickCharacterToolStyle::Initialize();
	FSidekickCharacterToolStyle::ReloadTextures();

	FSidekickCharacterToolCommands::Register();
	
	PluginCommands = MakeShareable(new FUICommandList);

	PluginCommands->MapAction(
		FSidekickCharacterToolCommands::Get().OpenSidekickPluginWindow,
		FExecuteAction::CreateRaw(this, &FSidekickCharacterToolModule::PluginButtonClicked),
		FCanExecuteAction());

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FSidekickCharacterToolModule::RegisterMenus));

	// Database update check. Runs once the engine (and its subsystems) are fully initialised.
	// If the module is loaded late (e.g. enabled while the editor is already running) the engine is
	// already up, so run the check straight away instead of waiting for a delegate that never fires.
	DatabaseUpdater = MakeShared<FSKDatabaseUpdater>();
	if (GIsRunning)
	{
		OnPostEngineInit();
	}
	else
	{
		FCoreDelegates::OnPostEngineInit.AddRaw(this, &FSidekickCharacterToolModule::OnPostEngineInit);
	}
}

void FSidekickCharacterToolModule::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.

	FCoreDelegates::OnPostEngineInit.RemoveAll(this);
	DatabaseUpdater.Reset();

	UToolMenus::UnRegisterStartupCallback(this);

	UToolMenus::UnregisterOwner(this);

	FSidekickCharacterToolStyle::Shutdown();

	FSidekickCharacterToolCommands::Unregister();
}

TSharedRef<SDockTab> FSidekickCharacterToolModule::OnSpawnPluginTab(const FSpawnTabArgs& SpawnTabArgs)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SSKMainMenuWidget)
		];
}

void FSidekickCharacterToolModule::PluginButtonClicked()
{
	FGlobalTabmanager::Get()->TryInvokeTab(SidekickCharacterToolTabName);
}

void FSidekickCharacterToolModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);
}

void FSidekickCharacterToolModule::OnPostEngineInit()
{
	// Never touch the network or the database file from cooks, commandlets or unattended/automation runs.
	if (IsRunningCommandlet() || !GIsEditor || FApp::IsUnattended())
	{
		return;
	}

	if (DatabaseUpdater.IsValid())
	{
		DatabaseUpdater->CheckForUpdates();
	}
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FSidekickCharacterToolModule, SidekickCharacterTool)