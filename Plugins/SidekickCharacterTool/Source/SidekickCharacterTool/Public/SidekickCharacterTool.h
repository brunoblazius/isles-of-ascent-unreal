// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class FToolBarBuilder;
class FMenuBuilder;
class FSKDatabaseUpdater;

class FSidekickCharacterToolModule : public IModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	/** Singleton-like access to this module. Asserts if the module is not loaded. */
	static FSidekickCharacterToolModule& Get()
	{
		return FModuleManager::GetModuleChecked<FSidekickCharacterToolModule>("SidekickCharacterTool");
	}

	/** True if the module is loaded and Get() is safe to call. */
	static bool IsAvailable()
	{
		return FModuleManager::Get().IsModuleLoaded("SidekickCharacterTool");
	}

	/** Keeps the project's Sidekick database in sync with the latest GitHub release. Valid for the module's lifetime. */
	TSharedPtr<FSKDatabaseUpdater> GetDatabaseUpdater() const { return DatabaseUpdater; }

	/** This function will be bound to Command (by default it will bring up plugin window) */
	void PluginButtonClicked();

private:

	void RegisterMenus();

	/** Runs once the engine is fully initialised; kicks off the database update check. */
	void OnPostEngineInit();

	TSharedRef<class SDockTab> OnSpawnPluginTab(const class FSpawnTabArgs& SpawnTabArgs);

private:
	TSharedPtr<class FUICommandList> PluginCommands;

	TSharedPtr<FSKDatabaseUpdater> DatabaseUpdater;
};
